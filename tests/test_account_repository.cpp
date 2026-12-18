// Tests for AccountRepository and its integration with TradingService.
//
// Every scenario runs in a fresh directory under the system temporary folder,
// so the real data/user/ account is never touched. Account states are created by
// driving the real TradingService buy/sell methods with a controllable price
// provider, saved, then loaded into a brand-new TradingService to simulate a
// restart.

#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

#include "FixedPriceProvider.hpp"
#include "TestSuites.hpp"
#include "TestSupport.hpp"
#include "domain/AccountState.hpp"
#include "domain/Holding.hpp"
#include "domain/Trade.hpp"
#include "persistence/AccountRepository.hpp"
#include "services/TradingService.hpp"

namespace marketlab
{
namespace test
{

namespace
{

namespace fs = std::filesystem;

bool nearlyEqual(double a, double b, double epsilon = 0.000001)
{
    return std::fabs(a - b) <= epsilon;
}

/// A unique temporary directory that deletes itself at the end of the test.
class TempDirectory
{
public:
    TempDirectory()
    {
        static std::atomic<unsigned long long> counter{0};
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = fs::temp_directory_path() / ("marketlab_persistence_" +
                                             std::to_string(stamp) + "_" +
                                             std::to_string(counter++));
        std::error_code ignored;
        fs::remove_all(path_, ignored);
        fs::create_directories(path_);
    }

    ~TempDirectory()
    {
        std::error_code ignored;
        fs::remove_all(path_, ignored);
    }

    TempDirectory(const TempDirectory&) = delete;
    TempDirectory& operator=(const TempDirectory&) = delete;

    const fs::path& path() const { return path_; }
    std::string string() const { return path_.string(); }

private:
    fs::path path_;
};

/// Three tradable tickers used by the fake provider; anything else, including
/// the display-only indices, is rejected.
bool isKnownTradable(const std::string& symbol)
{
    return symbol == "AAPL" || symbol == "MSFT" || symbol == "TSLA";
}

AccountLoadResult loadFrom(const fs::path& directory, AccountState& state,
                           std::string& errorMessage)
{
    return AccountRepository::load(directory.string(), state, errorMessage, isKnownTradable);
}

std::string readText(const fs::path& path)
{
    std::ifstream input(path, std::ios::in | std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    return text;
}

void writeText(const fs::path& path, const std::string& text)
{
    fs::create_directories(path.parent_path());
    std::ofstream output(path, std::ios::out | std::ios::trunc | std::ios::binary);
    output << text;
}

/// Save a valid single-purchase account, corrupt one file, and confirm that the
/// whole load is rejected. Returns false if the setup itself failed.
bool corruptingLoadFails(FixedPriceProvider& prices,
                         const std::function<void(const fs::path&)>& corrupt,
                         std::string& loadError)
{
    TempDirectory directory;
    TradingService writer(prices);
    if (!writer.buy("AAPL", 1)) return false;

    std::string saveError;
    if (!AccountRepository::save(writer.exportState(), directory.string(), saveError))
    {
        return false;
    }

    corrupt(directory.path());

    AccountState state;
    return loadFrom(directory.path(), state, loadError) == AccountLoadResult::Failed;
}

} // namespace

void runAccountRepositoryTests()
{
    std::cout << "\n[Suite] Account persistence\n";

    FixedPriceProvider prices;
    prices.setPrice("AAPL", 100.0);
    prices.setPrice("MSFT", 200.0);
    prices.setPrice("TSLA", 50.0);
    prices.setNonTradable("^GSPC");

    // --- 1. First-time account -------------------------------------------
    {
        TempDirectory directory;
        AccountState state;
        std::string error;

        const AccountLoadResult result = loadFrom(directory.path(), state, error);
        check(result == AccountLoadResult::NoAccount,
              "no saved files means a first-time account");
        check(nearlyEqual(state.cash, kStartingCash),
              "the first-time snapshot starts with $100,000");
        check(state.holdings.empty() && state.trades.empty(),
              "the first-time snapshot has no positions or transactions");
        check(state.nextTradeId == 1, "the first-time next transaction id is 1");
        check(error.empty(), "a first-time account is not reported as an error");
    }

    // --- 2. Saving and loading an untouched account ----------------------
    {
        TempDirectory directory;
        TradingService untouched(prices);
        std::string error;

        check(AccountRepository::save(untouched.exportState(), directory.string(), error),
              "saving an untouched account succeeds");
        check(fs::exists(directory.path() / AccountRepository::accountFileName()),
              "account.csv was created");
        check(fs::exists(directory.path() / AccountRepository::holdingsFileName()),
              "holdings.csv was created");
        check(fs::exists(directory.path() / AccountRepository::tradesFileName()),
              "trades.csv was created");

        AccountState loaded;
        const AccountLoadResult result = loadFrom(directory.path(), loaded, error);
        check(result == AccountLoadResult::Loaded, "the untouched account loads back");

        TradingService restored(prices);
        check(restored.applyState(loaded, error),
              "the untouched snapshot applies to a new TradingService");
        check(nearlyEqual(restored.getCash(), kStartingCash),
              "restored cash is still $100,000");
        check(restored.holdings().empty(), "restored holdings are empty");
        check(restored.getTradeHistory().empty(), "restored history is empty");
        check(nearlyEqual(restored.getRealizedPnL(), 0.0),
              "restored realized P/L is zero");
    }

    // --- 3-10. Purchases at different prices, a partial sale and restart --
    {
        TempDirectory directory;
        std::string error;

        TradingService account(prices);
        check(account.buy("AAPL", 10), "buy 10 AAPL at $100");
        check(AccountRepository::save(account.exportState(), directory.string(), error),
              "save after the first purchase");

        AccountState firstState;
        check(loadFrom(directory.path(), firstState, error) == AccountLoadResult::Loaded,
              "the first purchase loads back");
        TradingService afterFirst(prices);
        check(afterFirst.applyState(firstState, error),
              "the first purchase applies to a new service");
        check(nearlyEqual(afterFirst.getCash(), 99000.0),
              "restored cash is $99,000 after buying 10 @ $100");
        check(afterFirst.holdings().size() == 1, "one position is restored");
        check(afterFirst.holdings().at("AAPL").quantity == 10,
              "restored quantity is 10");
        check(afterFirst.holdings().at("AAPL").avgCost == 100.0,
              "restored average cost is $100");
        check(afterFirst.holdings().at("AAPL").totalCost == 1000.0,
              "restored cost basis is $1,000");
        check(afterFirst.getTradeHistory().size() == 1, "one transaction is restored");

        prices.setPrice("AAPL", 120.0);
        check(afterFirst.buy("AAPL", 10), "buy 10 more AAPL at $120 after the restart");
        check(AccountRepository::save(afterFirst.exportState(), directory.string(), error),
              "save after two purchases at different prices");

        AccountState secondState;
        check(loadFrom(directory.path(), secondState, error) == AccountLoadResult::Loaded,
              "the two-purchase account loads back");
        TradingService afterSecond(prices);
        check(afterSecond.applyState(secondState, error),
              "the two-purchase account applies to a new service");
        check(nearlyEqual(afterSecond.getCash(), 97800.0),
              "restored cash is $97,800 after 10 @ $100 and 10 @ $120");
        check(afterSecond.holdings().at("AAPL").quantity == 20,
              "restored quantity is 20");
        check(afterSecond.holdings().at("AAPL").totalCost == 2200.0,
              "restored cost basis is $2,200");
        check(afterSecond.holdings().at("AAPL").avgCost == 110.0,
              "restored weighted average cost is $110");

        prices.setPrice("AAPL", 130.0);
        check(afterSecond.sell("AAPL", 5), "sell 5 AAPL at $130 after the restart");
        check(AccountRepository::save(afterSecond.exportState(), directory.string(), error),
              "save after a partial sale");

        AccountState saleState;
        check(loadFrom(directory.path(), saleState, error) == AccountLoadResult::Loaded,
              "the partial-sale account loads back");
        TradingService afterSale(prices);
        check(afterSale.applyState(saleState, error),
              "the partial-sale account applies to a new service");
        check(nearlyEqual(afterSale.getCash(), 98450.0),
              "restored cash is $98,450 after selling 5 @ $130");
        check(afterSale.holdings().at("AAPL").quantity == 15,
              "restored quantity is 15 after the sale");
        check(afterSale.holdings().at("AAPL").totalCost == 1650.0,
              "restored cost basis is $1,650");
        check(afterSale.holdings().at("AAPL").avgCost == 110.0,
              "restored average cost stays $110");
        check(nearlyEqual(afterSale.getRealizedPnL(), 100.0),
              "restored realized P/L is $100");
        check(nearlyEqual(afterSale.getUnrealizedPnL(), 300.0),
              "unrealized P/L recalculated at $130 is $300");
        check(nearlyEqual(afterSale.getTotalPnL(), 400.0),
              "total P/L after the restart is $400");
        check(nearlyEqual(afterSale.getEquity(), 100400.0),
              "equity after the restart is $100,400");

        const std::vector<Trade> history = afterSale.getTradeHistory();
        check(history.size() == 3, "three transactions are restored");
        check(history[0].id == 1 && history[0].side == TradeSide::Buy &&
                  history[0].quantity == 10 && history[0].price == 100.0,
              "transaction 1 restores as BUY 10 @ $100");
        check(history[1].id == 2 && history[1].side == TradeSide::Buy &&
                  history[1].quantity == 10 && history[1].price == 120.0,
              "transaction 2 restores as BUY 10 @ $120");
        check(history[2].id == 3 && history[2].side == TradeSide::Sell &&
                  history[2].quantity == 5 && history[2].price == 130.0,
              "transaction 3 restores as SELL 5 @ $130");
        check(!history[0].dateTime.empty() && !history[2].dateTime.empty(),
              "restored transactions keep their timestamps");

        // --- 10. New transaction ids continue after the restart ----------
        check(afterSale.buy("AAPL", 1), "a new purchase after the restart succeeds");
        check(afterSale.getTradeHistory().size() == 4,
              "the restored history grows to four transactions");
        check(afterSale.getTradeHistory().back().id == 4,
              "the new transaction continues the id sequence at 4");
        check(nearlyEqual(afterSale.getCash(), 98320.0),
              "cash after the new purchase is $98,320");
    }

    // --- 7/8. Exact cent round-trip --------------------------------------
    {
        TempDirectory directory;
        prices.setPrice("AAPL", 349.46);

        TradingService account(prices);
        check(account.buy("AAPL", 3), "buy 3 AAPL at a cent price");

        std::string error;
        check(AccountRepository::save(account.exportState(), directory.string(), error),
              "save an account with cent-precision prices");

        AccountState state;
        check(loadFrom(directory.path(), state, error) == AccountLoadResult::Loaded,
              "the cent-precision account loads back");
        TradingService restored(prices);
        check(restored.applyState(state, error),
              "the cent-precision account applies to a new service");
        check(restored.getCash() == account.getCash(),
              "cash round-trips with full precision");
        check(restored.getCash() == 98951.62, "restored cash is $98,951.62");
        check(restored.holdings().at("AAPL").avgCost == 349.46,
              "average cost round-trips exactly");
        check(restored.holdings().at("AAPL").totalCost == 1048.38,
              "cost basis is $1,048.38");
    }

    // --- 11. Missing files ------------------------------------------------
    {
        const char* const requiredFiles[] = {
            AccountRepository::accountFileName(),
            AccountRepository::holdingsFileName(),
            AccountRepository::tradesFileName(),
        };

        for (const char* required : requiredFiles)
        {
            TempDirectory directory;
            TradingService writer(prices);
            writer.buy("AAPL", 1);

            std::string error;
            AccountRepository::save(writer.exportState(), directory.string(), error);
            fs::remove(directory.path() / required);

            AccountState state;
            const AccountLoadResult result = loadFrom(directory.path(), state, error);
            check(result == AccountLoadResult::Failed,
                  std::string("a missing ") + required + " is rejected");
            check(!error.empty(), std::string("the missing ") + required +
                                      " problem is reported");
        }
    }

    // --- 12. Empty files --------------------------------------------------
    {
        const char* const requiredFiles[] = {
            AccountRepository::accountFileName(),
            AccountRepository::holdingsFileName(),
            AccountRepository::tradesFileName(),
        };

        for (const char* required : requiredFiles)
        {
            TempDirectory directory;
            TradingService writer(prices);
            writer.buy("AAPL", 1);

            std::string error;
            AccountRepository::save(writer.exportState(), directory.string(), error);
            writeText(directory.path() / required, "");

            AccountState state;
            const AccountLoadResult result = loadFrom(directory.path(), state, error);
            check(result == AccountLoadResult::Failed,
                  std::string("an empty ") + required + " is rejected");
        }
    }

    // --- 13. Malformed CSV records ---------------------------------------
    {
        std::string error;

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "account.csv",
                                "field,value\ncash,not-a-number\nrealized_pnl,0\n"
                                "next_trade_id,2\n");
                  },
                  error),
              "a non-numeric cash value is rejected");

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "holdings.csv",
                                "symbol,quantity,average_cost,total_cost\nAAPL,1,100\n");
                  },
                  error),
              "a holding with too few columns is rejected");

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "trades.csv",
                                "id,timestamp,symbol,side,quantity,price,total\n"
                                "1,2026-12-08 10:00:00,AAPL,HOLD,1,100,100\n");
                  },
                  error),
              "an unknown transaction side is rejected");

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "trades.csv",
                                "id,timestamp,symbol,side,quantity,price,total\n"
                                "1,not-a-timestamp,AAPL,BUY,1,100,100\n");
                  },
                  error),
              "an invalid timestamp is rejected");

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "account.csv",
                                "cash,realized_pnl,next_trade_id\n100000,0,1\n");
                  },
                  error),
              "a wrong account.csv header is rejected");
    }

    // --- 14. Invalid quantities, prices and balances ---------------------
    {
        std::string error;

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "holdings.csv",
                                "symbol,quantity,average_cost,total_cost\nAAPL,0,100,0\n");
                  },
                  error),
              "a zero holding quantity is rejected");

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "holdings.csv",
                                "symbol,quantity,average_cost,total_cost\nAAPL,1,-100,-100\n");
                  },
                  error),
              "a negative average cost is rejected");

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "holdings.csv",
                                "symbol,quantity,average_cost,total_cost\nAAPL,2,100,100\n");
                  },
                  error),
              "a cost basis that disagrees with quantity is rejected");

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "account.csv",
                                "field,value\ncash,-5\nrealized_pnl,0\nnext_trade_id,2\n");
                  },
                  error),
              "a negative cash balance is rejected");

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "trades.csv",
                                "id,timestamp,symbol,side,quantity,price,total\n"
                                "1,2026-12-08 10:00:00,AAPL,BUY,0,100,0\n");
                  },
                  error),
              "a zero transaction quantity is rejected");

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "trades.csv",
                                "id,timestamp,symbol,side,quantity,price,total\n"
                                "1,2026-12-08 10:00:00,AAPL,BUY,1,-100,-100\n");
                  },
                  error),
              "a negative transaction price is rejected");

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "trades.csv",
                                "id,timestamp,symbol,side,quantity,price,total\n"
                                "1,2026-12-08 10:00:00,AAPL,BUY,2,100,100\n");
                  },
                  error),
              "a transaction total that disagrees with quantity * price is rejected");
    }

    // --- 15. Unknown tickers and indices ---------------------------------
    {
        std::string error;

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "holdings.csv",
                                "symbol,quantity,average_cost,total_cost\nZZZZ,1,100,100\n");
                  },
                  error),
              "an unknown holding ticker is rejected");

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "holdings.csv",
                                "symbol,quantity,average_cost,total_cost\n^GSPC,1,100,100\n");
                  },
                  error),
              "an index is rejected as a holding");

        check(corruptingLoadFails(
                  prices,
                  [](const fs::path& directory)
                  {
                      writeText(directory / "trades.csv",
                                "id,timestamp,symbol,side,quantity,price,total\n"
                                "1,2026-12-08 10:00:00,ZZZZ,BUY,1,100,100\n");
                  },
                  error),
              "an unknown transaction ticker is rejected");
    }

    // --- 16. Interrupted / failed save -----------------------------------
    {
        TempDirectory directory;
        prices.setPrice("AAPL", 100.0);
        TradingService account(prices);
        account.buy("AAPL", 2);

        std::string error;
        check(AccountRepository::save(account.exportState(), directory.string(), error),
              "the account saves before the simulated interruption");

        const std::string accountBefore =
            readText(directory.path() / AccountRepository::accountFileName());
        const std::string holdingsBefore =
            readText(directory.path() / AccountRepository::holdingsFileName());
        const std::string tradesBefore =
            readText(directory.path() / AccountRepository::tradesFileName());

        // A non-empty directory occupying the last temporary file name makes
        // that write fail after the other two were already written.
        const fs::path blocker =
            directory.path() / (std::string(AccountRepository::tradesFileName()) + ".tmp");
        fs::create_directories(blocker);
        writeText(blocker / "keep.txt", "busy");

        check(account.buy("AAPL", 1), "a second purchase changes the live account");
        const AccountState newer = account.exportState();

        std::string saveError;
        check(!AccountRepository::save(newer, directory.string(), saveError),
              "a save that cannot write its temporary files fails");
        check(!saveError.empty(), "the failed save reports a reason");
        check(readText(directory.path() / AccountRepository::accountFileName()) == accountBefore,
              "account.csv is unchanged after the failed save");
        check(readText(directory.path() / AccountRepository::holdingsFileName()) == holdingsBefore,
              "holdings.csv is unchanged after the failed save");
        check(readText(directory.path() / AccountRepository::tradesFileName()) == tradesBefore,
              "trades.csv is unchanged after the failed save");
        check(!fs::exists(directory.path() / "account.csv.tmp"),
              "leftover account.csv.tmp was cleaned up");

        fs::remove_all(blocker);
        check(AccountRepository::save(newer, directory.string(), saveError),
              "the save succeeds once the obstruction is removed");

        AccountState reloaded;
        check(loadFrom(directory.path(), reloaded, error) == AccountLoadResult::Loaded,
              "the replacement account loads");
        check(nearlyEqual(reloaded.cash, 99700.0),
              "the replacement account has the new cash balance");
        TradingService restored(prices);
        check(restored.applyState(reloaded, error),
              "the replacement account applies");
        check(restored.holdings().at("AAPL").quantity == 3,
              "the replacement account has three shares");
    }

    // --- 17. A failed load never modifies a live account -----------------
    {
        TempDirectory directory;
        prices.setPrice("AAPL", 100.0);
        TradingService writer(prices);
        writer.buy("AAPL", 1);

        std::string error;
        AccountRepository::save(writer.exportState(), directory.string(), error);
        writeText(directory.path() / "trades.csv",
                  "id,timestamp,symbol,side,quantity,price,total\n"
                  "1,2026-12-08 10:00:00,ZZZZ,BUY,1,100,100\n");

        TradingService live(prices);
        live.buy("MSFT", 2);
        const double cashBefore = live.getCash();
        const std::size_t holdingsBefore = live.holdings().size();
        const std::size_t tradesBefore = live.getTradeHistory().size();

        AccountState state;
        const AccountLoadResult result = loadFrom(directory.path(), state, error);
        check(result == AccountLoadResult::Failed, "corrupt saved data is rejected");

        // This is exactly how the application behaves: only apply a snapshot
        // that loaded successfully.
        if (result == AccountLoadResult::Loaded)
        {
            live.applyState(state, error);
        }
        check(nearlyEqual(live.getCash(), cashBefore),
              "a failed load leaves cash unchanged");
        check(live.holdings().size() == holdingsBefore,
              "a failed load leaves holdings unchanged");
        check(live.getTradeHistory().size() == tradesBefore,
              "a failed load leaves history unchanged");

        // applyState itself is also atomic: it rejects bad input without
        // touching the account.
        AccountState invalid = live.exportState();
        invalid.nextTradeId = 1; // transaction id 1 is already used
        std::string applyError;
        check(!live.applyState(invalid, applyError),
              "applyState rejects a next id that would reuse a transaction");
        check(nearlyEqual(live.getCash(), cashBefore),
              "a rejected snapshot leaves cash unchanged");
        check(live.getTradeHistory().size() == tradesBefore,
              "a rejected snapshot leaves history unchanged");

        AccountState indexState = live.exportState();
        indexState.holdings.clear();
        Holding indexHolding;
        indexHolding.symbol = "^GSPC";
        indexHolding.quantity = 1;
        indexHolding.avgCost = 100.0;
        indexHolding.totalCost = 100.0;
        indexState.holdings.push_back(indexHolding);
        check(!live.applyState(indexState, applyError),
              "applyState rejects an index as a holding");
        check(live.holdings().size() == holdingsBefore,
              "the rejected index snapshot leaves holdings unchanged");
    }

    // --- Saved files are human-readable ----------------------------------
    {
        TempDirectory directory;
        TradingService account(prices);
        prices.setPrice("AAPL", 100.0);
        account.buy("AAPL", 10);

        std::string error;
        check(AccountRepository::save(account.exportState(), directory.string(), error),
              "save a readable account");

        const std::string accountText =
            readText(directory.path() / AccountRepository::accountFileName());
        check(accountText.find("field,value") == 0,
              "account.csv starts with a readable key/value header");
        check(accountText.find("cash,99000") != std::string::npos,
              "account.csv contains the cash balance in plain text");

        const std::string holdingsText =
            readText(directory.path() / AccountRepository::holdingsFileName());
        check(holdingsText.find("symbol,quantity,average_cost,total_cost") == 0,
              "holdings.csv starts with a readable header");
        check(holdingsText.find("AAPL,10,100,1000") != std::string::npos,
              "holdings.csv contains the position in plain text");

        const std::string tradesText =
            readText(directory.path() / AccountRepository::tradesFileName());
        check(tradesText.find("id,timestamp,symbol,side,quantity,price,total") == 0,
              "trades.csv starts with a readable header");
        check(tradesText.find(",BUY,") != std::string::npos,
              "trades.csv contains the transaction side in plain text");
    }
}

} // namespace test
} // namespace marketlab

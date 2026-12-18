// Headless round-trip test for the Phase 6 persistence requirement: after real
// paper trades the account snapshot is saved, reloaded and applied to a fresh
// TradingService, so a restart resumes with exactly the same cash, holdings and
// chronological history.

#include <chrono>
#include <cmath>
#include <filesystem>
#include <string>

#include "FixedPriceProvider.hpp"
#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "persistence/AccountRepository.hpp"
#include "services/MarketService.hpp"
#include "services/TradingService.hpp"

namespace marketlab
{
namespace test
{
namespace
{

namespace fs = std::filesystem;

bool approx(double actual, double expected, double epsilon = 0.005)
{
    return std::fabs(actual - expected) <= epsilon;
}

/// Unique temporary directory that removes itself at the end of the test.
class TempDirectory
{
public:
    TempDirectory()
    {
        const auto stamp =
            std::chrono::steady_clock::now().time_since_epoch().count();
        path_ = fs::temp_directory_path() /
                ("marketlab_phase6_" + std::to_string(stamp));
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

private:
    fs::path path_;
};

} // namespace

void runTradePersistenceTests(const std::string& marketDirectory)
{
    std::cout << "\n[Suite] Persistence after real paper trades\n";

    MarketService market;
    check(market.load(marketDirectory), "market data loads for the persistence suite");
    if (!market.isLoaded())
    {
        std::cout << "      load error: " << market.loadError() << '\n';
        return;
    }

    const auto isTradable = [&market](const std::string& symbol) {
        const Instrument* instrument = market.findInstrument(symbol);
        return instrument != nullptr && instrument->tradable;
    };

    TempDirectory directory;

    FixedPriceProvider provider;
    provider.setPrice("AAPL", 100.0);
    provider.setPrice("MSFT", 200.0);
    TradingService trading(provider);

    check(trading.buy("AAPL", 5), "first buy executes before saving");
    provider.setPrice("AAPL", 120.0);
    check(trading.sell("AAPL", 2), "profitable sell executes before saving");
    check(trading.buy("MSFT", 2), "second position executes before saving");
    check(approx(trading.getCash(), 99340.0), "cash after three fills is correct");
    check(approx(trading.getRealizedPnL(), 40.0), "realized profit is recorded");

    std::string error;
    check(AccountRepository::save(trading.exportState(), directory.path().string(), error),
          "account saves after the trades");
    check(fs::exists(directory.path() / AccountRepository::accountFileName()) &&
              fs::exists(directory.path() / AccountRepository::holdingsFileName()) &&
              fs::exists(directory.path() / AccountRepository::tradesFileName()),
          "all three account files exist after saving");

    AccountState loaded;
    const AccountLoadResult result =
        AccountRepository::load(directory.path().string(), loaded, error, isTradable);
    check(result == AccountLoadResult::Loaded, "the saved account reloads cleanly");
    check(approx(loaded.cash, 99340.0), "reloaded cash matches the live account");
    check(approx(loaded.realizedPnL, 40.0), "reloaded realized P/L matches");
    check(loaded.nextTradeId == 4, "the next trade id continues after the saved history");
    checkEqual(loaded.holdings.size(), 2, "both holdings reload");
    checkEqual(loaded.trades.size(), 3, "the complete history reloads");
    check(loaded.holdings[0].symbol == "AAPL" && loaded.holdings[0].quantity == 3,
          "the AAPL position keeps three shares");
    check(approx(loaded.holdings[0].avgCost, 100.0), "weighted average cost survives the round trip");
    check(approx(loaded.holdings[0].totalCost, 300.0), "remaining cost basis survives the round trip");
    check(loaded.holdings[1].symbol == "MSFT" && loaded.holdings[1].quantity == 2,
          "the MSFT position survives the round trip");
    check(loaded.trades[0].id == 1 && loaded.trades[1].id == 2 && loaded.trades[2].id == 3,
          "transaction ids stay in chronological order");
    check(loaded.trades[0].side == TradeSide::Buy && loaded.trades[1].side == TradeSide::Sell &&
              loaded.trades[2].side == TradeSide::Buy,
          "buy/sell sides survive the round trip");
    check(approx(loaded.trades[1].price, 120.0) && approx(loaded.trades[1].total, 240.0),
          "the historical fill price and total are preserved");

    // --- A fresh service resumes exactly where the first one stopped ------
    FixedPriceProvider reopenedProvider;
    reopenedProvider.setPrice("AAPL", 120.0);
    reopenedProvider.setPrice("MSFT", 205.0);
    TradingService reopened(reopenedProvider);
    check(reopened.applyState(loaded, error), "a fresh TradingService applies the saved snapshot");
    check(approx(reopened.getCash(), 99340.0), "restored cash matches after applyState");
    check(approx(reopened.getRealizedPnL(), 40.0), "restored realized P/L matches after applyState");
    checkEqual(reopened.getTradeHistory().size(), 3, "restored history has every transaction");
    check(reopened.holdings().at("AAPL").quantity == 3, "restored AAPL shares are correct");
    check(approx(reopened.getEquity(), 100110.0, 0.01),
          "restored equity uses the latest historical prices");
    check(approx(reopened.getUnrealizedPnL(), 70.0, 0.01),
          "restored unrealized P/L uses the latest historical prices");
    check(approx(reopened.getTotalPnL(), 110.0, 0.01), "restored total P/L combines both parts");

    // --- A trade after the restart is saved and reloads again -------------
    check(reopened.buy("MSFT", 1), "a post-restart trade executes");
    check(AccountRepository::save(reopened.exportState(), directory.path().string(), error),
          "the account saves again after the post-restart trade");

    AccountState reloaded;
    check(AccountRepository::load(directory.path().string(), reloaded, error, isTradable) ==
              AccountLoadResult::Loaded,
          "the updated account reloads");
    checkEqual(reloaded.trades.size(), 4, "the new trade is appended to the saved history");
    check(reloaded.nextTradeId == 5, "the next transaction id advances after saving");
    check(reloaded.holdings[1].symbol == "MSFT" && reloaded.holdings[1].quantity == 3,
          "the appended trade updates the saved holding");
    check(approx(reloaded.cash, 99135.0), "cash after the appended trade is preserved");

    // --- Commodity tickers containing '=' survive the round trip ----------
    {
        TempDirectory commodityDirectory;
        FixedPriceProvider commodityProvider;
        commodityProvider.setPrice("GC=F", 3800.0);
        TradingService commodityAccount(commodityProvider);

        check(commodityAccount.buy("GC=F", 2), "gold units execute before saving");
        check(AccountRepository::save(commodityAccount.exportState(),
                                      commodityDirectory.path().string(), error),
              "an account holding gold saves (the '=' separator is accepted)");

        AccountState goldState;
        check(AccountRepository::load(commodityDirectory.path().string(), goldState, error,
                                      isTradable) == AccountLoadResult::Loaded,
              "the gold account reloads cleanly");
        checkEqual(goldState.holdings.size(), 1, "the gold holding reloads");
        check(goldState.holdings[0].symbol == "GC=F" && goldState.holdings[0].quantity == 2,
              "the gold ticker and quantity survive the round trip");
        checkEqual(goldState.trades.size(), 1, "the commodity trade reloads");
        check(goldState.trades[0].symbol == "GC=F" && goldState.trades[0].side == TradeSide::Buy,
              "the commodity transaction keeps its symbol and side");
    }
}

} // namespace test
} // namespace marketlab

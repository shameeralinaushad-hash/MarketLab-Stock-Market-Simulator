// Tests for TradingService: account initialization, buy/sell rules,
// weighted average cost accounting, partial sales, realized profit,
// input validation, and transaction recording.
//
// Two suites are provided:
//   * runTradingServiceTests          - drives TradingService with real market data.
//   * runTradingDifferentPriceTests   - drives the real buy/sell methods with a
//     controllable in-memory price provider so the specification's
//     different-price weighted-average example executes end to end.

#include <cmath>
#include <string>
#include <vector>

#include "FixedPriceProvider.hpp"
#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "services/MarketService.hpp"
#include "services/PriceProvider.hpp"
#include "services/TradingService.hpp"
#include "domain/Trade.hpp"

namespace marketlab
{
namespace test
{
namespace
{

/// Read the latest close as a plain double, or false when unavailable.
bool closeOf(MarketService& market, const std::string& symbol, double& out)
{
    PricePoint pp;
    if (!market.latestPrice(symbol, pp)) return false;
    out = pp.close;
    return true;
}

bool nearlyEqual(double a, double b)
{
    return std::fabs(a - b) < 1e-6;
}

/// Mirror the service's two-decimal rounding so cash expectations match exactly.
double roundCents(double value)
{
    return std::round(value * 100.0) / 100.0;
}

std::size_t tradableCount(MarketService& market)
{
    std::size_t n = 0;
    for (const Instrument& inst : market.instruments())
    {
        if (inst.tradable) ++n;
    }
    return n;
}

} // namespace

void runTradingServiceTests(const std::string& marketDirectory)
{
    std::cout << "\n[Suite] TradingService\n";

    MarketService market;
    check(market.load(marketDirectory), "market data loads for trading");
    if (!market.isLoaded())
    {
        std::cout << "      load error: " << market.loadError() << '\n';
        return;
    }

    // --- 1. Account initialization ---------------------------------------
    TradingService service(market);
    check(nearlyEqual(service.getCash(), 100000.0), "initial cash is $100,000");
    check(nearlyEqual(service.getEquity(), 100000.0),
          "initial equity equals cash (no holdings)");
    check(service.getTradeHistory().empty(), "initial trade history is empty");
    check(nearlyEqual(service.getRealizedPnL(), 0.0), "initial realized P/L is zero");
    check(nearlyEqual(service.getUnrealizedPnL(), 0.0), "initial unrealized P/L is zero");
    check(nearlyEqual(service.getTotalPnL(), 0.0), "initial total P/L is zero");

    // --- 2. Successful purchase ------------------------------------------
    double aapl = 0.0;
    check(closeOf(market, "AAPL", aapl), "AAPL has a latest close");
    check(service.buy("AAPL", 10), "buy 10 AAPL succeeds");
    check(nearlyEqual(service.getCash(), roundCents(100000.0 - 10.0 * aapl)),
          "cash decreased by exactly quantity * price");
    check(service.getTradeHistory().size() == 1, "one trade recorded after the buy");

    // --- 3. Multiple purchases of the same stock --------------------------
    // The real dataset has a single latest close, so a second buy happens at
    // the same price; the weighted-average result is checked in the numeric
    // section below using a controlled sequence.
    check(service.buy("AAPL", 5), "a second AAPL purchase succeeds");
    check(service.getTradeHistory().size() == 2, "two trades recorded after two buys");

    // The service rounds cash to cents after each trade, so replicate that.
    double expectedCashAfterBuys = roundCents(100000.0 - 10.0 * aapl);
    expectedCashAfterBuys = roundCents(expectedCashAfterBuys - 5.0 * aapl);
    check(nearlyEqual(service.getCash(), expectedCashAfterBuys),
          "cash after 15 AAPL shares is initial minus 15 * price");

    // --- 3b. Average cost through the service (same-price repeated buys) ---
    {
        const auto it = service.holdings().find("AAPL");
        check(it != service.holdings().end(), "AAPL is present in the portfolio");
        if (it != service.holdings().end())
        {
            check(it->second.quantity == 15, "holding quantity is 15 after two buys");
            check(nearlyEqual(it->second.avgCost, roundCents(aapl)),
                  "average cost equals the execution price when both buys share a price");
            check(nearlyEqual(it->second.totalCost, roundCents(15.0 * aapl)),
                  "cost basis is quantity * average cost");
        }
    }

    // --- 4. Insufficient cash rejection ----------------------------------
    double cashBefore = service.getCash();
    std::size_t tradesBefore = service.getTradeHistory().size();
    check(!service.buy("AAPL", 1000000), "buying more than cash allows is rejected");
    check(nearlyEqual(service.getCash(), cashBefore),
          "rejected purchase leaves cash unchanged");
    check(service.getTradeHistory().size() == tradesBefore,
          "rejected purchase is not recorded");

    // --- 5. Overselling rejection ----------------------------------------
    check(!service.sell("AAPL", 1000000), "selling more shares than owned is rejected");
    check(nearlyEqual(service.getCash(), cashBefore),
          "rejected sale leaves cash unchanged");
    check(service.getTradeHistory().size() == tradesBefore,
          "rejected sale is not recorded");

    // --- 6. Zero / negative quantity rejection ---------------------------
    check(!service.buy("AAPL", 0), "buying zero shares is rejected");
    check(!service.buy("AAPL", -1), "buying a negative quantity is rejected");
    check(!service.sell("AAPL", 0), "selling zero shares is rejected");
    check(!service.sell("AAPL", -1), "selling a negative quantity is rejected");
    check(nearlyEqual(service.getCash(), cashBefore),
          "invalid quantities leave cash unchanged");
    check(service.getTradeHistory().size() == tradesBefore,
          "invalid quantities are not recorded");

    // --- 7. Index purchase rejection -------------------------------------
    check(!service.buy("^GSPC", 1), "buying ^GSPC is rejected");
    check(!service.buy("^IXIC", 1), "buying ^IXIC is rejected");
    check(!service.buy("^DJI", 1), "buying ^DJI is rejected");
    check(nearlyEqual(service.getCash(), cashBefore),
          "index purchases leave cash unchanged");

    // --- 8. Unknown ticker rejection -------------------------------------
    check(!service.buy("ZZZZ", 1), "buying an unknown ticker is rejected");
    check(!service.sell("ZZZZ", 1), "selling an unknown ticker is rejected");
    check(nearlyEqual(service.getCash(), cashBefore),
          "unknown ticker attempts leave cash unchanged");

    // --- 9. Partial sale + realized profit --------------------------------
    double realizedBefore = service.getRealizedPnL();
    check(service.sell("AAPL", 5), "partially selling AAPL succeeds");
    // Both buys used the same price, so average cost equals that price and the
    // realized profit of this sale is zero.
    double expectedRealized = 0.0;
    check(nearlyEqual(service.getRealizedPnL(), realizedBefore + expectedRealized),
          "partial sale realizes proceeds minus cost basis");
    {
        const auto it = service.holdings().find("AAPL");
        check(it != service.holdings().end(), "AAPL still held after a partial sale");
        if (it != service.holdings().end())
        {
            check(it->second.quantity == 10, "partial sale reduced the quantity to 10");
            check(nearlyEqual(it->second.avgCost, roundCents(aapl)),
                  "average cost is unchanged by a partial sale");
            check(nearlyEqual(it->second.totalCost, roundCents(10.0 * aapl)),
                  "remaining cost basis is proportional to the remaining shares");
        }
    }

    // --- 10. Complete sale ------------------------------------------------
    double msft = 0.0;
    check(closeOf(market, "MSFT", msft), "MSFT has a latest close");
    check(service.buy("MSFT", 4), "buy 4 MSFT succeeds");
    check(service.sell("MSFT", 4), "selling all 4 MSFT succeeds");
    check(!service.sell("MSFT", 1), "selling a fully-closed position is rejected");

    // --- 11. Every successful trade recorded exactly once -----------------
    const std::vector<Trade> history = service.getTradeHistory();
    check(history.size() == 5, "exactly five successful trades are recorded");
    bool idsIncrease = true;
    bool idsUnique = true;
    for (std::size_t i = 0; i < history.size(); ++i)
    {
        if (i > 0 && history[i].id <= history[i - 1].id) idsIncrease = false;
        for (std::size_t j = i + 1; j < history.size(); ++j)
        {
            if (history[i].id == history[j].id) idsUnique = false;
        }
    }
    check(idsIncrease, "transaction ids strictly increase (chronological order)");
    check(idsUnique, "transaction ids are unique");
    check(history.front().side == TradeSide::Buy, "first recorded trade is the first BUY");

    // --- 12. Portfolio consistency ----------------------------------------
    double equity = service.getEquity();
    check(equity > 0.0, "equity stays positive");
    check(nearlyEqual(service.getTotalPnL(),
                      service.getRealizedPnL() + service.getUnrealizedPnL()),
          "total P/L equals realized + unrealized");

    // --- 13. Weighted-average numerical example ---------------------------
    // Buy 10 @ 100, buy 10 @ 120  -> qty 20, basis 2200, avg 110.
    // Sell 5 @ 130 -> remaining qty 15, basis 1650, avg 110, realized +100.
    // The latest close cannot be chosen, so verify the arithmetic used by the
    // service via a small reference computation with the same formulas.
    {
        double quantity = 10.0;
        double avgCost = 100.0;
        double totalCost = quantity * avgCost; // 1000

        // second buy: 10 @ 120
        double newQty = 10.0;
        double buyPrice = 120.0;
        double weightedAvg = (quantity * avgCost + newQty * buyPrice) / (quantity + newQty);
        quantity += newQty;
        totalCost += newQty * buyPrice;
        avgCost = weightedAvg;

        check(nearlyEqual(quantity, 20.0), "weighted example: quantity is 20");
        check(nearlyEqual(totalCost, 2200.0), "weighted example: cost basis is $2,200");
        check(nearlyEqual(avgCost, 110.0), "weighted example: average cost is $110");

        // partial sale: 5 @ 130
        double sellQty = 5.0;
        double sellPrice = 130.0;
        double costOfSold = sellQty * avgCost;      // 550
        double proceeds = sellQty * sellPrice;       // 650
        double realized = proceeds - costOfSold;     // 100
        quantity -= sellQty;
        totalCost = quantity * avgCost;              // 15 * 110 = 1650

        check(nearlyEqual(quantity, 15.0), "weighted example: remaining quantity is 15");
        check(nearlyEqual(totalCost, 1650.0), "weighted example: remaining basis is $1,650");
        check(nearlyEqual(avgCost, 110.0), "weighted example: average cost stays $110");
        check(nearlyEqual(realized, 100.0), "weighted example: realized profit is $100");
    }

    // --- 14. Label check: prices are historical, indices display-only -----
    double indexClose = 0.0;
    check(closeOf(market, "^GSPC", indexClose), "the index still has a close for display");
    check(!service.buy("^GSPC", 1), "the index can be displayed but never bought");

    // Commodities are tradable instruments with their own historical closes.
    TradingService commodityAccount(market);
    double goldClose = 0.0;
    check(closeOf(market, "GC=F", goldClose), "gold has a historical close");
    check(commodityAccount.buy("GC=F", 1), "gold can be bought like any tradable instrument");
    check(nearlyEqual(commodityAccount.getCash(), kStartingCash - roundCents(goldClose)),
          "the gold purchase debits its historical close");

    check(tradableCount(market) == 28, "the snapshot offers 28 tradable instruments");
}

// Executes the specification's different-price example through the real
// TradingService buy/sell methods using a controllable price provider.
void runTradingDifferentPriceTests()
{
    std::cout << "\n[Suite] TradingService (controllable execution prices)\n";

    FixedPriceProvider prices;
    prices.setPrice("AAPL", 100.0);
    prices.setNonTradable("^GSPC"); // index is visible but not tradable

    TradingService service(prices);

    // 1. Buy 10 @ $100.
    check(service.buy("AAPL", 10), "buy 10 AAPL at $100 succeeds");
    check(nearlyEqual(service.getCash(), 99000.0), "cash is $99,000 after buying 10 @ $100");
    {
        const auto it = service.holdings().find("AAPL");
        check(it != service.holdings().end(), "AAPL position exists after first buy");
        check(it->second.quantity == 10, "quantity is 10 after first buy");
        check(nearlyEqual(it->second.avgCost, 100.0), "average cost is $100 after first buy");
        check(nearlyEqual(it->second.totalCost, 1000.0), "cost basis is $1,000 after first buy");
    }

    // 2. Market moves: buy 10 more @ $120.
    prices.setPrice("AAPL", 120.0);
    check(service.buy("AAPL", 10), "buy 10 AAPL at $120 succeeds");
    check(nearlyEqual(service.getCash(), 97800.0), "cash is $97,800 after buying 10 @ $120");
    {
        const auto it = service.holdings().find("AAPL");
        check(it != service.holdings().end(), "AAPL position exists after second buy");
        check(it->second.quantity == 20, "quantity is 20 (10 + 10)");
        check(nearlyEqual(it->second.totalCost, 2200.0), "total cost basis is $2,200");
        check(nearlyEqual(it->second.avgCost, 110.0), "weighted average cost is $110");
    }

    // 3. Market moves again: sell 5 @ $130.
    prices.setPrice("AAPL", 130.0);
    check(service.sell("AAPL", 5), "sell 5 AAPL at $130 succeeds");
    check(nearlyEqual(service.getCash(), 98450.0), "cash is $98,450 after selling 5 @ $130 (+$650)");
    {
        const auto it = service.holdings().find("AAPL");
        check(it != service.holdings().end(), "AAPL position remains after partial sale");
        check(it->second.quantity == 15, "remaining quantity is 15");
        check(nearlyEqual(it->second.totalCost, 1650.0), "remaining cost basis is $1,650");
        check(nearlyEqual(it->second.avgCost, 110.0), "remaining average cost stays $110");
    }
    check(nearlyEqual(service.getRealizedPnL(), 100.0),
          "realized P/L is $100 (5 * ($130 - $110))");

    // 4. All three transactions recorded exactly once, with sizes and prices.
    const std::vector<Trade> history = service.getTradeHistory();
    check(history.size() == 3, "exactly three transactions are recorded");
    check(history[0].side == TradeSide::Buy && history[0].quantity == 10 &&
              nearlyEqual(history[0].price, 100.0),
          "transaction 1: BUY 10 @ $100");
    check(history[1].side == TradeSide::Buy && history[1].quantity == 10 &&
              nearlyEqual(history[1].price, 120.0),
          "transaction 2: BUY 10 @ $120");
    check(history[2].side == TradeSide::Sell && history[2].quantity == 5 &&
              nearlyEqual(history[2].price, 130.0),
          "transaction 3: SELL 5 @ $130");
    check(history[0].id == 1 && history[1].id == 2 && history[2].id == 3,
          "transaction ids are 1, 2, 3 in chronological order");

    // 5. Failed transactions leave the whole account state unchanged.
    const double cashBefore = service.getCash();
    const Holding holdingBefore = service.holdings().at("AAPL");
    const double realizedBefore = service.getRealizedPnL();

    check(!service.buy("AAPL", 1000000), "insufficient cash is rejected");
    check(!service.buy("AAPL", 0), "zero quantity is rejected");
    check(!service.buy("AAPL", -5), "negative quantity is rejected");
    check(!service.buy("^GSPC", 1), "buying a non-tradable index is rejected");
    check(!service.buy("ZZZZ", 1), "buying an unknown ticker is rejected");
    check(!service.sell("AAPL", 1000), "overselling is rejected");
    check(!service.sell("ZZZZ", 1), "selling an unknown ticker is rejected");

    check(nearlyEqual(service.getCash(), cashBefore),
          "cash is unchanged after the failed attempts");
    check(nearlyEqual(service.getRealizedPnL(), realizedBefore),
          "realized P/L is unchanged after the failed attempts");
    check(service.holdings().size() == 1, "holdings map is unchanged after failures");
    {
        const Holding& after = service.holdings().at("AAPL");
        check(after.quantity == holdingBefore.quantity &&
                  nearlyEqual(after.avgCost, holdingBefore.avgCost) &&
                  nearlyEqual(after.totalCost, holdingBefore.totalCost),
              "AAPL quantity, average cost and basis are unchanged after failures");
    }
    check(service.getTradeHistory().size() == 3,
          "no failed attempt was added to the transaction history");
}

} // namespace test
} // namespace marketlab
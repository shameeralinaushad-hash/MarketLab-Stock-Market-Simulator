// Headless tests for the buy/sell ticket: quantity parsing, every validation
// message and the mapping from a confirmed order onto the existing
// TradingService. No SFML and no window are involved.

#include <cmath>
#include <string>

#include "FixedPriceProvider.hpp"
#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "services/MarketService.hpp"
#include "services/TradingService.hpp"
#include "ui/TradeTicket.hpp"

namespace marketlab
{
namespace test
{
namespace
{

bool approx(double actual, double expected, double epsilon = 0.005)
{
    return std::fabs(actual - expected) <= epsilon;
}

bool contains(const std::string& text, const std::string& needle)
{
    return text.find(needle) != std::string::npos;
}

} // namespace

void runTradeTicketTests(const std::string& marketDirectory)
{
    std::cout << "\n[Suite] Trade ticket validation and execution\n";

    MarketService market;
    check(market.load(marketDirectory), "market data loads for the trade ticket suite");
    if (!market.isLoaded())
    {
        std::cout << "      load error: " << market.loadError() << '\n';
        return;
    }

    PricePoint latestAapl;
    check(market.latestPrice("AAPL", latestAapl), "AAPL has a historical close");
    const double expectedPrice = std::round(latestAapl.close * 100.0) / 100.0;

    // --- Quantity parsing --------------------------------------------------
    {
        int quantity = 0;
        check(ui::parseQuantity("5", quantity) && quantity == 5, "plain digits parse");
        check(ui::parseQuantity(" 12 ", quantity) && quantity == 12, "surrounding spaces are trimmed");
        check(ui::parseQuantity("+7", quantity) && quantity == 7, "a leading plus parses");
        check(ui::parseQuantity("-3", quantity) && quantity == -3,
              "a negative quantity parses so validation can explain it");
        check(ui::parseQuantity("0", quantity) && quantity == 0, "zero parses but stays zero");
        check(!ui::parseQuantity("", quantity), "empty text is rejected");
        check(!ui::parseQuantity("   ", quantity), "whitespace-only text is rejected");
        check(!ui::parseQuantity("1.5", quantity), "fractional shares are rejected");
        check(!ui::parseQuantity("12a", quantity), "letters are rejected");
        check(!ui::parseQuantity("99999999999999999999", quantity), "overflow is rejected");
    }

    FixedPriceProvider provider;
    provider.setPrice("AAPL", 100.0);
    provider.setPrice("MSFT", 200.0);
    TradingService trading(provider);

    // --- Unknown ticker and indices ---------------------------------------
    {
        const ui::TradePreview unknown =
            ui::previewTrade(market, trading, "NOPE", ui::TradeAction::Buy, 1);
        check(!unknown.valid && contains(unknown.problem, "Unknown ticker"),
              "unknown tickers are rejected with a clear message");

        const ui::TradePreview index =
            ui::previewTrade(market, trading, "^IXIC", ui::TradeAction::Buy, 1);
        check(!index.valid && contains(index.problem, "display-only"),
              "indices are rejected as display-only instruments");

        PricePoint indexClose;
        check(market.latestPrice("^IXIC", indexClose) && index.price > 0.0 &&
                  approx(index.price, indexClose.close),
              "the rejected index ticket still shows its real historical close");
    }

    // --- Quantity validation ----------------------------------------------
    {
        const ui::TradePreview zero =
            ui::previewTrade(market, trading, "AAPL", ui::TradeAction::Buy, 0);
        check(!zero.valid && contains(zero.problem, "positive"),
              "zero quantity is rejected before execution");

        const ui::TradePreview negative =
            ui::previewTrade(market, trading, "AAPL", ui::TradeAction::Sell, -4);
        check(!negative.valid && contains(negative.problem, "positive"),
              "negative quantity is rejected before execution");
    }

    // --- Cash and holdings guards -----------------------------------------
    {
        const ui::TradePreview tooExpensive =
            ui::previewTrade(market, trading, "AAPL", ui::TradeAction::Buy, 100000);
        check(!tooExpensive.valid && contains(tooExpensive.problem, "Not enough cash"),
              "buying beyond available cash is rejected");
        check(approx(tooExpensive.cash, 100000.0), "the preview reports available cash");

        const ui::TradePreview oversell =
            ui::previewTrade(market, trading, "AAPL", ui::TradeAction::Sell, 1);
        check(!oversell.valid && contains(oversell.problem, "do not own"),
              "selling a stock with no position is rejected");
    }

    // --- Valid buy preview -------------------------------------------------
    {
        const ui::TradePreview preview =
            ui::previewTrade(market, trading, "AAPL", ui::TradeAction::Buy, 3);
        check(preview.valid, "a well-formed buy preview is valid");
        check(approx(preview.price, expectedPrice), "preview uses the latest historical close");
        check(approx(preview.total, expectedPrice * 3.0, 0.005),
              "preview total equals shares times execution price");
        check(preview.heldQuantity == 0 && preview.problem.empty(),
              "preview reports the current holding and no problem");
    }

    // --- Successful execution goes through TradingService ------------------
    {
        const ui::TradeExecution bought =
            ui::executeTrade(trading, market, "AAPL", ui::TradeAction::Buy, 2);
        check(bought.success && bought.hasTrade, "a valid buy executes");
        check(approx(bought.trade.price, 100.0), "execution uses the provider's simulated price");
        check(approx(bought.trade.total, 200.0), "the recorded total matches the fill");
        check(contains(bought.message, "Bought") && contains(bought.message, "AAPL"),
              "success message names the action and ticker");
        checkEqual(trading.getTradeHistory().size(), 1, "the trade is recorded once");
        check(approx(trading.getCash(), 99800.0), "cash is debited by the executed total");
        check(trading.holdings().at("AAPL").quantity == 2, "the new position has two shares");
    }

    // --- Overselling after a position exists -------------------------------
    {
        const ui::TradePreview oversell =
            ui::previewTrade(market, trading, "AAPL", ui::TradeAction::Sell, 3);
        check(!oversell.valid && contains(oversell.problem, "at most 2"),
              "selling more than the holding is rejected with the maximum");

        const ui::TradeExecution rejected =
            ui::executeTrade(trading, market, "AAPL", ui::TradeAction::Sell, 3);
        check(!rejected.success && !rejected.hasTrade, "a rejected sell records nothing");
        checkEqual(trading.getTradeHistory().size(), 1, "history is unchanged after rejection");

        const ui::TradeExecution sold =
            ui::executeTrade(trading, market, "AAPL", ui::TradeAction::Sell, 1);
        check(sold.success && contains(sold.message, "Sold"), "a valid sell executes");
        check(approx(trading.getCash(), 99900.0), "cash is credited by the sale");
        check(trading.holdings().at("AAPL").quantity == 1, "the position shrinks to one share");
        checkEqual(trading.getTradeHistory().size(), 2, "the sale is appended to history");
    }

    // --- Commodities trade in whole units ----------------------------------
    {
        FixedPriceProvider commodityProvider;
        commodityProvider.setPrice("GC=F", 3800.0);
        TradingService commodityTrading(commodityProvider);

        const ui::TradePreview goldBuy =
            ui::previewTrade(market, commodityTrading, "GC=F", ui::TradeAction::Buy, 1);
        check(goldBuy.valid && goldBuy.commodity, "gold is a valid commodity preview");
        check(goldBuy.price > 0.0, "the commodity preview carries its historical close");

        const ui::TradePreview noGold =
            ui::previewTrade(market, commodityTrading, "GC=F", ui::TradeAction::Sell, 1);
        check(!noGold.valid && contains(noGold.problem, "units"),
              "the empty commodity holding is described in units, not shares");

        const ui::TradeExecution goldBought =
            ui::executeTrade(commodityTrading, market, "GC=F", ui::TradeAction::Buy, 2);
        check(goldBought.success && contains(goldBought.message, "units of GC=F"),
              "the commodity fill message reports units");
        check(commodityTrading.holdings().at("GC=F").quantity == 2,
              "the gold position holds two units");
    }

    // --- Backend refusal is surfaced, not hidden ---------------------------
    {
        FixedPriceProvider closedProvider;
        closedProvider.setPrice("MSFT", 200.0);
        closedProvider.setNonTradable("MSFT");
        TradingService closedMarket(closedProvider);

        const ui::TradePreview preview =
            ui::previewTrade(market, closedMarket, "MSFT", ui::TradeAction::Buy, 1);
        check(preview.valid, "the preview trusts the snapshot, which marks MSFT tradable");

        const ui::TradeExecution refused =
            ui::executeTrade(closedMarket, market, "MSFT", ui::TradeAction::Buy, 1);
        check(!refused.success && contains(refused.message, "could not be executed"),
              "a provider refusal becomes a clear ticket error");
        checkEqual(closedMarket.getTradeHistory().size(), 0, "no trade is recorded on refusal");
    }

    // --- Rejected orders never change the account --------------------------
    {
        const double cashBefore = trading.getCash();
        const std::size_t tradesBefore = trading.getTradeHistory().size();
        const ui::TradeExecution unknown =
            ui::executeTrade(trading, market, "^GSPC", ui::TradeAction::Buy, 1);
        check(!unknown.success, "the execution path rejects an index even when called directly");
        check(approx(trading.getCash(), cashBefore) &&
                  trading.getTradeHistory().size() == tradesBefore,
              "rejected orders leave cash and history untouched");
    }
}

} // namespace test
} // namespace marketlab

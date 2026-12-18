// Headless tests for the dashboard view model: account cards, watchlist rows,
// index rows, chart series and the portfolio preview must all be derived from
// the real MarketService / TradingService data.

#include <algorithm>
#include <cmath>
#include <string>

#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "services/MarketService.hpp"
#include "services/TradingService.hpp"
#include "ui/DashboardModel.hpp"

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

} // namespace

void runDashboardModelTests(const std::string& marketDirectory)
{
    std::cout << "\n[Suite] Dashboard model (real data + account)\n";

    MarketService market;
    check(market.load(marketDirectory), "market data loads for the dashboard model");
    if (!market.isLoaded())
    {
        std::cout << "      load error: " << market.loadError() << '\n';
        return;
    }

    TradingService trading(market);
    const ui::DashboardModel fresh = ui::buildDashboardModel(market, trading, "AAPL");

    // --- Snapshot metadata ------------------------------------------------
    check(fresh.marketLoaded, "model reports that the market is loaded");
    checkEqual(fresh.instrumentCount, 31, "model counts all instruments");
    checkEqual(fresh.stockCount, 25, "model counts the 25 stocks");
    checkEqual(fresh.commodityCount, 3, "model counts the three commodities");
    checkEqual(fresh.indexCount, 3, "model counts the three indices");
    checkEqual(fresh.priceRecordCount, market.priceRecordCount(),
               "model counts every price row");
    std::string latestSession;
    for (const Instrument& instrument : market.instruments())
    {
        if (!instrument.history.empty() && instrument.history.back().date > latestSession)
        {
            latestSession = instrument.history.back().date;
        }
    }
    check(!latestSession.empty() && fresh.asOfDate == latestSession,
          "model reports the latest session date");

    // --- Fresh account cards ---------------------------------------------
    check(approx(fresh.account.cash, 100000.0), "fresh account has USD 100,000 cash");
    check(approx(fresh.account.equity, 100000.0), "fresh equity equals starting cash");
    check(approx(fresh.account.invested, 0.0), "fresh account has nothing invested");
    check(approx(fresh.account.totalPnL, 0.0), "fresh total P/L is zero");
    check(approx(fresh.account.realizedPnL, 0.0), "fresh realized P/L is zero");
    check(approx(fresh.account.unrealizedPnL, 0.0), "fresh unrealized P/L is zero");
    check(approx(fresh.account.returnPercent, 0.0), "fresh return percentage is zero");
    checkEqual(fresh.account.positionCount, 0, "fresh account has no positions");
    checkEqual(fresh.account.tradeCount, 0, "fresh account has no trades");
    check(fresh.holdings.empty(), "fresh portfolio preview is empty");

    // --- Watchlist --------------------------------------------------------
    checkEqual(fresh.marketRows.size(), 8, "watchlist has eight stocks");
    const std::string expectedSymbols[8] = {"AAPL", "MSFT", "NVDA", "GOOGL",
                                            "AMZN", "TSLA", "META", "JPM"};
    bool symbolsMatch = fresh.marketRows.size() == 8;
    bool rowsHaveData = true;
    bool changesConsistent = true;
    bool sparklinesPresent = true;
    for (std::size_t i = 0; i < fresh.marketRows.size(); ++i)
    {
        const ui::MarketRowModel& row = fresh.marketRows[i];
        symbolsMatch = symbolsMatch && i < 8 && row.symbol == expectedSymbols[i];
        rowsHaveData = rowsHaveData && row.available && row.latest > 0.0 && row.name != row.symbol;
        changesConsistent = changesConsistent &&
                            approx(row.change, row.latest - row.previous, 0.000001) &&
                            approx(row.changePercent,
                                   row.previous == 0.0
                                       ? 0.0
                                       : (row.latest - row.previous) / row.previous * 100.0,
                                   0.0001);
        sparklinesPresent = sparklinesPresent && !row.sparkline.empty();

        PricePoint latest;
        check(market.latestPrice(row.symbol, latest) && approx(row.latest, latest.close),
              row.symbol + " row uses the latest market close");
    }
    check(symbolsMatch, "watchlist follows the required AAPL..JPM order");
    check(rowsHaveData, "every watchlist row has a real name and price");
    check(changesConsistent, "watchlist changes match latest minus previous close");
    check(sparklinesPresent, "every watchlist row has sparkline observations");

    // --- Index rows -------------------------------------------------------
    checkEqual(fresh.indexRows.size(), 3, "model includes the three indices");
    const std::string expectedIndices[3] = {"^IXIC", "^GSPC", "^DJI"};
    bool indicesMatch = true;
    for (std::size_t i = 0; i < fresh.indexRows.size(); ++i)
    {
        const ui::IndexRowModel& row = fresh.indexRows[i];
        PricePoint latest;
        indicesMatch = indicesMatch && row.symbol == expectedIndices[i] && row.latest > 0.0 &&
                       market.latestPrice(row.symbol, latest) && approx(row.latest, latest.close);
    }
    check(indicesMatch, "index rows use the real display-only index closes");

    // --- Main chart -------------------------------------------------------
    check(fresh.chart.available, "AAPL chart is available");
    check(fresh.chart.symbol == "AAPL", "chart keeps the selected symbol");
    check(fresh.chart.name == "Apple Inc.", "chart shows the company name");
    check(fresh.chart.sector == "Technology", "chart shows the sector");
    checkEqual(fresh.chart.points.size(), 90, "chart receives 90 sessions by default");
    check(!market.priceHistory("AAPL").empty() &&
              fresh.chart.latestDate == market.priceHistory("AAPL").back().date,
          "chart reports its latest date");
    check(approx(fresh.chart.latest, fresh.chart.points.back().close),
          "chart latest price comes from the series");
    check(approx(fresh.chart.change, fresh.chart.latest - fresh.chart.previous, 0.000001) &&
              approx(fresh.chart.changePercent,
                     (fresh.chart.latest - fresh.chart.previous) / fresh.chart.previous * 100.0,
                     0.0001),
          "chart movement matches the selected sessions");
    check(!fresh.chart.signal.explanation.empty(),
          "chart carries the decision-tree explanation");

    const ui::DashboardModel shorter = ui::buildDashboardModel(market, trading, "MSFT", 20);
    checkEqual(shorter.chart.points.size(), 20, "chart session count is configurable");
    check(shorter.chart.available && shorter.chart.symbol == "MSFT",
          "another watchlist symbol charts correctly");

    const ui::DashboardModel offList = ui::buildDashboardModel(market, trading, "JPM");
    check(offList.chart.available, "a stock outside the watchlist can be charted");
    check(offList.chart.name == "JPMorgan Chase & Co.", "off-list chart resolves the name");

    const ui::DashboardModel unknown = ui::buildDashboardModel(market, trading, "NOPE");
    check(!unknown.chart.available, "unknown symbols are reported as unavailable");
    check(unknown.chart.points.empty(), "unknown symbols never invent chart data");

    // --- Sector graph model ----------------------------------------------
    {
        const ui::SectorGraphModel& graph = fresh.sectorGraph;
        checkEqual(graph.nodes.size(), 28, "sector graph page lists all 28 tradable vertices");
        checkEqual(graph.vertexCount, 28, "sector graph vertex count matches MarketService");
        checkEqual(graph.edgeCount, 31, "sector graph answer uses the real 31 edges");
        checkEqual(graph.groups.size(), 10, "sector graph groups cover ten sectors");
        checkEqual(graph.listRows.size(), 28, "sector list has one row per tradable instrument");

        bool coordsInside = true;
        bool sectorsNamed = true;
        for (const ui::SectorNodeModel& node : graph.nodes)
        {
            coordsInside = coordsInside && node.x >= 0.0f && node.x <= 1.0f && node.y >= 0.0f &&
                           node.y <= 1.0f;
            sectorsNamed = sectorsNamed && !node.sector.empty() && !node.name.empty();
        }
        check(coordsInside, "sector graph nodes have normalized canvas coordinates");
        check(sectorsNamed, "every graph node carries a proper sector and company name");

        check(graph.selectedSymbol == "AAPL" && graph.selectedName == "Apple Inc." &&
                  graph.selectedSector == "Technology",
              "sector graph reports the selected instrument metadata");
        check(graph.selectedNeighbors.size() == 3, "AAPL has three same-sector neighbors");
        check(graph.traversalOrder.size() == 4 && graph.traversalOrder.front() == "AAPL",
              "neighbor traversal starts at the selected instrument");
        check(graph.highlighted.size() == 4, "active traversal highlights four nodes");

        const ui::SectorGraphModel bfs =
            ui::buildSectorGraphModel(market, "AAPL", ui::SectorTraversal::BreadthFirst);
        const ui::SectorGraphModel dfs =
            ui::buildSectorGraphModel(market, "JPM", ui::SectorTraversal::DepthFirst);
        const ui::SectorGraphModel singleton =
            ui::buildSectorGraphModel(market, "XOM", ui::SectorTraversal::BreadthFirst);
        check(bfs.traversalOrder == market.sectorBreadthFirst("AAPL") &&
                  bfs.traversalOrder.size() == 4,
              "BFS traversal copies MarketService::sectorBreadthFirst");
        check(dfs.traversalOrder == market.sectorDepthFirst("JPM") &&
                  dfs.traversalOrder.size() == 4 && dfs.selectedSector == "Financials",
              "DFS traversal copies MarketService::sectorDepthFirst for Financials");
        check(singleton.traversalOrder.size() == 1 && singleton.traversalOrder.front() == "XOM" &&
                  singleton.selectedNeighbors.empty(),
              "singleton Energy vertex traverses only itself");

        bool hasSectorRows = false;
        for (const ui::SectorListRowModel& row : graph.listRows)
        {
            hasSectorRows = hasSectorRows ||
                            (row.symbol == "JPM" && row.sector == "Financials" &&
                             row.name == "JPMorgan Chase & Co.") ||
                            (row.symbol == "GC=F" && row.sector == "Commodities");
        }
        check(hasSectorRows, "sector list rows carry real sector tags and company names");

        const ui::DashboardModel withBfs =
            ui::buildDashboardModel(market, trading, "JPM", 90, ui::SectorTraversal::BreadthFirst);
        check(withBfs.sectorGraph.traversal == ui::SectorTraversal::BreadthFirst &&
                  withBfs.sectorGraph.selectedSector == "Financials",
              "dashboard model builds the selected sector traversal mode");
    }

    // --- Signals board ----------------------------------------------------
    {
        const std::vector<ui::SignalRowModel>& rows = fresh.signalRows;
        checkEqual(rows.size(), 31, "signals board lists every instrument in the snapshot");
        check(fresh.buySignalCount + fresh.holdSignalCount + fresh.sellSignalCount == rows.size(),
              "signal outcome counts add up to the instrument count");

        const std::vector<ui::SignalRowModel> buys = ui::filterSignalRows(rows, ui::SignalFilter::Buy);
        const std::vector<ui::SignalRowModel> holds =
            ui::filterSignalRows(rows, ui::SignalFilter::Hold);
        const std::vector<ui::SignalRowModel> sells =
            ui::filterSignalRows(rows, ui::SignalFilter::Sell);
        const std::vector<ui::SignalRowModel> all = ui::filterSignalRows(rows, ui::SignalFilter::All);
        checkEqual(buys.size(), fresh.buySignalCount, "BUY filter count matches the model count");
        checkEqual(holds.size(), fresh.holdSignalCount, "HOLD filter count matches the model count");
        checkEqual(sells.size(), fresh.sellSignalCount, "SELL filter count matches the model count");
        checkEqual(all.size(), rows.size(), "ALL filter keeps every instrument");

        bool filtersCorrect = true;
        for (const ui::SignalRowModel& row : buys)
        {
            filtersCorrect = filtersCorrect && row.signal.type == SignalType::Buy;
        }
        for (const ui::SignalRowModel& row : holds)
        {
            filtersCorrect = filtersCorrect && row.signal.type == SignalType::Hold;
        }
        for (const ui::SignalRowModel& row : sells)
        {
            filtersCorrect = filtersCorrect && row.signal.type == SignalType::Sell;
        }
        check(filtersCorrect, "each outcome filter keeps only its own signal type");
        check(std::string(ui::signalFilterLabel(ui::SignalFilter::All)) == "ALL" &&
                  std::string(ui::signalFilterLabel(ui::SignalFilter::Buy)) == "BUY" &&
                  std::string(ui::signalFilterLabel(ui::SignalFilter::Hold)) == "HOLD" &&
                  std::string(ui::signalFilterLabel(ui::SignalFilter::Sell)) == "SELL",
              "signal filter tabs expose their labels");
        check(ui::signalFilterMatches(ui::SignalFilter::All, SignalType::Sell) &&
                  !ui::signalFilterMatches(ui::SignalFilter::Buy, SignalType::Hold),
              "signal filter matching treats ALL as a wildcard");

        bool rowsMatchMarket = true;
        bool pathsRecorded = true;
        bool groupOrdered = true;
        bool anyIndex = false;
        bool indexRowsDisplayOnly = true;
        bool hasGold = false;
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const ui::SignalRowModel& row = rows[i];
            Signal expected;
            PricePoint latest;
            const bool hasSignal = market.recommendation(row.symbol, expected);
            const bool hasLatest = market.latestPrice(row.symbol, latest);
            const Instrument* instrument = market.findInstrument(row.symbol);
            rowsMatchMarket =
                rowsMatchMarket && instrument != nullptr && hasSignal && hasLatest &&
                row.available && row.tradable == instrument->tradable &&
                row.signal.type == expected.type && approx(row.latest, latest.close) &&
                approx(row.signal.sma5, expected.sma5, 0.000001) &&
                approx(row.signal.sma20, expected.sma20, 0.000001) &&
                row.observations == instrument->history.size() &&
                !row.name.empty() && !row.sector.empty() &&
                row.signal.explanation == expected.explanation;

            const bool startsWithGuard =
                !row.signal.steps.empty() &&
                row.signal.steps.front().find(">= 20 -> tree runs") != std::string::npos;
            const bool endsWithLeaf =
                row.signal.steps.size() >= 3 &&
                row.signal.steps.back() ==
                    std::string("Leaf -> ") + toString(row.signal.type);
            pathsRecorded = pathsRecorded && startsWithGuard && endsWithLeaf;

            if (i > 0)
            {
                const int previousRank = static_cast<int>(rows[i - 1].signal.type == SignalType::Buy
                                                              ? 0
                                                              : rows[i - 1].signal.type ==
                                                                        SignalType::Hold
                                                                    ? 1
                                                                    : 2);
                const int currentRank = static_cast<int>(row.signal.type == SignalType::Buy
                                                             ? 0
                                                             : row.signal.type == SignalType::Hold
                                                                   ? 1
                                                                   : 2);
                groupOrdered = groupOrdered && previousRank <= currentRank;
                if (previousRank == currentRank)
                {
                    groupOrdered = groupOrdered && rows[i - 1].symbol < row.symbol;
                }
            }

            if (row.symbol == "GC=F")
            {
                hasGold = row.isCommodity && row.tradable && row.sector == "Commodities" &&
                          row.name == "Gold Futures";
            }
            if (row.isIndex)
            {
                anyIndex = true;
                indexRowsDisplayOnly = indexRowsDisplayOnly && !row.tradable;
            }
        }
        check(rowsMatchMarket,
              "every signal row copies the real decision-tree result, closes and metadata");
        check(pathsRecorded,
              "every signal row records a guard-to-leaf decision path ending in its outcome");
        check(groupOrdered, "signal rows are grouped BUY, HOLD, SELL and alphabetical inside");
        check(anyIndex && indexRowsDisplayOnly,
              "display-only indices are flagged non-tradable on the signal board");
        check(hasGold, "tradable commodities appear on the signal board with their sector");
        check(fresh.chart.signal.steps.size() >= 3 &&
                  fresh.chart.signal.steps.back() ==
                      std::string("Leaf -> ") + toString(fresh.chart.signal.type),
              "the selected chart signal keeps its guard-to-leaf steps");
    }

    // --- Account with a real holding -------------------------------------
    check(trading.buy("AAPL", 10), "dashboard test buys ten AAPL shares");
    const ui::DashboardModel held = ui::buildDashboardModel(market, trading, "AAPL");

    checkEqual(held.account.positionCount, 1, "one open position after the buy");
    checkEqual(held.account.tradeCount, 1, "one trade recorded after the buy");
    check(held.holdings.size() == 1 && held.holdings.front().symbol == "AAPL",
          "portfolio preview lists the AAPL holding");

    PricePoint latest;
    market.latestPrice("AAPL", latest);
    const auto trades = trading.getTradeHistory();
    const ui::HoldingRowModel& holding = held.holdings.front();
    check(holding.quantity == 10, "portfolio preview shows the share count");
    check(holding.sector == "Technology", "holding row carries its sector tag");
    check(approx(holding.latestPrice, latest.close), "holding is valued at the latest close");
    check(approx(holding.marketValue, 10.0 * latest.close, 0.01),
          "holding market value equals shares times price");
    check(approx(holding.averageCost, trades.back().price),
          "holding average cost equals the execution price");
    check(approx(held.account.cash, 100000.0 - trades.back().total, 0.001),
          "cash card reflects the executed trade total");
    check(approx(held.account.equity, held.account.cash + held.account.invested, 0.001),
          "equity card equals cash plus invested value");
    check(approx(held.account.totalPnL, held.account.realizedPnL + held.account.unrealizedPnL,
                 0.01),
          "total P/L card equals realized plus unrealized");
    check(approx(held.account.invested, 10.0 * latest.close, 0.01),
          "invested card matches the position market value");
    check(approx(held.holdings.front().unrealizedPnL,
                 (latest.close - trades.back().price) * 10.0, 0.01),
          "preview P/L uses the real market movement");
    check(approx(holding.costBasis, 10.0 * trades.back().price, 0.01),
          "holding row exposes the remaining cost basis");

    // --- Every instrument and the chronological trade log -----------------
    {
        checkEqual(fresh.allRows.size(), 31, "model lists every instrument for the Markets screen");
        bool hasIndices = false;
        bool hasTradable = false;
        bool hasCommodities = false;
        for (const ui::MarketRowModel& row : fresh.allRows)
        {
            hasIndices = hasIndices || row.isIndex;
            hasTradable = hasTradable || row.tradable;
            hasCommodities = hasCommodities || row.isCommodity;
        }
        check(hasIndices && hasTradable,
              "all-instrument list contains both tradable stocks and display-only indices");
        check(hasCommodities && fresh.stockCount + fresh.commodityCount + fresh.indexCount ==
                                    fresh.instrumentCount,
              "commodities are labelled and every instrument is counted once");

        const auto goldRow = std::find_if(
            fresh.allRows.begin(), fresh.allRows.end(),
            [](const ui::MarketRowModel& row) { return row.symbol == "GC=F"; });
        check(goldRow != fresh.allRows.end() && goldRow->isCommodity && goldRow->tradable &&
                  !goldRow->isIndex && goldRow->name == "Gold Futures" && goldRow->sector == "Commodities",
              "gold is a tradable commodity row, not an index or a stock");
        check(fresh.trades.empty(), "a fresh account has an empty trade log");

        check(trading.buy("MSFT", 5), "dashboard model test buys MSFT for the history log");
        check(trading.sell("AAPL", 4), "dashboard model test sells part of the AAPL position");

        const ui::DashboardModel finalModel = ui::buildDashboardModel(market, trading, "AAPL");
        const auto history = trading.getTradeHistory();
        checkEqual(finalModel.trades.size(), 3, "trade log includes every executed transaction");
        check(finalModel.account.tradeCount == finalModel.trades.size(),
              "account trade count matches the log");

        bool chronological = true;
        bool matchesHistory = true;
        for (std::size_t i = 0; i < finalModel.trades.size(); ++i)
        {
            const ui::TradeRowModel& row = finalModel.trades[i];
            chronological = chronological && row.id == static_cast<long long>(i + 1);
            if (i > 0)
            {
                chronological = chronological && finalModel.trades[i - 1].id < row.id;
            }
            matchesHistory = matchesHistory && row.symbol == history[i].symbol &&
                             row.side == history[i].side &&
                             row.quantity == history[i].quantity &&
                             approx(row.price, history[i].price) &&
                             approx(row.total, history[i].total);
        }
        check(chronological, "trade log keeps chronological, increasing ids");
        check(matchesHistory, "trade log copies the executed fills exactly");
        bool tradeSectorsPresent = !finalModel.trades.empty();
        for (const ui::TradeRowModel& row : finalModel.trades)
        {
            tradeSectorsPresent = tradeSectorsPresent && !row.sector.empty();
            if (row.symbol == "AAPL")
            {
                tradeSectorsPresent = tradeSectorsPresent && row.sector == "Technology";
            }
        }
        check(tradeSectorsPresent, "every trade row carries the instrument sector tag");
        check(finalModel.trades.front().side == TradeSide::Buy &&
                  finalModel.trades.back().side == TradeSide::Sell,
              "trade log preserves buy and sell sides");

        bool costBasisConsistent = true;
        for (const ui::HoldingRowModel& row : finalModel.holdings)
        {
            costBasisConsistent =
                costBasisConsistent && approx(row.costBasis, row.quantity * row.averageCost, 0.01);
        }
        check(costBasisConsistent, "every holding cost basis equals shares times average cost");
    }
}

} // namespace test
} // namespace marketlab

#include "ui/DashboardModel.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "domain/AccountState.hpp"
#include "domain/Instrument.hpp"
#include "services/MarketService.hpp"
#include "services/TradingService.hpp"
#include "structures/SectorGraph.hpp"
#include "structures/SignalDecisionTree.hpp"
#include "util/TextUtils.hpp"

namespace marketlab
{
namespace ui
{

namespace
{

double percentChange(double previous, double latest)
{
    if (std::fabs(previous) < 0.000000001)
    {
        return 0.0;
    }
    return (latest - previous) / previous * 100.0;
}

std::vector<double> closesOf(const std::vector<PricePoint>& points)
{
    std::vector<double> closes;
    closes.reserve(points.size());
    for (const PricePoint& point : points)
    {
        closes.push_back(point.close);
    }
    return closes;
}

MarketRowModel makeMarketRow(const MarketService& market, const Instrument& instrument)
{
    MarketRowModel row;
    row.symbol = instrument.symbol;
    row.name = instrument.name;
    row.sector = instrument.sector;
    row.tradable = instrument.tradable;
    row.isIndex = instrument.instrumentType == InstrumentType::Index;
    row.isCommodity = instrument.instrumentType == InstrumentType::Commodity;

    PricePoint latest;
    PricePoint previous;
    if (market.latestPrice(instrument.symbol, latest))
    {
        row.available = true;
        row.latest = latest.close;
        if (market.previousClose(instrument.symbol, previous))
        {
            row.previous = previous.close;
        }
        else
        {
            row.previous = latest.close;
        }
        row.change = row.latest - row.previous;
        row.changePercent = percentChange(row.previous, row.latest);
        row.sparkline = closesOf(market.recentCloses(instrument.symbol, 30));
    }
    return row;
}

/// Outcome order used by the Signals page: BUY first, then HOLD, then SELL.
int signalRank(SignalType type)
{
    switch (type)
    {
    case SignalType::Buy:
        return 0;
    case SignalType::Hold:
        return 1;
    case SignalType::Sell:
        return 2;
    }
    return 1;
}

SignalRowModel makeSignalRow(const MarketService& market, const Instrument& instrument)
{
    SignalRowModel row;
    row.symbol = instrument.symbol;
    row.name = instrument.name;
    row.sector = instrument.sector;
    row.tradable = instrument.tradable;
    row.isIndex = instrument.instrumentType == InstrumentType::Index;
    row.isCommodity = instrument.instrumentType == InstrumentType::Commodity;
    row.observations = instrument.history.size();
    row.trendLabel = "No data";

    PricePoint latest;
    PricePoint previous;
    if (market.latestPrice(instrument.symbol, latest))
    {
        row.available = true;
        row.latest = latest.close;
        if (market.previousClose(instrument.symbol, previous))
        {
            row.previous = previous.close;
        }
        else
        {
            row.previous = latest.close;
        }
        row.change = row.latest - row.previous;
        row.changePercent = percentChange(row.previous, row.latest);
    }

    if (market.recommendation(instrument.symbol, row.signal))
    {
        if (row.observations < SignalDecisionTree::minimumObservations)
        {
            row.trendLabel = "Insufficient history";
        }
        else
        {
            switch (row.signal.type)
            {
            case SignalType::Buy:
                row.trendLabel = "Upward trend";
                break;
            case SignalType::Sell:
                row.trendLabel = "Downward trend";
                break;
            case SignalType::Hold:
                row.trendLabel =
                    row.signal.sma5 == row.signal.sma20 ? "Flat trend" : "Mixed trend";
                break;
            }
        }
    }

    return row;
}

int nodeIndexFor(const std::vector<SectorNodeModel>& nodes, const std::string& symbol)
{
    const std::string key = toUpper(trim(symbol));
    for (std::size_t i = 0; i < nodes.size(); ++i)
    {
        if (nodes[i].symbol == key)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

} // namespace

SectorGraphModel buildSectorGraphModel(const MarketService& market,
                                       const std::string& selectedSymbol,
                                       SectorTraversal traversal)
{
    SectorGraphModel model;
    model.traversal = traversal;
    model.selectedSymbol = selectedSymbol;

    if (!market.isLoaded())
    {
        return model;
    }

    // --- Collect the graph's vertices (tradable instruments) --------------
    // The SectorGraph itself adds one vertex per tradable instrument in file
    // order; collect the same set and then sort groups alphabetically so the
    // circle clusters every sector clique together.
    std::vector<std::string> sectorNames;
    for (const Instrument& instrument : market.instruments())
    {
        if (!instrument.tradable)
        {
            continue;
        }
        bool known = false;
        for (const std::string& sector : sectorNames)
        {
            if (toUpper(sector) == toUpper(instrument.sector))
            {
                known = true;
                break;
            }
        }
        if (!known)
        {
            sectorNames.push_back(instrument.sector);
        }
    }
    std::sort(sectorNames.begin(), sectorNames.end());

    for (const std::string& sector : sectorNames)
    {
        SectorGroupModel group;
        group.sector = sector;
        for (const Instrument& instrument : market.instruments())
        {
            if (!instrument.tradable || toUpper(instrument.sector) != toUpper(sector))
            {
                continue;
            }

            SectorNodeModel node;
            node.symbol = toUpper(instrument.symbol);
            node.name = instrument.name;
            node.sector = sector;
            node.isCommodity = instrument.instrumentType == InstrumentType::Commodity;
            model.nodes.push_back(node);

            group.symbols.push_back(node.symbol);
            group.names.push_back(node.name);

            SectorListRowModel row;
            row.sector = sector;
            row.symbol = node.symbol;
            row.name = node.name;
            model.listRows.push_back(row);
        }
        if (!group.symbols.empty())
        {
            model.groups.push_back(group);
        }
    }

    const std::size_t nodeCount = model.nodes.size();
    model.vertexCount = market.sectorGraph().vertexCount();

    // --- Circle layout -----------------------------------------------------
    // Same-sector members are adjacent in the node list, so each clique sits in
    // one arc of the circle. The 0.42 radius leaves room for the node labels.
    constexpr float pi = 3.14159265358979323846f;
    for (std::size_t i = 0; i < nodeCount; ++i)
    {
        const float angle = -pi * 0.5f +
                            (2.0f * pi * static_cast<float>(i)) /
                                static_cast<float>(nodeCount == 0 ? 1 : nodeCount);
        model.nodes[i].x = 0.5f + 0.42f * std::cos(angle);
        model.nodes[i].y = 0.5f + 0.42f * std::sin(angle);
    }

    // --- Real adjacency and edges ------------------------------------------
    const SectorGraph& graph = market.sectorGraph();
    for (std::size_t i = 0; i < nodeCount; ++i)
    {
        const std::vector<std::string> peers = market.sectorPeers(model.nodes[i].symbol);
        for (const std::string& peer : peers)
        {
            const int neighbor = nodeIndexFor(model.nodes, peer);
            if (neighbor >= 0)
            {
                model.nodes[i].neighbors.push_back(neighbor);
            }
        }
    }
    for (std::size_t i = 0; i < nodeCount; ++i)
    {
        for (std::size_t j = i + 1; j < nodeCount; ++j)
        {
            if (graph.hasEdge(model.nodes[i].symbol, model.nodes[j].symbol))
            {
                SectorEdgeModel edge;
                edge.a = static_cast<int>(i);
                edge.b = static_cast<int>(j);
                model.edges.push_back(edge);
            }
        }
    }
    model.edgeCount = model.edges.size();

    // --- Selected instrument and its traversal -----------------------------
    const int selectedIndex = nodeIndexFor(model.nodes, selectedSymbol);
    if (selectedIndex < 0)
    {
        return model;
    }

    const SectorNodeModel& selected = model.nodes[static_cast<std::size_t>(selectedIndex)];
    model.selectedSymbol = selected.symbol;
    model.selectedName = selected.name;
    model.selectedSector = selected.sector;
    model.selectedNeighbors = selected.neighbors;

    switch (traversal)
    {
    case SectorTraversal::Neighbors:
        model.traversalOrder.push_back(selected.symbol);
        for (const int neighbor : selected.neighbors)
        {
            model.traversalOrder.push_back(model.nodes[static_cast<std::size_t>(neighbor)].symbol);
        }
        break;
    case SectorTraversal::BreadthFirst:
        model.traversalOrder = market.sectorBreadthFirst(selected.symbol);
        break;
    case SectorTraversal::DepthFirst:
        model.traversalOrder = market.sectorDepthFirst(selected.symbol);
        break;
    }

    for (const std::string& symbol : model.traversalOrder)
    {
        const int index = nodeIndexFor(model.nodes, symbol);
        if (index >= 0)
        {
            model.highlighted.push_back(index);
        }
    }

    return model;
}

const char* signalFilterLabel(SignalFilter filter)
{
    switch (filter)
    {
    case SignalFilter::All:
        return "ALL";
    case SignalFilter::Buy:
        return "BUY";
    case SignalFilter::Hold:
        return "HOLD";
    case SignalFilter::Sell:
        return "SELL";
    }
    return "ALL";
}

bool signalFilterMatches(SignalFilter filter, SignalType type)
{
    switch (filter)
    {
    case SignalFilter::All:
        return true;
    case SignalFilter::Buy:
        return type == SignalType::Buy;
    case SignalFilter::Hold:
        return type == SignalType::Hold;
    case SignalFilter::Sell:
        return type == SignalType::Sell;
    }
    return true;
}

std::vector<SignalRowModel> filterSignalRows(const std::vector<SignalRowModel>& rows,
                                             SignalFilter filter)
{
    std::vector<SignalRowModel> result;
    result.reserve(rows.size());
    for (const SignalRowModel& row : rows)
    {
        if (signalFilterMatches(filter, row.signal.type))
        {
            result.push_back(row);
        }
    }
    return result;
}

const std::vector<std::string>& dashboardWatchlist()
{
    static const std::vector<std::string> symbols = {"AAPL", "MSFT", "NVDA", "GOOGL",
                                                      "AMZN", "TSLA", "META", "JPM"};
    return symbols;
}

DashboardModel buildDashboardModel(const MarketService& market, const TradingService& trading,
                                   const std::string& selectedSymbol,
                                   std::size_t chartSessions,
                                   SectorTraversal sectorTraversal)
{
    DashboardModel model;
    model.marketLoaded = market.isLoaded();
    model.instrumentCount = market.instruments().size();
    model.priceRecordCount = market.priceRecordCount();

    // --- Account summary ---------------------------------------------------
    model.account.cash = trading.getCash();
    model.account.equity = trading.getEquity();
    model.account.invested = model.account.equity - model.account.cash;
    model.account.totalPnL = trading.getTotalPnL();
    model.account.realizedPnL = trading.getRealizedPnL();
    model.account.unrealizedPnL = trading.getUnrealizedPnL();
    model.account.positionCount = trading.holdings().size();
    model.account.tradeCount = trading.getTradeHistory().size();
    if (kStartingCash > 0.0)
    {
        model.account.returnPercent = model.account.totalPnL / kStartingCash * 100.0;
    }

    // --- Data as-of date ---------------------------------------------------
    for (const Instrument& instrument : market.instruments())
    {
        if (!instrument.history.empty() && instrument.history.back().date > model.asOfDate)
        {
            model.asOfDate = instrument.history.back().date;
        }
    }

    // --- Every instrument --------------------------------------------------
    for (const Instrument& instrument : market.instruments())
    {
        switch (instrument.instrumentType)
        {
        case InstrumentType::Stock:
            ++model.stockCount;
            break;
        case InstrumentType::Commodity:
            ++model.commodityCount;
            break;
        case InstrumentType::Index:
            ++model.indexCount;
            break;
        }
        model.allRows.push_back(makeMarketRow(market, instrument));

        SignalRowModel signalRow = makeSignalRow(market, instrument);
        switch (signalRow.signal.type)
        {
        case SignalType::Buy:
            ++model.buySignalCount;
            break;
        case SignalType::Hold:
            ++model.holdSignalCount;
            break;
        case SignalType::Sell:
            ++model.sellSignalCount;
            break;
        }
        model.signalRows.push_back(std::move(signalRow));
    }

    // Group by outcome (BUY, HOLD, SELL) and alphabetise inside each group so
    // the table order is stable across refreshes and snapshots.
    std::stable_sort(model.signalRows.begin(), model.signalRows.end(),
                     [](const SignalRowModel& left, const SignalRowModel& right) {
                         const int leftRank = signalRank(left.signal.type);
                         const int rightRank = signalRank(right.signal.type);
                         if (leftRank != rightRank)
                         {
                             return leftRank < rightRank;
                         }
                         return left.symbol < right.symbol;
                     });

    // --- Watchlist ---------------------------------------------------------
    for (const std::string& symbol : dashboardWatchlist())
    {
        bool found = false;
        for (const MarketRowModel& row : model.allRows)
        {
            if (row.symbol == symbol)
            {
                model.marketRows.push_back(row);
                found = true;
                break;
            }
        }
        if (!found)
        {
            MarketRowModel row;
            row.symbol = symbol;
            row.name = symbol;
            model.marketRows.push_back(std::move(row));
        }
    }

    // --- Indices -----------------------------------------------------------
    for (const MarketRowModel& row : model.allRows)
    {
        if (!row.isIndex)
        {
            continue;
        }

        IndexRowModel index;
        index.symbol = row.symbol;
        index.name = row.name;
        index.latest = row.latest;
        index.previous = row.previous;
        index.change = row.change;
        index.changePercent = row.changePercent;
        index.sparkline = row.sparkline;
        model.indexRows.push_back(std::move(index));
    }

    // --- Main chart --------------------------------------------------------
    model.chart.symbol = selectedSymbol;
    model.chart.name = selectedSymbol;

    if (const Instrument* instrument = market.findInstrument(selectedSymbol))
    {
        model.chart.name = instrument->name;
        model.chart.sector = instrument->sector;
    }

    model.chart.points = market.recentCloses(selectedSymbol, chartSessions);
    if (!model.chart.points.empty())
    {
        model.chart.available = true;
        model.chart.latest = model.chart.points.back().close;
        model.chart.latestDate = model.chart.points.back().date;
        model.chart.previous = model.chart.points.size() > 1
                                   ? model.chart.points[model.chart.points.size() - 2].close
                                   : model.chart.latest;
        model.chart.change = model.chart.latest - model.chart.previous;
        model.chart.changePercent = percentChange(model.chart.previous, model.chart.latest);

        Signal signal;
        if (market.recommendation(selectedSymbol, signal))
        {
            model.chart.signal = signal;
        }
    }

    // --- Portfolio preview -------------------------------------------------
    for (const auto& entry : trading.holdings())
    {
        const Holding& holding = entry.second;
        HoldingRowModel row;
        row.symbol = holding.symbol;
        row.name = holding.symbol;
        row.quantity = holding.quantity;
        row.averageCost = holding.avgCost;
        row.costBasis = holding.totalCost;

        if (const Instrument* instrument = market.findInstrument(holding.symbol))
        {
            row.name = instrument->name;
            row.sector = instrument->sector;
        }

        PricePoint latest;
        if (market.latestPrice(holding.symbol, latest))
        {
            row.latestPrice = latest.close;
        }
        else
        {
            // Holdings normally come from validated saved data, which requires a
            // tradable ticker. If the snapshot is missing, value the position at
            // cost so the preview shows no invented profit.
            row.latestPrice = holding.avgCost;
        }

        row.marketValue = static_cast<double>(holding.quantity) * row.latestPrice;
        row.unrealizedPnL = (row.latestPrice - row.averageCost) * holding.quantity;
        if (holding.avgCost > 0.0)
        {
            row.unrealizedPercent = (row.latestPrice - row.averageCost) / holding.avgCost * 100.0;
        }

        model.holdings.push_back(std::move(row));
    }

    // Largest positions first; ties keep the map's alphabetical order.
    std::stable_sort(model.holdings.begin(), model.holdings.end(),
                     [](const HoldingRowModel& left, const HoldingRowModel& right) {
                         return left.marketValue > right.marketValue;
                     });

    // --- Trade history -----------------------------------------------------
    for (const Trade& trade : trading.getTradeHistory())
    {
        TradeRowModel row;
        row.id = trade.id;
        row.dateTime = trade.dateTime;
        row.symbol = trade.symbol;
        if (const Instrument* instrument = market.findInstrument(trade.symbol))
        {
            row.sector = instrument->sector;
        }
        row.side = trade.side;
        row.quantity = trade.quantity;
        row.price = trade.price;
        row.total = trade.total;
        model.trades.push_back(std::move(row));
    }

    // --- Sector graph snapshot ---------------------------------------------
    model.sectorGraph = buildSectorGraphModel(market, selectedSymbol, sectorTraversal);

    return model;
}

} // namespace ui
} // namespace marketlab

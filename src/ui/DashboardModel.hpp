#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "domain/PricePoint.hpp"
#include "domain/Signal.hpp"
#include "domain/Trade.hpp"

namespace marketlab
{

class MarketService;
class TradingService;

namespace ui
{

/// Everything the dashboard draws, assembled once from the backend services.
///
/// This struct deliberately contains no SFML types, so the headless test
/// executable can verify that account metrics, market rows and chart series
/// are derived correctly from the real data.
struct AccountSummary
{
    double equity = 0.0;
    double cash = 0.0;
    double invested = 0.0;
    double totalPnL = 0.0;
    double realizedPnL = 0.0;
    double unrealizedPnL = 0.0;
    double returnPercent = 0.0;
    std::size_t positionCount = 0;
    std::size_t tradeCount = 0;
};

struct MarketRowModel
{
    std::string symbol;
    std::string name;
    std::string sector;
    bool available = false;
    bool tradable = false;
    bool isIndex = false;
    bool isCommodity = false;
    double latest = 0.0;
    double previous = 0.0;
    double change = 0.0;
    double changePercent = 0.0;
    std::vector<double> sparkline; ///< Recent closes, oldest first.
};

/// One executed transaction prepared for the history log.
struct TradeRowModel
{
    long long id = 0;
    std::string dateTime;
    std::string symbol;
    std::string sector;
    TradeSide side = TradeSide::Buy;
    int quantity = 0;
    double price = 0.0;
    double total = 0.0;
};

struct ChartModel
{
    std::string symbol;
    std::string name;
    std::string sector;
    std::string latestDate;
    bool available = false;
    double latest = 0.0;
    double previous = 0.0;
    double change = 0.0;
    double changePercent = 0.0;
    std::vector<PricePoint> points; ///< Selected sessions, oldest first.
    Signal signal;
};

struct HoldingRowModel
{
    std::string symbol;
    std::string name;
    std::string sector;
    int quantity = 0;
    double averageCost = 0.0;
    double costBasis = 0.0;
    double latestPrice = 0.0;
    double marketValue = 0.0;
    double unrealizedPnL = 0.0;
    double unrealizedPercent = 0.0;
};

struct IndexRowModel
{
    std::string symbol;
    std::string name;
    double latest = 0.0;
    double previous = 0.0;
    double change = 0.0;
    double changePercent = 0.0;
    std::vector<double> sparkline; ///< Recent closes, oldest first.
};

/// Filter applied to the Signals page table.
enum class SignalFilter
{
    All = 0,
    Buy = 1,
    Hold = 2,
    Sell = 3
};

/// Short button label for a Signals page filter ("ALL", "BUY", "HOLD", "SELL").
const char* signalFilterLabel(SignalFilter filter);

/// True when `type` should be shown under `filter`; All matches everything.
bool signalFilterMatches(SignalFilter filter, SignalType type);

/// One instrument on the Signals page: the decision-tree outcome plus the
/// indicators that produced it. Every field comes from the real snapshot.
struct SignalRowModel
{
    std::string symbol;
    std::string name;
    std::string sector;
    bool available = false;
    bool tradable = false;
    bool isIndex = false;
    bool isCommodity = false;
    double latest = 0.0;
    double previous = 0.0;
    double change = 0.0;
    double changePercent = 0.0;
    std::size_t observations = 0;
    Signal signal;
    std::string trendLabel; ///< Short readout derived from the signal type.
};

/// Return the rows that match `filter`, preserving the model's order.
std::vector<SignalRowModel> filterSignalRows(const std::vector<SignalRowModel>& rows,
                                             SignalFilter filter);

/// Traversal shown by the Sector Graph page. Neighbors is the default: the
/// selected instrument plus its direct same-sector peers.
enum class SectorTraversal
{
    Neighbors = 0,
    BreadthFirst = 1,
    DepthFirst = 2
};

/// One vertex of the sector graph, with a normalized canvas position so the
/// SFML-free tests can verify the layout math.
struct SectorNodeModel
{
    std::string symbol;
    std::string name;
    std::string sector;
    bool isCommodity = false;
    float x = 0.5f;
    float y = 0.5f;
    std::vector<int> neighbors; ///< Indices into SectorGraphModel::nodes.
};

struct SectorEdgeModel
{
    int a = 0;
    int b = 0;
};

/// One sector and the tradable instruments that belong to it.
struct SectorGroupModel
{
    std::string sector;
    std::vector<std::string> symbols;
    std::vector<std::string> names;
};

/// Flat row used by the Sector List tab table.
struct SectorListRowModel
{
    std::string sector;
    std::string symbol;
    std::string name;
};

struct SectorGraphModel
{
    std::vector<SectorNodeModel> nodes;
    std::vector<SectorEdgeModel> edges;
    std::vector<SectorGroupModel> groups;
    std::vector<SectorListRowModel> listRows;
    std::size_t vertexCount = 0;
    std::size_t edgeCount = 0;

    std::string selectedSymbol;
    std::string selectedName;
    std::string selectedSector;
    std::vector<int> selectedNeighbors; ///< Node indices, adjacency order.
    SectorTraversal traversal = SectorTraversal::Neighbors;
    std::vector<std::string> traversalOrder; ///< Real BFS/DFS/neighbor order.
    std::vector<int> highlighted;            ///< Node indices in the active order.
};

struct DashboardModel
{
    bool marketLoaded = false;
    std::string asOfDate;
    std::size_t instrumentCount = 0;
    std::size_t stockCount = 0;
    std::size_t commodityCount = 0;
    std::size_t indexCount = 0;
    std::size_t priceRecordCount = 0;

    AccountSummary account;
    std::vector<MarketRowModel> marketRows; ///< The dashboard watchlist stocks.
    std::vector<MarketRowModel> allRows;    ///< Every instrument, indices included.
    std::vector<IndexRowModel> indexRows;
    ChartModel chart;
    std::vector<HoldingRowModel> holdings;
    std::vector<TradeRowModel> trades; ///< Chronological order, oldest first.
    SectorGraphModel sectorGraph;      ///< Real SectorGraph snapshot for the UI.

    /// Signals page: every instrument grouped BUY, HOLD, SELL (alphabetical
    /// inside each group) plus the outcome counts for the filter tabs.
    std::vector<SignalRowModel> signalRows;
    std::size_t buySignalCount = 0;
    std::size_t holdSignalCount = 0;
    std::size_t sellSignalCount = 0;
};

/// The stocks shown in the dashboard watchlist.
const std::vector<std::string>& dashboardWatchlist();

/// Build the Sector Graph page model from the real `SectorGraph` index plus the
/// instrument metadata. Nodes are ordered by sector so same-sector cliques sit
/// together on the circle; positions are normalized to [0, 1].
SectorGraphModel buildSectorGraphModel(const MarketService& market,
                                       const std::string& selectedSymbol,
                                       SectorTraversal traversal = SectorTraversal::Neighbors);

/// Assemble the dashboard from the loaded market snapshot and the live account.
/// `selectedSymbol` chooses which instrument the main chart shows.
DashboardModel buildDashboardModel(const MarketService& market, const TradingService& trading,
                                   const std::string& selectedSymbol,
                                   std::size_t chartSessions = 90,
                                   SectorTraversal sectorTraversal = SectorTraversal::Neighbors);

} // namespace ui
} // namespace marketlab

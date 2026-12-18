#pragma once

#include <string>

#include "ui/DashboardModel.hpp"
#include "ui/MarketFilters.hpp"
#include "ui/TradeTicket.hpp"

namespace marketlab
{
namespace ui
{

/// The seven sidebar destinations, in display order.
enum class NavItem
{
    Dashboard = 0,
    Markets = 1,
    Signals = 2,
    Portfolio = 3,
    TradeHistory = 4,
    SectorGraph = 5,
    Settings = 6
};

constexpr int kNavigationItemCount = 7;

/// Convert an index from the sidebar loop into a destination. Out-of-range
/// values fall back to the dashboard so a hit test can never select garbage.
inline NavItem navItemAt(int index)
{
    return index >= 0 && index < kNavigationItemCount ? static_cast<NavItem>(index)
                                                      : NavItem::Dashboard;
}

inline const char* navItemTitle(NavItem item)
{
    switch (item)
    {
    case NavItem::Dashboard:
        return "Dashboard";
    case NavItem::Markets:
        return "Markets";
    case NavItem::Signals:
        return "Signals";
    case NavItem::Portfolio:
        return "Portfolio";
    case NavItem::TradeHistory:
        return "Trade History";
    case NavItem::SectorGraph:
        return "Sector Graph";
    case NavItem::Settings:
        return "Settings";
    }
    return "Dashboard";
}

inline const char* navItemSubtitle(NavItem item)
{
    switch (item)
    {
    case NavItem::Dashboard:
        return "Your paper trading overview";
    case NavItem::Markets:
        return "Search, sort and chart the historical snapshot";
    case NavItem::Signals:
        return "Decision-tree BUY, HOLD and SELL across every asset";
    case NavItem::Portfolio:
        return "Holdings, cost basis and profit or loss";
    case NavItem::TradeHistory:
        return "Every executed paper trade, oldest first";
    case NavItem::SectorGraph:
        return "Same-sector peers, BFS and DFS";
    case NavItem::Settings:
        return "Application, data and account information";
    }
    return "";
}

inline const char* navItemIconLabel(NavItem item)
{
    switch (item)
    {
    case NavItem::Dashboard:
        return "Overview";
    case NavItem::Markets:
        return "Market data";
    case NavItem::Signals:
        return "Signal board";
    case NavItem::Portfolio:
        return "Holdings";
    case NavItem::TradeHistory:
        return "Transactions";
    case NavItem::SectorGraph:
        return "Relationships";
    case NavItem::Settings:
        return "Preferences";
    }
    return "";
}

/// Which view the Sector Graph page shows: the drawn graph or the flat sector
/// list where every instrument carries its sector tag.
enum class SectorView
{
    Graph = 0,
    SectorList = 1
};

/// Tone of the inline ticket message. A cancellation is neither a success nor
/// an error, so it must not borrow the green or red colour.
enum class StatusTone
{
    Neutral,
    Success,
    Error
};

/// Lifecycle of the on-demand market data download shown on Settings.
enum class MarketUpdatePhase
{
    Idle = 0,
    Running = 1,
    Succeeded = 2,
    Failed = 3
};

/// Interactive control currently hovered on the markets screen or Settings.
enum class TicketControl
{
    None = -1,
    SearchClear = 0,
    QuantityMinus = 1,
    QuantityPlus = 2,
    Buy = 3,
    Sell = 4,
    Confirm = 5,
    Cancel = 6,
    BrowseMarkets = 7,
    UpdateMarketData = 8
};

/// Mutable interaction state owned by the application shell. It is SFML-free so
/// navigation, search and ticket state can be tested headlessly.
struct AppUiState
{
    NavItem selectedNav = NavItem::Dashboard;
    int hoveredNav = -1;        // index into the sidebar items, or -1
    int hoveredMarketRow = -1;  // dashboard watchlist row
    int hoveredInstrument = -1; // visible row of the filtered market list
    int hoveredSortButton = -1; // index into the sort control
    int hoveredPortfolioRow = -1;
    int hoveredHistoryRow = -1;
    int hoveredSectorTab = -1;
    int hoveredSectorNode = -1;
    int hoveredSectorButton = -1;
    int hoveredSectorListRow = -1;
    int hoveredSignalTab = -1;
    int hoveredSignalRow = -1;
    TicketControl hoveredControl = TicketControl::None;

    // Sector graph page
    SectorView sectorView = SectorView::Graph;
    SectorTraversal sectorTraversal = SectorTraversal::Neighbors;
    int sectorListScroll = 0;

    // Signals page
    SignalFilter signalFilter = SignalFilter::All;
    int signalScroll = 0;

    // On-demand market data download (Settings page)
    MarketUpdatePhase marketUpdatePhase = MarketUpdatePhase::Idle;
    std::string marketUpdateHeadline;
    std::string marketUpdateDetail;

    std::string selectedSymbol = "AAPL";

    // Market explorer
    std::string marketQuery;
    MarketSort marketSort = MarketSort::TickerAscending;
    int marketScroll = 0;
    bool searchFocused = false;

    // Trade ticket
    std::string quantityText = "1";
    bool quantityFocused = false;
    bool confirming = false;
    TradeAction pendingAction = TradeAction::Buy;
    int pendingQuantity = 0;
    std::string statusMessage;
    std::string statusDetail;
    StatusTone statusTone = StatusTone::Neutral;

    // Scrollable tables
    int historyScroll = 0;
    int portfolioScroll = 0;
};

} // namespace ui
} // namespace marketlab

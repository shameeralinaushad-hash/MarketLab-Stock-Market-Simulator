#include "ui/screens/DashboardScreen.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "ui/Draw.hpp"
#include "ui/MarketFilters.hpp"
#include "ui/SectorStyle.hpp"
#include "ui/Theme.hpp"
#include "ui/TradeTicket.hpp"
#include "ui/components/Sidebar.hpp"
#include "ui/components/TopBar.hpp"
#include "ui/screens/DashboardPage.hpp"
#include "ui/screens/HistoryPage.hpp"
#include "ui/screens/MarketsPage.hpp"
#include "ui/screens/PortfolioPage.hpp"
#include "ui/screens/SectorGraphPage.hpp"
#include "ui/screens/SettingsPage.hpp"
#include "ui/screens/SignalsPage.hpp"

namespace marketlab
{
namespace ui
{
namespace screens
{

namespace
{

/// Design-unit spacing to physical pixels for the current DPI density.
float P(float designUnits)
{
    return draw::pixel(designUnits);
}


constexpr std::size_t kMaxSearchLength = 32;
constexpr std::size_t kMaxQuantityDigits = 9;

/// Scale a colour's alpha by a 0..1 factor. Used by the fading toast.
sf::Color withAlpha(sf::Color color, float alpha)
{
    const float clamped = std::clamp(alpha, 0.0f, 1.0f);
    color.a = static_cast<std::uint8_t>(static_cast<float>(color.a) * clamped);
    return color;
}

} // namespace

DashboardScreen::DashboardScreen(const MarketService& market, TradingService& trading)
    : market_(market), trading_(trading)
{
    refresh();
}

bool DashboardScreen::loadAssets(std::string& errorMessage)
{
    return fonts_.load(errorMessage);
}

void DashboardScreen::refresh()
{
    // A refreshed snapshot normally keeps every ticker, but never leave the
    // selection pointing at a symbol the new snapshot does not contain.
    if (market_.isLoaded() && market_.findInstrument(state_.selectedSymbol) == nullptr)
    {
        const std::vector<Instrument>& instruments = market_.instruments();
        state_.selectedSymbol = instruments.empty() ? "AAPL" : instruments.front().symbol;
    }
    model_ = buildDashboardModel(market_, trading_, state_.selectedSymbol, 90,
                                 state_.sectorTraversal);
}

std::vector<MarketRowModel> DashboardScreen::filteredRows() const
{
    return filterAndSortMarketRows(model_.allRows, state_.marketQuery, state_.marketSort);
}

void DashboardScreen::updateLayout(float width, float height)
{
    const float scale = computeUiScale(displayDensity_, width, height);
    layout_ = computeAppLayout(width, height, scale);
}

void DashboardScreen::clampScrolls()
{
    state_.marketScroll = clampScrollOffset(state_.marketScroll, layout_.markets.visibleRows,
                                            static_cast<int>(filteredRows().size()));
    state_.portfolioScroll =
        clampScrollOffset(state_.portfolioScroll, layout_.portfolio.visibleRows,
                          static_cast<int>(model_.holdings.size()));
    state_.historyScroll = clampScrollOffset(state_.historyScroll, layout_.history.visibleRows,
                                             static_cast<int>(model_.trades.size()));
    state_.sectorListScroll =
        clampScrollOffset(state_.sectorListScroll, layout_.sectorGraph.listVisibleRows,
                          static_cast<int>(model_.sectorGraph.listRows.size()));
    state_.signalScroll = clampScrollOffset(
        state_.signalScroll, layout_.signals.visibleRows,
        static_cast<int>(filterSignalRows(model_.signalRows, state_.signalFilter).size()));
}

void DashboardScreen::clearFeedback()
{
    state_.statusMessage.clear();
    state_.statusDetail.clear();
    state_.statusTone = StatusTone::Neutral;
    state_.confirming = false;
}

void DashboardScreen::notify(const std::string& message, const std::string& detail, bool error)
{
    state_.statusMessage = message;
    state_.statusDetail = detail;
    state_.statusTone = error ? StatusTone::Error : StatusTone::Success;
    toast_ = showToast(message, detail, error);
}

void DashboardScreen::notifyRejected(const std::string& reason)
{
    state_.statusMessage = reason;
    state_.statusDetail = "Nothing was recorded.";
    state_.statusTone = StatusTone::Error;
    toast_ = showToast("Order rejected", reason, true);
}

void DashboardScreen::selectPage(NavItem page)
{
    if (state_.selectedNav == page)
    {
        return;
    }

    state_.selectedNav = page;
    state_.hoveredNav = -1;
    state_.hoveredMarketRow = -1;
    state_.hoveredInstrument = -1;
    state_.hoveredSortButton = -1;
    state_.hoveredPortfolioRow = -1;
    state_.hoveredHistoryRow = -1;
    state_.hoveredSectorTab = -1;
    state_.hoveredSectorNode = -1;
    state_.hoveredSectorButton = -1;
    state_.hoveredSectorListRow = -1;
    state_.hoveredSignalTab = -1;
    state_.hoveredSignalRow = -1;
    state_.hoveredControl = TicketControl::None;
    state_.searchFocused = false;
    state_.quantityFocused = false;
    clearFeedback();
    refresh();
    clampScrolls();
}

void DashboardScreen::selectSymbol(const std::string& symbol)
{
    state_.selectedSymbol = symbol;
    state_.searchFocused = false;
    clearFeedback();
    refresh();
}

void DashboardScreen::updateHover(float x, float y)
{
    state_.hoveredNav = -1;
    state_.hoveredMarketRow = -1;
    state_.hoveredInstrument = -1;
    state_.hoveredSortButton = -1;
    state_.hoveredPortfolioRow = -1;
    state_.hoveredHistoryRow = -1;
    state_.hoveredSectorTab = -1;
    state_.hoveredSectorNode = -1;
    state_.hoveredSectorButton = -1;
    state_.hoveredSectorListRow = -1;
    state_.hoveredSignalTab = -1;
    state_.hoveredSignalRow = -1;
    state_.hoveredControl = TicketControl::None;

    for (int i = 0; i < kNavItemCount; ++i)
    {
        if (layout_.nav.navItems[i].contains(x, y))
        {
            state_.hoveredNav = i;
        }
    }

    if (state_.selectedNav != NavItem::Markets && !state_.marketQuery.empty() &&
        topSearchClearRect(layout_.top.search).contains(x, y))
    {
        state_.hoveredControl = TicketControl::SearchClear;
    }

    switch (state_.selectedNav)
    {
    case NavItem::Dashboard:
    {
        const int rowCount = static_cast<int>(model_.marketRows.size());
        for (int i = 0; i < layout_.dashboard.marketRowCount && i < rowCount; ++i)
        {
            if (layout_.dashboard.marketRows[i].contains(x, y))
            {
                state_.hoveredMarketRow = i;
                break;
            }
        }
        break;
    }
    case NavItem::Markets:
    {
        if (!state_.marketQuery.empty() && layout_.markets.searchClear.contains(x, y))
        {
            state_.hoveredControl = TicketControl::SearchClear;
        }

        for (int i = 0; i < kSortButtonCount; ++i)
        {
            if (layout_.markets.sortButtons[i].contains(x, y))
            {
                state_.hoveredSortButton = i;
            }
        }

        const int row = rowIndexAt(layout_.markets.listArea, layout_.markets.rowHeight,
                                   state_.marketScroll, x, y);
        if (row >= state_.marketScroll &&
            row < static_cast<int>(filteredRows().size()))
        {
            state_.hoveredInstrument = row - state_.marketScroll;
        }

        if (layout_.markets.quantityMinus.contains(x, y))
        {
            state_.hoveredControl = TicketControl::QuantityMinus;
        }
        else if (layout_.markets.quantityPlus.contains(x, y))
        {
            state_.hoveredControl = TicketControl::QuantityPlus;
        }
        else if (state_.confirming)
        {
            if (layout_.markets.confirmButton.contains(x, y))
            {
                state_.hoveredControl = TicketControl::Confirm;
            }
            else if (layout_.markets.cancelButton.contains(x, y))
            {
                state_.hoveredControl = TicketControl::Cancel;
            }
        }
        else if (layout_.markets.buyButton.contains(x, y))
        {
            state_.hoveredControl = TicketControl::Buy;
        }
        else if (layout_.markets.sellButton.contains(x, y))
        {
            state_.hoveredControl = TicketControl::Sell;
        }
        break;
    }
    case NavItem::Signals:
    {
        for (int i = 0; i < kSignalFilterCount; ++i)
        {
            if (layout_.signals.tabs[i].contains(x, y))
            {
                state_.hoveredSignalTab = i;
            }
        }
        if (layout_.signals.openButton.contains(x, y))
        {
            state_.hoveredControl = TicketControl::BrowseMarkets;
        }
        const int row = rowIndexAt(layout_.signals.listArea, layout_.signals.rowHeight,
                                   state_.signalScroll, x, y);
        if (row >= state_.signalScroll &&
            row < static_cast<int>(
                      filterSignalRows(model_.signalRows, state_.signalFilter).size()))
        {
            state_.hoveredSignalRow = row - state_.signalScroll;
        }
        break;
    }
    case NavItem::Portfolio:
    {
        if (layout_.portfolio.browseButton.contains(x, y))
        {
            state_.hoveredControl = TicketControl::BrowseMarkets;
        }
        const int row = rowIndexAt(layout_.portfolio.holdingsArea, layout_.portfolio.rowHeight,
                                   state_.portfolioScroll, x, y);
        if (row >= state_.portfolioScroll &&
            row < static_cast<int>(model_.holdings.size()))
        {
            state_.hoveredPortfolioRow = row - state_.portfolioScroll;
        }
        break;
    }
    case NavItem::TradeHistory:
    {
        if (layout_.history.browseButton.contains(x, y))
        {
            state_.hoveredControl = TicketControl::BrowseMarkets;
        }
        const int row = rowIndexAt(layout_.history.rowsArea, layout_.history.rowHeight,
                                   state_.historyScroll, x, y);
        if (row >= state_.historyScroll && row < static_cast<int>(model_.trades.size()))
        {
            state_.hoveredHistoryRow = row - state_.historyScroll;
        }
        break;
    }
    case NavItem::SectorGraph:
    {
        for (int i = 0; i < kSectorTabCount; ++i)
        {
            if (layout_.sectorGraph.tabs[i].contains(x, y))
            {
                state_.hoveredSectorTab = i;
            }
        }

        if (state_.sectorView == SectorView::Graph)
        {
            const int node = sectorNodeIndexAt(layout_.sectorGraph.graphCanvas,
                                               model_.sectorGraph.nodes, x, y);
            if (node >= 0)
            {
                state_.hoveredSectorNode = node;
            }
            for (int i = 0; i < kSectorActionButtonCount; ++i)
            {
                if (layout_.sectorGraph.actionButtons[i].contains(x, y))
                {
                    state_.hoveredSectorButton = i;
                }
            }
        }
        else
        {
            const int row = rowIndexAt(layout_.sectorGraph.listArea,
                                       layout_.sectorGraph.listRowHeight,
                                       state_.sectorListScroll, x, y);
            if (row >= state_.sectorListScroll &&
                row < static_cast<int>(model_.sectorGraph.listRows.size()))
            {
                state_.hoveredSectorListRow = row - state_.sectorListScroll;
            }
            for (int i = 0; i < kSectorActionButtonCount; ++i)
            {
                if (layout_.sectorGraph.actionButtons[i].contains(x, y))
                {
                    state_.hoveredSectorButton = i;
                }
            }
        }
        break;
    }
    case NavItem::Settings:
        if (state_.marketUpdatePhase != MarketUpdatePhase::Running &&
            layout_.settings.updateButton.contains(x, y))
        {
            state_.hoveredControl = TicketControl::UpdateMarketData;
        }
        break;
    }
}

void DashboardScreen::handleEvent(const sf::Event& event, const sf::Vector2u& windowSize)
{
    updateLayout(static_cast<float>(windowSize.x), static_cast<float>(windowSize.y));
    clampScrolls();

    if (const auto* moved = event.getIf<sf::Event::MouseMoved>())
    {
        updateHover(static_cast<float>(moved->position.x), static_cast<float>(moved->position.y));
        return;
    }

    if (const auto* scrolled = event.getIf<sf::Event::MouseWheelScrolled>())
    {
        handleWheel(scrolled->delta, static_cast<float>(scrolled->position.x),
                    static_cast<float>(scrolled->position.y));
        return;
    }

    if (const auto* text = event.getIf<sf::Event::TextEntered>())
    {
        handleTextEntered(text->unicode);
        return;
    }

    if (const auto* key = event.getIf<sf::Event::KeyPressed>())
    {
        handleKeyPressed(*key);
        return;
    }

    if (const auto* pressed = event.getIf<sf::Event::MouseButtonPressed>())
    {
        if (pressed->button == sf::Mouse::Button::Left)
        {
            handleClick(static_cast<float>(pressed->position.x),
                        static_cast<float>(pressed->position.y));
        }
    }
}

void DashboardScreen::handleClick(float x, float y)
{
    for (int i = 0; i < kNavItemCount; ++i)
    {
        if (layout_.nav.navItems[i].contains(x, y))
        {
            selectPage(navItemAt(i));
            return;
        }
    }

    // The top-bar search is a shortcut into the market explorer; typing then
    // filters the shared market query. On the explorer itself the page owns the
    // search field, so the header one is hidden to avoid two focused inputs.
    if (state_.selectedNav != NavItem::Markets && layout_.top.search.contains(x, y))
    {
        if (!state_.marketQuery.empty() && topSearchClearRect(layout_.top.search).contains(x, y))
        {
            state_.marketQuery.clear();
            state_.marketScroll = 0;
        }
        else
        {
            selectPage(NavItem::Markets);
        }
        clearFeedback();
        state_.searchFocused = true;
        state_.quantityFocused = false;
        return;
    }

    switch (state_.selectedNav)
    {
    case NavItem::Dashboard:
    {
        const int rowCount = static_cast<int>(model_.marketRows.size());
        for (int i = 0; i < layout_.dashboard.marketRowCount && i < rowCount; ++i)
        {
            if (layout_.dashboard.marketRows[i].contains(x, y) &&
                model_.marketRows[static_cast<std::size_t>(i)].available)
            {
                selectSymbol(model_.marketRows[static_cast<std::size_t>(i)].symbol);
                return;
            }
        }
        break;
    }
    case NavItem::Markets:
        handleMarketsClick(x, y);
        break;
    case NavItem::Signals:
    {
        for (int i = 0; i < kSignalFilterCount; ++i)
        {
            if (layout_.signals.tabs[i].contains(x, y))
            {
                const SignalFilter filter = static_cast<SignalFilter>(i);
                if (state_.signalFilter != filter)
                {
                    state_.signalFilter = filter;
                    state_.signalScroll = 0;
                    state_.hoveredSignalRow = -1;
                    clearFeedback();
                    const std::vector<SignalRowModel> visible =
                        filterSignalRows(model_.signalRows, filter);
                    const bool selectionVisible =
                        std::any_of(visible.begin(), visible.end(),
                                    [&](const SignalRowModel& row) {
                                        return row.symbol == state_.selectedSymbol;
                                    });
                    if (!selectionVisible && !visible.empty())
                    {
                        selectSymbol(visible.front().symbol);
                    }
                    clampScrolls();
                }
                return;
            }
        }
        if (layout_.signals.openButton.contains(x, y))
        {
            selectPage(NavItem::Markets);
            return;
        }
        const std::vector<SignalRowModel> visible =
            filterSignalRows(model_.signalRows, state_.signalFilter);
        const int row = rowIndexAt(layout_.signals.listArea, layout_.signals.rowHeight,
                                   state_.signalScroll, x, y);
        if (row >= 0 && row < static_cast<int>(visible.size()))
        {
            selectSymbol(visible[static_cast<std::size_t>(row)].symbol);
        }
        break;
    }
    case NavItem::Portfolio:
    {
        if (layout_.portfolio.browseButton.contains(x, y))
        {
            selectPage(NavItem::Markets);
            return;
        }
        const int row = rowIndexAt(layout_.portfolio.holdingsArea, layout_.portfolio.rowHeight,
                                   state_.portfolioScroll, x, y);
        if (row >= 0 && row < static_cast<int>(model_.holdings.size()))
        {
            selectSymbol(model_.holdings[static_cast<std::size_t>(row)].symbol);
            selectPage(NavItem::Markets);
        }
        break;
    }
    case NavItem::TradeHistory:
    {
        if (layout_.history.browseButton.contains(x, y))
        {
            selectPage(NavItem::Markets);
        }
        break;
    }
    case NavItem::SectorGraph:
        handleSectorGraphClick(x, y);
        break;
    case NavItem::Settings:
        if (layout_.settings.updateButton.contains(x, y))
        {
            requestMarketUpdate();
        }
        break;
    }
}

void DashboardScreen::requestMarketUpdate()
{
    if (state_.marketUpdatePhase == MarketUpdatePhase::Running)
    {
        return;
    }

    if (!marketUpdateHandler_)
    {
        state_.marketUpdatePhase = MarketUpdatePhase::Failed;
        state_.marketUpdateHeadline = "Update unavailable";
        state_.marketUpdateDetail = "No market data update handler is installed.";
        toast_ = showToast(state_.marketUpdateHeadline, state_.marketUpdateDetail, true, 6.0f);
        return;
    }

    std::string error;
    if (!marketUpdateHandler_(error))
    {
        state_.marketUpdatePhase = MarketUpdatePhase::Failed;
        state_.marketUpdateHeadline = "Update could not start";
        state_.marketUpdateDetail =
            error.empty() ? "See the console output for details." : error;
        toast_ = showToast(state_.marketUpdateHeadline, state_.marketUpdateDetail, true, 6.0f);
        return;
    }

    state_.marketUpdatePhase = MarketUpdatePhase::Running;
    state_.marketUpdateHeadline = "Updating market data";
    state_.marketUpdateDetail = "Running scripts/download_market_data.py...";
    state_.hoveredControl = TicketControl::None;
}

void DashboardScreen::notifyMarketUpdateFinished(bool success, const std::string& headline,
                                                 const std::string& detail)
{
    state_.marketUpdatePhase = success ? MarketUpdatePhase::Succeeded : MarketUpdatePhase::Failed;
    state_.marketUpdateHeadline = headline;
    state_.marketUpdateDetail = detail;
    state_.hoveredControl = TicketControl::None;
    refresh();
    clampScrolls();
    toast_ = showToast(headline, detail, !success, success ? 5.0f : 6.0f);
}

void DashboardScreen::handleSectorGraphClick(float x, float y)
{
    for (int i = 0; i < kSectorTabCount; ++i)
    {
        if (layout_.sectorGraph.tabs[i].contains(x, y))
        {
            state_.sectorView = static_cast<SectorView>(i);
            state_.hoveredSectorTab = -1;
            state_.hoveredSectorNode = -1;
            state_.hoveredSectorListRow = -1;
            clampScrolls();
            return;
        }
    }

    for (int i = 0; i < kSectorActionButtonCount; ++i)
    {
        if (layout_.sectorGraph.actionButtons[i].contains(x, y))
        {
            state_.sectorTraversal = static_cast<SectorTraversal>(i);
            clearFeedback();
            refresh();
            clampScrolls();
            return;
        }
    }

    if (state_.sectorView == SectorView::Graph)
    {
        const int node = sectorNodeIndexAt(layout_.sectorGraph.graphCanvas,
                                           model_.sectorGraph.nodes, x, y);
        if (node >= 0 && node < static_cast<int>(model_.sectorGraph.nodes.size()))
        {
            selectSymbol(model_.sectorGraph.nodes[static_cast<std::size_t>(node)].symbol);
        }
    }
    else
    {
        const int row = rowIndexAt(layout_.sectorGraph.listArea,
                                   layout_.sectorGraph.listRowHeight,
                                   state_.sectorListScroll, x, y);
        if (row >= 0 && row < static_cast<int>(model_.sectorGraph.listRows.size()))
        {
            selectSymbol(model_.sectorGraph.listRows[static_cast<std::size_t>(row)].symbol);
        }
    }
}

void DashboardScreen::handleMarketsClick(float x, float y)
{
    // The clear cross sits inside the search field, so it must be tested first.
    if (!state_.marketQuery.empty() && layout_.markets.searchClear.contains(x, y))
    {
        state_.marketQuery.clear();
        state_.marketScroll = 0;
        state_.searchFocused = true;
        clearFeedback();
        return;
    }

    if (layout_.markets.search.contains(x, y))
    {
        state_.searchFocused = true;
        state_.quantityFocused = false;
        return;
    }

    for (int i = 0; i < kSortButtonCount; ++i)
    {
        if (layout_.markets.sortButtons[i].contains(x, y))
        {
            state_.marketSort = static_cast<MarketSort>(i);
            state_.marketScroll = 0;
            clearFeedback();
            return;
        }
    }

    const std::vector<MarketRowModel> rows = filteredRows();
    const int row = rowIndexAt(layout_.markets.listArea, layout_.markets.rowHeight,
                               state_.marketScroll, x, y);
    if (row >= 0 && row < static_cast<int>(rows.size()))
    {
        selectSymbol(rows[static_cast<std::size_t>(row)].symbol);
        return;
    }

    if (layout_.markets.quantityBox.contains(x, y))
    {
        state_.quantityFocused = true;
        state_.searchFocused = false;
        return;
    }

    if (layout_.markets.quantityMinus.contains(x, y))
    {
        changeQuantity(-1);
        return;
    }

    if (layout_.markets.quantityPlus.contains(x, y))
    {
        changeQuantity(1);
        return;
    }

    if (state_.confirming)
    {
        if (layout_.markets.confirmButton.contains(x, y))
        {
            confirmPendingTrade();
        }
        else if (layout_.markets.cancelButton.contains(x, y))
        {
            cancelPendingTrade();
        }
        return;
    }

    if (layout_.markets.buyButton.contains(x, y))
    {
        requestTrade(TradeAction::Buy);
    }
    else if (layout_.markets.sellButton.contains(x, y))
    {
        requestTrade(TradeAction::Sell);
    }
}

void DashboardScreen::handleWheel(float delta, float x, float y)
{
    if (delta == 0.0f)
    {
        return;
    }
    const int step = delta > 0.0f ? -1 : 1;

    if (state_.selectedNav == NavItem::Markets && layout_.markets.listArea.contains(x, y))
    {
        state_.marketScroll += step;
        clampScrolls();
    }
    else if (state_.selectedNav == NavItem::Signals &&
             layout_.signals.listArea.contains(x, y))
    {
        state_.signalScroll += step;
        clampScrolls();
    }
    else if (state_.selectedNav == NavItem::Portfolio &&
             layout_.portfolio.holdingsArea.contains(x, y))
    {
        state_.portfolioScroll += step;
        clampScrolls();
    }
    else if (state_.selectedNav == NavItem::TradeHistory &&
             layout_.history.rowsArea.contains(x, y))
    {
        state_.historyScroll += step;
        clampScrolls();
    }
    else if (state_.selectedNav == NavItem::SectorGraph &&
             state_.sectorView == SectorView::SectorList &&
             layout_.sectorGraph.listArea.contains(x, y))
    {
        state_.sectorListScroll += step;
        clampScrolls();
    }
}

void DashboardScreen::handleTextEntered(char32_t character)
{
    if (state_.searchFocused)
    {
        if (character >= 32 && character < 127 &&
            state_.marketQuery.size() < kMaxSearchLength)
        {
            state_.marketQuery.push_back(static_cast<char>(character));
            state_.marketScroll = 0;
            clearFeedback();
        }
        return;
    }

    if (state_.quantityFocused)
    {
        if (character >= U'0' && character <= U'9' &&
            state_.quantityText.size() < kMaxQuantityDigits)
        {
            state_.quantityText.push_back(static_cast<char>(character));
            clearFeedback();
        }
    }
}

void DashboardScreen::handleKeyPressed(const sf::Event::KeyPressed& key)
{
    // Ctrl+K is the conventional "jump to search" shortcut and lands on the
    // market explorer whatever page is open.
    if (key.control && key.code == sf::Keyboard::Key::K)
    {
        if (state_.selectedNav != NavItem::Markets)
        {
            selectPage(NavItem::Markets);
        }
        state_.searchFocused = true;
        state_.quantityFocused = false;
        return;
    }

    switch (key.code)
    {
    case sf::Keyboard::Key::Backspace:
        if (state_.searchFocused && !state_.marketQuery.empty())
        {
            state_.marketQuery.pop_back();
            state_.marketScroll = 0;
            clearFeedback();
        }
        else if (state_.quantityFocused && !state_.quantityText.empty())
        {
            state_.quantityText.pop_back();
            clearFeedback();
        }
        break;
    case sf::Keyboard::Key::Enter:
        if (state_.confirming)
        {
            confirmPendingTrade();
        }
        else if (state_.quantityFocused)
        {
            state_.quantityFocused = false;
            requestTrade(TradeAction::Buy);
        }
        else if (state_.searchFocused)
        {
            state_.searchFocused = false;
        }
        break;
    case sf::Keyboard::Key::Escape:
        if (state_.confirming)
        {
            cancelPendingTrade();
        }
        else
        {
            state_.searchFocused = false;
            state_.quantityFocused = false;
        }
        break;
    case sf::Keyboard::Key::Tab:
        if (state_.selectedNav != NavItem::Markets)
        {
            selectPage(NavItem::Markets);
            state_.searchFocused = true;
            state_.quantityFocused = false;
        }
        else if (state_.searchFocused)
        {
            state_.searchFocused = false;
            state_.quantityFocused = true;
        }
        else
        {
            state_.quantityFocused = false;
            state_.searchFocused = true;
        }
        break;
    default:
        break;
    }
}

void DashboardScreen::changeQuantity(int delta)
{
    int quantity = 0;
    if (!parseQuantity(state_.quantityText, quantity))
    {
        quantity = 0;
    }
    quantity = std::max(1, quantity + delta);
    state_.quantityText = std::to_string(quantity);
    state_.quantityFocused = true;
    state_.searchFocused = false;
    clearFeedback();
}

void DashboardScreen::requestTrade(TradeAction action)
{
    int quantity = 0;
    if (!parseQuantity(state_.quantityText, quantity))
    {
        notify("Enter a whole number of units.", "Fractions and letters are not accepted.", true);
        return;
    }

    const TradePreview preview = previewTrade(market_, trading_, state_.selectedSymbol, action,
                                               quantity);
    if (!preview.valid)
    {
        notifyRejected(preview.problem);
        return;
    }

    state_.confirming = true;
    state_.pendingAction = action;
    state_.pendingQuantity = quantity;
    state_.searchFocused = false;
    state_.quantityFocused = false;
    state_.statusMessage.clear();
    state_.statusDetail.clear();
    state_.statusTone = StatusTone::Neutral;
}

void DashboardScreen::confirmPendingTrade()
{
    if (!state_.confirming)
    {
        return;
    }

    const TradeExecution result = executeTrade(trading_, market_, state_.selectedSymbol,
                                               state_.pendingAction, state_.pendingQuantity);
    state_.confirming = false;

    if (!result.success)
    {
        notify(result.message, "Nothing was recorded; adjust the order and try again.", true);
        return;
    }

    refresh();
    clampScrolls();

    std::string saveError;
    const bool saved = saveHandler_ ? saveHandler_(saveError) : false;
    if (saved)
    {
        notify(result.message, "Paper account saved to data/user.", false);
    }
    else
    {
        notify(result.message,
               saveError.empty() ? "The account could not be saved." : saveError, true);
    }
}

void DashboardScreen::cancelPendingTrade()
{
    state_.confirming = false;
    // The inline ticket status reports the cancellation; a green success toast
    // would misrepresent it, so no notification is raised here.
    state_.statusMessage = "Order cancelled - nothing was traded.";
    state_.statusDetail.clear();
    state_.statusTone = StatusTone::Neutral;
    state_.quantityFocused = true;
}

void DashboardScreen::drawPage(sf::RenderTarget& target)
{
    switch (state_.selectedNav)
    {
    case NavItem::Dashboard:
        drawDashboardPage(target, layout_.dashboard, fonts_, model_, state_.hoveredMarketRow);
        break;
    case NavItem::Markets:
    {
        int quantity = 0;
        if (!parseQuantity(state_.quantityText, quantity))
        {
            quantity = 0;
        }
        const int previewQuantity = state_.confirming ? state_.pendingQuantity : quantity;
        const TradeAction action =
            state_.confirming ? state_.pendingAction : TradeAction::Buy;
        const TradePreview preview = previewTrade(market_, trading_, state_.selectedSymbol, action,
                                                  previewQuantity);
        drawMarketsPage(target, layout_.markets, fonts_, model_, state_, filteredRows(), preview);
        break;
    }
    case NavItem::Signals:
        drawSignalsPage(target, layout_.signals, fonts_, model_, state_,
                        filterSignalRows(model_.signalRows, state_.signalFilter));
        break;
    case NavItem::Portfolio:
        drawPortfolioPage(target, layout_.portfolio, fonts_, model_, state_);
        break;
    case NavItem::TradeHistory:
        drawHistoryPage(target, layout_.history, fonts_, model_, state_);
        break;
    case NavItem::SectorGraph:
        drawSectorGraphPage(target, layout_.sectorGraph, fonts_, model_, state_);
        break;
    case NavItem::Settings:
        drawSettingsPage(target, layout_.settings, fonts_, model_, state_);
        break;
    }
}

void DashboardScreen::drawToast(sf::RenderTarget& target, const sf::Vector2u& windowSize)
{
    if (!toast_.visible())
    {
        return;
    }

    const float alpha = toastAlpha(toast_);
    if (alpha <= 0.0f)
    {
        return;
    }

    const bool hasDetail = !toast_.detail.empty();
    const float pad = layout_.px(kPagePadding);
    const float width = std::min(layout_.px(380.0f), static_cast<float>(windowSize.x) - 2.0f * pad);
    const float height = hasDetail ? layout_.px(60.0f) : layout_.px(44.0f);
    const Rect rect{static_cast<float>(windowSize.x) - pad - width,
                    layout_.px(kTopBarHeight) + pad, width, height};

    const sf::Color tone = toast_.error ? theme::negative : theme::positive;
    const float borderWidth = draw::pixel(1.0f);
    const float radius = layout_.px(12.0f);

    draw::roundedRect(target, {rect.x, rect.y + layout_.px(3.0f), rect.width, rect.height}, radius,
                      withAlpha(theme::shadow, alpha));
    draw::roundedRect(target,
                      {rect.x - borderWidth, rect.y - borderWidth, rect.width + 2.0f * borderWidth,
                       rect.height + 2.0f * borderWidth},
                      radius + borderWidth, withAlpha(theme::border, alpha));
    draw::roundedRect(target, rect, radius, withAlpha(theme::surface, alpha));

    // A tone bar on the left carries success/error without a loud coloured card.
    draw::roundedRect(target,
                      {rect.x + layout_.px(14.0f), rect.y + layout_.px(14.0f),
                       layout_.px(3.0f), rect.height - layout_.px(28.0f)},
                      P(1.5f), withAlpha(tone, alpha));

    draw::textElided(target, fonts_.semibold(), toast_.message, 11,
                     {rect.x + layout_.px(28.0f),
                      rect.y + layout_.px(hasDetail ? 11.0f : 13.0f), rect.width - layout_.px(44.0f),
                      layout_.px(16.0f)},
                     withAlpha(theme::textPrimary, alpha));
    if (hasDetail)
    {
        draw::textElided(target, fonts_.regular(), toast_.detail, 9,
                         {rect.x + layout_.px(28.0f), rect.y + layout_.px(32.0f),
                          rect.width - layout_.px(44.0f), layout_.px(14.0f)},
                         withAlpha(theme::textMuted, alpha));
    }
}

void DashboardScreen::render(sf::RenderTarget& target, const sf::Vector2u& windowSize)
{
    advanceToast(toast_, frameClock_.restart().asSeconds());
    updateLayout(static_cast<float>(windowSize.x), static_cast<float>(windowSize.y));
    clampScrolls();
    draw::setDensity(layout_.scale);

    if (!fonts_.isLoaded())
    {
        // Without a font no text can be drawn; Application reports the reason on
        // the console. Panels are still rendered so the window is not blank.
        sf::RectangleShape notice({layout_.dashboard.content.width,
                                   layout_.dashboard.content.height});
        notice.setPosition({layout_.dashboard.content.x, layout_.dashboard.content.y});
        notice.setFillColor(theme::surface);
        target.draw(notice);
        return;
    }

    components::drawSidebar(target, layout_.nav, state_, fonts_, model_);
    components::drawTopBar(target, layout_.top, fonts_, state_.selectedNav, model_,
                           accountRestoreFailed_, state_.marketQuery, state_.searchFocused,
                           state_.hoveredControl == TicketControl::SearchClear,
                           state_.selectedNav != NavItem::Markets);

    drawPage(target);
    drawToast(target, windowSize);
}

} // namespace screens
} // namespace ui
} // namespace marketlab

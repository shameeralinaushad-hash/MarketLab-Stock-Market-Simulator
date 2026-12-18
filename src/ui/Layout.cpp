#include "ui/Layout.hpp"

#include <algorithm>
#include <cmath>

namespace marketlab
{
namespace ui
{

namespace
{

/// Snap a rectangle to whole pixels. Every edge is rounded before the size is
/// derived, so adjacent panels that share an edge stay exactly adjacent instead
/// of leaving one-pixel seams or overlaps.
Rect snapRect(const Rect& rect)
{
    const float x = std::round(rect.x);
    const float y = std::round(rect.y);
    const float right = std::round(rect.x + rect.width);
    const float bottom = std::round(rect.y + rect.height);
    return {x, y, std::max(0.0f, right - x), std::max(0.0f, bottom - y)};
}

Rect placed(float x, float y, float width, float height)
{
    return snapRect({x, y, width, height});
}

/// Split `total` pixels into `count` equal integer columns and report where each
/// one starts, so a row of cards always begins and ends on a whole pixel.
void integerColumns(float start, float total, float gap, int count, float* positions,
                    float* widths)
{
    const float available = std::max(total - gap * static_cast<float>(count - 1), 0.0f);
    const int base = static_cast<int>(std::floor(available / static_cast<float>(count)));
    const int extra = static_cast<int>(available) - base * count;

    float x = start;
    for (int i = 0; i < count; ++i)
    {
        const float width = static_cast<float>(base + (i < extra ? 1 : 0));
        positions[i] = x;
        widths[i] = std::max(width, 1.0f);
        x += width + gap;
    }
}

} // namespace

AppLayout computeAppLayout(float width, float height)
{
    return computeAppLayout(width, height, 1.0f);
}

AppLayout computeAppLayout(float width, float height, float scale)
{
    AppLayout layout;
    layout.scale = std::clamp(scale, 0.5f, 2.0f);

    const float s = layout.scale;
    const auto S = [s](float designUnits) { return std::round(designUnits * s); };

    layout.width = std::max(width, S(kMinWindowWidth));
    layout.height = std::max(height, S(kMinWindowHeight));

    const float windowWidth = layout.width;
    const float windowHeight = layout.height;

    const float gap = S(kGap);
    const float padding = S(kPagePadding);
    const float sidebarWidth = S(kSidebarWidth);

    // --- Sidebar -----------------------------------------------------------
    layout.nav.sidebar = {0.0f, 0.0f, sidebarWidth, windowHeight};
    layout.nav.logo = placed(S(20.0f), S(20.0f), sidebarWidth - S(40.0f), S(56.0f));

    const float navTop = S(112.0f);
    const float navItemHeight = S(44.0f);
    const float navItemGap = S(8.0f);
    for (int i = 0; i < kNavItemCount; ++i)
    {
        layout.nav.navItems[i] = placed(S(16.0f),
                                       navTop + static_cast<float>(i) * (navItemHeight + navItemGap),
                                       sidebarWidth - S(32.0f), navItemHeight);
    }
    layout.nav.footer = placed(S(16.0f), windowHeight - S(128.0f), sidebarWidth - S(32.0f),
                               S(104.0f));

    // --- Top bar -----------------------------------------------------------
    layout.top.bar = {sidebarWidth, 0.0f, windowWidth - sidebarWidth, S(kTopBarHeight)};
    layout.top.title = placed(sidebarWidth + S(28.0f), S(8.0f), S(230.0f), S(56.0f));

    const float rightPadding = S(24.0f);
    const float topGap = S(12.0f);
    const float accountWidth = S(156.0f);
    const float statusWidth = S(190.0f);

    const float accountX = windowWidth - rightPadding - accountWidth;
    const float statusX = accountX - topGap - statusWidth;
    const float searchRight = statusX - topGap;

    const float searchPreferred =
        std::clamp((windowWidth - sidebarWidth) * 0.28f, S(180.0f), S(300.0f));
    const float searchAvailable = searchRight - (layout.top.title.right() + S(24.0f));
    const float searchWidth = std::max(S(120.0f), std::min(searchPreferred, searchAvailable));
    const float searchX = searchRight - searchWidth;

    layout.top.search = placed(searchX, S(17.0f), searchWidth, S(38.0f));
    layout.top.status = placed(statusX, S(19.0f), statusWidth, S(34.0f));
    layout.top.account = placed(accountX, S(15.0f), accountWidth, S(42.0f));

    // --- Content grid ------------------------------------------------------
    // The content column is capped and centred in the space beside the sidebar,
    // so an ultra-wide monitor gets balanced margins instead of stretched panels.
    const float contentAreaLeft = sidebarWidth + padding;
    const float contentAreaRight = windowWidth - padding;
    const float contentAreaWidth = std::max(contentAreaRight - contentAreaLeft, 0.0f);
    const float contentWidth = std::min(contentAreaWidth, S(kMaxContentWidth));
    const float contentX =
        std::round(contentAreaLeft + (contentAreaWidth - contentWidth) * 0.5f);
    const float contentY = S(kTopBarHeight) + padding;
    const float contentHeight = windowHeight - contentY - padding;
    layout.dashboard.content = {contentX, contentY, contentWidth, contentHeight};

    const float designHeight = windowHeight / s;
    const float cardHeight = S(designHeight < 800.0f ? 96.0f : 108.0f);

    float cardX[kMetricCardCount];
    float cardW[kMetricCardCount];
    integerColumns(contentX, contentWidth, gap, kMetricCardCount, cardX, cardW);
    for (int i = 0; i < kMetricCardCount; ++i)
    {
        layout.dashboard.cards[i] = {cardX[i], contentY, cardW[i], cardHeight};
    }

    const float rowTop = contentY + cardHeight + gap;
    const float remainingHeight = contentHeight - cardHeight - 2.0f * gap;
    float middleHeight = std::clamp(remainingHeight * 0.66f, S(250.0f), S(560.0f));
    float bottomHeight = remainingHeight - middleHeight;
    if (bottomHeight < S(170.0f))
    {
        bottomHeight = std::min(S(170.0f), std::max(remainingHeight - S(200.0f), 0.0f));
        middleHeight = remainingHeight - bottomHeight;
    }

    const float leftWidth = std::round((contentWidth - gap) * 0.46f);
    const float rightWidth = contentWidth - gap - leftWidth;
    layout.dashboard.marketPanel = {contentX, rowTop, leftWidth, middleHeight};
    layout.dashboard.chartPanel = {contentX + leftWidth + gap, rowTop, rightWidth, middleHeight};

    const float bottomTop = rowTop + middleHeight + gap;
    const float portfolioWidth = std::round((contentWidth - gap) * 0.56f);
    const float statsWidth = contentWidth - gap - portfolioWidth;
    layout.dashboard.portfolioPanel = {contentX, bottomTop, portfolioWidth, bottomHeight};
    layout.dashboard.indexPanel = {contentX + portfolioWidth + gap, bottomTop, statsWidth,
                                   bottomHeight};

    // --- Market table rows -------------------------------------------------
    const Rect& marketPanel = layout.dashboard.marketPanel;
    layout.dashboard.marketHeader =
        placed(marketPanel.x + S(16.0f), marketPanel.y + S(64.0f),
               marketPanel.width - S(32.0f), S(20.0f));
    layout.dashboard.marketFooter =
        placed(marketPanel.x + S(16.0f), marketPanel.bottom() - S(26.0f),
               marketPanel.width - S(32.0f), S(16.0f));

    const float rowsTop = marketPanel.y + S(88.0f);
    const float rowsBottom = layout.dashboard.marketFooter.y - S(4.0f);
    const float rowsAvailable = std::max(rowsBottom - rowsTop, 0.0f);
    int rowCount = static_cast<int>(rowsAvailable / S(kMinMarketRowHeight));
    rowCount = std::clamp(rowCount, 0, kMarketRowCount);
    layout.dashboard.marketRowCount = rowCount;

    if (rowCount > 0)
    {
        const float rowHeight =
            std::floor(std::min(S(44.0f), rowsAvailable / static_cast<float>(rowCount)));
        for (int i = 0; i < rowCount; ++i)
        {
            layout.dashboard.marketRows[i] = {
                marketPanel.x + S(8.0f), rowsTop + static_cast<float>(i) * rowHeight,
                marketPanel.width - S(16.0f), rowHeight};
        }
    }

    // --- Markets screen ----------------------------------------------------
    {
        MarketsLayout& markets = layout.markets;
        const Rect& content = layout.dashboard.content;

        // Wide windows give the chart and ticket more room; the list keeps a
        // comfortable reading width instead of growing with the screen.
        const float listFraction = content.width > S(1000.0f) ? 0.42f : 0.50f;
        const float listWidth = std::round((content.width - gap) * listFraction);
        markets.listPanel = {content.x, content.y, listWidth, content.height};
        const Rect& list = markets.listPanel;

        markets.search = placed(list.x + S(16.0f), list.y + S(58.0f), list.width - S(32.0f),
                                S(34.0f));
        markets.searchClear = topSearchClearRect(markets.search);

        const float sortGap = S(8.0f);
        const float sortWidth =
            (list.width - S(32.0f) - 2.0f * sortGap) / static_cast<float>(kSortButtonCount);
        for (int i = 0; i < kSortButtonCount; ++i)
        {
            markets.sortButtons[i] =
                placed(list.x + S(16.0f) + static_cast<float>(i) * (sortWidth + sortGap),
                       list.y + S(102.0f), sortWidth, S(26.0f));
        }

        markets.listHeader =
            placed(list.x + S(16.0f), list.y + S(140.0f), list.width - S(32.0f), S(16.0f));
        markets.listFooter =
            placed(list.x + S(16.0f), list.bottom() - S(28.0f), list.width - S(32.0f), S(16.0f));

        const float rowsTop = markets.listHeader.bottom() + S(6.0f);
        markets.listArea = {list.x + S(8.0f), rowsTop, list.width - S(16.0f),
                            markets.listFooter.y - S(6.0f) - rowsTop};
        markets.rowHeight = S(38.0f);
        markets.visibleRows =
            std::max(1, static_cast<int>(markets.listArea.height / markets.rowHeight));

        const float rightX = list.right() + gap;
        const float rightWidth = content.right() - rightX;
        float ticketHeight = std::clamp(content.height * 0.42f, S(320.0f), S(360.0f));
        ticketHeight = std::min(ticketHeight, content.height - S(200.0f));
        const float chartHeight = content.height - ticketHeight - gap;

        markets.chartPanel = {rightX, content.y, rightWidth, chartHeight};
        markets.ticketPanel = {rightX, content.y + chartHeight + gap, rightWidth, ticketHeight};

        const Rect& ticket = markets.ticketPanel;
        const float quantityWidth = std::min(S(120.0f), ticket.width * 0.36f);
        markets.quantityBox = placed(ticket.x + S(16.0f), ticket.y + S(120.0f), quantityWidth,
                                     S(34.0f));
        markets.quantityMinus = placed(markets.quantityBox.right() + S(8.0f), ticket.y + S(120.0f),
                                       S(34.0f), S(34.0f));
        markets.quantityPlus = placed(markets.quantityMinus.right() + S(8.0f),
                                      ticket.y + S(120.0f), S(34.0f), S(34.0f));

        markets.messageArea = placed(ticket.x + S(16.0f), ticket.bottom() - S(48.0f),
                                     ticket.width - S(32.0f), S(34.0f));
        const float buttonY = markets.messageArea.y - S(46.0f);
        const float buttonWidth = (ticket.width - S(32.0f) - S(8.0f)) * 0.5f;
        markets.buyButton = placed(ticket.x + S(16.0f), buttonY, buttonWidth, S(36.0f));
        markets.sellButton = placed(markets.buyButton.right() + S(8.0f), buttonY, buttonWidth,
                                    S(36.0f));
        markets.confirmButton = markets.buyButton;
        markets.cancelButton = markets.sellButton;
    }

    // --- Portfolio screen --------------------------------------------------
    {
        PortfolioLayout& portfolio = layout.portfolio;
        const DashboardLayout& dashboard = layout.dashboard;
        const Rect& content = dashboard.content;

        for (int i = 0; i < kMetricCardCount; ++i)
        {
            portfolio.cards[i] = dashboard.cards[i];
        }

        portfolio.performancePanel =
            placed(content.x, portfolio.cards[0].bottom() + gap, content.width, S(76.0f));
        portfolio.holdingsPanel =
            placed(content.x, portfolio.performancePanel.bottom() + gap, content.width,
                   content.bottom() - portfolio.performancePanel.bottom() - gap);

        const Rect& panel = portfolio.holdingsPanel;
        portfolio.holdingsHeader =
            placed(panel.x + S(16.0f), panel.y + S(14.0f), panel.width - S(32.0f), S(36.0f));
        portfolio.holdingsColumns =
            placed(panel.x + S(16.0f), panel.y + S(56.0f), panel.width - S(32.0f), S(14.0f));
        portfolio.holdingsFooter =
            placed(panel.x + S(16.0f), panel.bottom() - S(24.0f), panel.width - S(32.0f),
                   S(14.0f));
        const float rowsTop = portfolio.holdingsColumns.bottom() + S(6.0f);
        portfolio.holdingsArea =
            placed(panel.x + S(8.0f), rowsTop, panel.width - S(16.0f),
                   portfolio.holdingsFooter.y - S(6.0f) - rowsTop);
        portfolio.rowHeight = S(32.0f);
        portfolio.visibleRows =
            std::max(1, static_cast<int>(portfolio.holdingsArea.height / portfolio.rowHeight));
        portfolio.browseButton =
            placed(panel.centerX() - S(90.0f), panel.centerY() + S(26.0f), S(180.0f), S(34.0f));
    }

    // --- Trade history screen ---------------------------------------------
    {
        HistoryLayout& history = layout.history;
        const Rect& content = layout.dashboard.content;

        history.panel = content;
        history.header =
            placed(content.x + S(16.0f), content.y + S(14.0f), content.width - S(32.0f),
                   S(46.0f));
        history.columns =
            placed(content.x + S(16.0f), content.y + S(66.0f), content.width - S(32.0f),
                   S(14.0f));
        history.footer =
            placed(content.x + S(16.0f), content.bottom() - S(24.0f), content.width - S(32.0f),
                   S(14.0f));
        const float rowsTop = history.columns.bottom() + S(8.0f);
        history.rowsArea =
            placed(content.x + S(8.0f), rowsTop, content.width - S(16.0f),
                   history.footer.y - S(6.0f) - rowsTop);
        history.rowHeight = S(32.0f);
        history.visibleRows =
            std::max(1, static_cast<int>(history.rowsArea.height / history.rowHeight));
        history.browseButton =
            placed(content.centerX() - S(90.0f), content.centerY() + S(36.0f), S(180.0f),
                   S(34.0f));
    }

    // --- Sector graph screen ----------------------------------------------
    {
        SectorGraphLayout& graph = layout.sectorGraph;
        const Rect& content = layout.dashboard.content;

        const float leftWidth = std::round((content.width - gap) * 0.62f);
        graph.panel = {content.x, content.y, leftWidth, content.height};
        graph.sidePanel = {content.x + leftWidth + gap, content.y,
                           content.width - leftWidth - gap, content.height};

        const Rect& panel = graph.panel;
        const float tabWidth = S(86.0f);
        const float tabGap = S(6.0f);
        const float tabsRight = panel.right() - S(16.0f);
        for (int i = 0; i < kSectorTabCount; ++i)
        {
            const float x = tabsRight - static_cast<float>(kSectorTabCount - i) *
                                             (tabWidth + tabGap) + tabGap;
            graph.tabs[i] = placed(x, panel.y + S(14.0f), tabWidth, S(26.0f));
        }

        graph.graphFooter = placed(panel.x + S(16.0f), panel.bottom() - S(26.0f),
                                   panel.width - S(32.0f), S(16.0f));
        const float canvasTop = panel.y + S(64.0f);
        graph.graphCanvas = placed(panel.x + S(10.0f), canvasTop, panel.width - S(20.0f),
                                   graph.graphFooter.y - S(8.0f) - canvasTop);

        graph.listHeader = placed(panel.x + S(16.0f), panel.y + S(58.0f), panel.width - S(32.0f),
                                  S(16.0f));
        graph.listFooter = placed(panel.x + S(16.0f), panel.bottom() - S(26.0f),
                                  panel.width - S(32.0f), S(16.0f));
        const float listTop = graph.listHeader.bottom() + S(6.0f);
        graph.listArea = placed(panel.x + S(8.0f), listTop, panel.width - S(16.0f),
                                graph.listFooter.y - S(6.0f) - listTop);
        graph.listRowHeight = S(34.0f);
        graph.listVisibleRows =
            std::max(1, static_cast<int>(graph.listArea.height / graph.listRowHeight));

        const Rect& side = graph.sidePanel;
        const float buttonGap = S(8.0f);
        const float buttonWidth =
            (side.width - S(32.0f) - 2.0f * buttonGap) / static_cast<float>(kSectorActionButtonCount);
        for (int i = 0; i < kSectorActionButtonCount; ++i)
        {
            graph.actionButtons[i] =
                placed(side.x + S(16.0f) + static_cast<float>(i) * (buttonWidth + buttonGap),
                       side.y + S(140.0f), buttonWidth, S(30.0f));
        }
    }

    // --- Signals screen ----------------------------------------------------
    {
        SignalsLayout& signals = layout.signals;
        const Rect& content = layout.dashboard.content;

        const float leftWidth = std::round((content.width - gap) * 0.64f);
        signals.panel = {content.x, content.y, leftWidth, content.height};
        signals.sidePanel = {content.x + leftWidth + gap, content.y,
                             content.width - leftWidth - gap, content.height};

        const Rect& panel = signals.panel;
        const float tabWidth = S(50.0f);
        const float tabGap = S(6.0f);
        const float tabsRight = panel.right() - S(16.0f);
        for (int i = 0; i < kSignalFilterCount; ++i)
        {
            const float x = tabsRight - static_cast<float>(kSignalFilterCount - i) *
                                             (tabWidth + tabGap) + tabGap;
            signals.tabs[i] = placed(x, panel.y + S(14.0f), tabWidth, S(26.0f));
        }

        signals.listHeader = placed(panel.x + S(16.0f), panel.y + S(58.0f),
                                    panel.width - S(32.0f), S(16.0f));
        signals.listFooter = placed(panel.x + S(16.0f), panel.bottom() - S(26.0f),
                                    panel.width - S(32.0f), S(16.0f));
        const float listTop = signals.listHeader.bottom() + S(6.0f);
        signals.listArea = placed(panel.x + S(8.0f), listTop, panel.width - S(16.0f),
                                  signals.listFooter.y - S(6.0f) - listTop);
        signals.rowHeight = S(38.0f);
        signals.visibleRows =
            std::max(1, static_cast<int>(signals.listArea.height / signals.rowHeight));

        const Rect& side = signals.sidePanel;
        signals.openButton = placed(side.x + S(16.0f), side.bottom() - S(78.0f),
                                    side.width - S(32.0f), S(34.0f));
    }

    // --- Settings screen ---------------------------------------------------
    {
        SettingsLayout& settings = layout.settings;
        const Rect& content = layout.dashboard.content;

        // A dedicated action strip keeps the download button visible above
        // the four read-only information cards.
        const float updateHeight = S(64.0f);
        settings.updatePanel = placed(content.x, content.y, content.width, updateHeight);
        const float buttonWidth = std::min(S(200.0f), settings.updatePanel.width - S(32.0f));
        settings.updateButton =
            placed(settings.updatePanel.right() - S(16.0f) - buttonWidth,
                   settings.updatePanel.y + S(15.0f), buttonWidth, S(34.0f));

        const float cardsTop = settings.updatePanel.bottom() + gap;
        const float cardWidth = std::round((content.width - gap) * 0.5f);
        const float cardHeight = std::round((content.bottom() - cardsTop - gap) * 0.5f);
        const float bottomHeight = std::max(0.0f, content.bottom() - (cardsTop + cardHeight + gap));

        settings.cards[0] = placed(content.x, cardsTop, cardWidth, cardHeight);
        settings.cards[1] = placed(content.x + cardWidth + gap, cardsTop,
                                   content.width - cardWidth - gap, cardHeight);
        settings.cards[2] = placed(content.x, cardsTop + cardHeight + gap, cardWidth,
                                   bottomHeight);
        settings.cards[3] = placed(content.x + cardWidth + gap, cardsTop + cardHeight + gap,
                                   content.width - cardWidth - gap, bottomHeight);
    }

    return layout;
}

} // namespace ui
} // namespace marketlab

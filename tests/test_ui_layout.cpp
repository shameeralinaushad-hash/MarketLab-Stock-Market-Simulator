// Headless tests for the SFML-independent parts of the dashboard: number/date
// formatting and the responsive layout geometry. Drawing itself is inspected by
// running the application; these checks catch overlap and formatting mistakes.

#include <cmath>
#include <string>

#include "TestSuites.hpp"
#include "TestSupport.hpp"
#include "ui/Formatting.hpp"
#include "ui/Layout.hpp"
#include "ui/UiState.hpp"

namespace marketlab
{
namespace test
{
namespace
{

bool nearlyEqual(float a, float b, float epsilon = 0.5f)
{
    return std::fabs(a - b) <= epsilon;
}

bool isValidRect(const ui::Rect& rect)
{
    return rect.width > 0.0f && rect.height > 0.0f;
}

bool isInside(const ui::Rect& inner, const ui::Rect& outer)
{
    return inner.x >= outer.x - 0.5f && inner.y >= outer.y - 0.5f &&
           inner.right() <= outer.right() + 0.5f &&
           inner.bottom() <= outer.bottom() + 0.5f;
}

} // namespace

void runUiLayoutTests()
{
    std::cout << "\n[Suite] UI formatting and layout\n";

    // --- Number and date formatting --------------------------------------
    check(ui::formatMoney(100000.0) == "$100,000.00", "money formats with grouping");
    check(ui::formatMoney(98450.5) == "$98,450.50", "money keeps two decimals");
    check(ui::formatMoney(-1234.56) == "-$1,234.56", "negative money uses a leading minus");
    check(ui::formatMoney(0.0) == "$0.00", "zero money is well formed");
    check(ui::formatMoney(1234567.891) == "$1,234,567.89", "money rounds to cents");
    check(ui::formatMoney(std::nan("")) == "n/a", "non-finite money is not printed");

    check(ui::formatSignedMoney(100.0) == "+$100.00", "positive money is signed");
    check(ui::formatSignedMoney(-100.0) == "-$100.00", "negative signed money is unchanged");
    check(ui::formatSignedMoney(0.0) == "$0.00", "zero signed money has no plus");

    check(ui::formatPrice(349.46) == "$349.46", "prices use the money format");
    check(ui::formatNumber(20123.45) == "20,123.45", "index points use grouped numbers");
    check(ui::formatNumber(-5.0) == "-5.00", "negative numbers keep their sign");
    check(ui::formatSignedNumber(12.5) == "+12.50", "positive numbers are signed");
    check(ui::formatSignedNumber(-12.5) == "-12.50", "negative signed numbers are unchanged");
    check(ui::formatSignedPercent(0.354) == "+0.35%", "positive percent is signed");
    check(ui::formatSignedPercent(-1.2) == "-1.20%", "negative percent keeps its sign");
    check(ui::formatSignedPercent(0.0) == "0.00%", "zero percent has no sign");
    check(ui::formatSignedPercent(-0.0001) == "0.00%", "tiny negative percent becomes zero");
    check(ui::formatPriceChange(1.23, 0.354) == "+$1.23 (+0.35%)",
          "absolute and percent movement combine");

    check(ui::formatDateShort("2026-12-07") == "Dec 07", "short date formats");
    check(ui::formatDateLong("2026-12-07") == "Dec 07, 2026", "long date formats");
    check(ui::formatDateShort("not-a-date") == "not-a-date", "unknown dates pass through");
    check(ui::formatDateLong("") == "", "empty dates pass through");
    check(ui::formatDateShort("2026-13-01") == "2026-13-01", "invalid months pass through");

    // --- Rectangle helpers ------------------------------------------------
    {
        const ui::Rect rect{10.0f, 20.0f, 100.0f, 50.0f};
        check(rect.contains(10.0f, 20.0f) && rect.contains(110.0f, 70.0f),
              "rectangle contains its corners");
        check(!rect.contains(9.9f, 20.0f) && !rect.contains(110.1f, 70.0f),
              "rectangle rejects points outside");
        check(nearlyEqual(rect.right(), 110.0f) && nearlyEqual(rect.bottom(), 70.0f),
              "rectangle edges are computed correctly");
        check(nearlyEqual(rect.centerX(), 60.0f) && nearlyEqual(rect.centerY(), 45.0f),
              "rectangle center is computed correctly");
        const ui::Rect inner = rect.inset(10.0f);
        check(nearlyEqual(inner.x, 20.0f) && nearlyEqual(inner.width, 80.0f) &&
                  nearlyEqual(inner.y, 30.0f) && nearlyEqual(inner.height, 30.0f),
              "inset shrinks every edge");
        check(ui::overlaps(rect, {50.0f, 30.0f, 100.0f, 50.0f}), "overlap detects shared area");
        check(!ui::overlaps(rect, {200.0f, 20.0f, 20.0f, 20.0f}),
              "overlap rejects disjoint rectangles");
    }

    // --- Default 1440x900 layout -----------------------------------------
    {
        const ui::AppLayout layout = ui::computeAppLayout(1440.0f, 900.0f);
        check(nearlyEqual(layout.width, 1440.0f) && nearlyEqual(layout.height, 900.0f),
              "default layout keeps the window size");
        check(nearlyEqual(layout.nav.sidebar.width, ui::kSidebarWidth) &&
                  nearlyEqual(layout.nav.sidebar.height, 900.0f),
              "sidebar spans the full height");
        check(nearlyEqual(layout.top.bar.height, ui::kTopBarHeight),
              "top bar uses the theme height");
        check(nearlyEqual(layout.dashboard.content.x, ui::kSidebarWidth + ui::kPagePadding) &&
                  nearlyEqual(layout.dashboard.content.y, ui::kTopBarHeight + ui::kPagePadding),
              "content starts after the sidebar and top bar");

        bool cardsValid = true;
        bool cardsEqual = true;
        for (int i = 0; i < ui::kMetricCardCount; ++i)
        {
            cardsValid = cardsValid && isValidRect(layout.dashboard.cards[i]) &&
                         isInside(layout.dashboard.cards[i], layout.dashboard.content);
            cardsEqual = cardsEqual && nearlyEqual(layout.dashboard.cards[i].width,
                                                   layout.dashboard.cards[0].width);
            if (i > 0)
            {
                cardsValid = cardsValid &&
                             nearlyEqual(layout.dashboard.cards[i].x,
                                         layout.dashboard.cards[i - 1].right() + ui::kGap) &&
                             !ui::overlaps(layout.dashboard.cards[i],
                                           layout.dashboard.cards[i - 1]);
            }
        }
        check(cardsValid, "metric cards are equal, ordered and inside the content");
        check(cardsEqual, "metric cards share one width");

        check(isValidRect(layout.dashboard.marketPanel) &&
                  isValidRect(layout.dashboard.chartPanel),
              "market and chart panels have positive size");
        check(!ui::overlaps(layout.dashboard.marketPanel, layout.dashboard.chartPanel),
              "market and chart panels do not overlap");
        check(nearlyEqual(layout.dashboard.marketPanel.y, layout.dashboard.chartPanel.y) &&
                  nearlyEqual(layout.dashboard.marketPanel.height,
                              layout.dashboard.chartPanel.height),
              "market and chart panels share a row");
        check(nearlyEqual(layout.dashboard.chartPanel.right(),
                          layout.dashboard.content.right()),
              "chart panel reaches the right content edge");

        check(isValidRect(layout.dashboard.portfolioPanel) &&
                  isValidRect(layout.dashboard.indexPanel),
              "portfolio and stats panels have positive size");
        check(!ui::overlaps(layout.dashboard.portfolioPanel, layout.dashboard.indexPanel),
              "portfolio and stats panels do not overlap");
        check(nearlyEqual(layout.dashboard.portfolioPanel.y,
                          layout.dashboard.marketPanel.bottom() + ui::kGap),
              "bottom row starts below the middle row");
        check(nearlyEqual(layout.dashboard.indexPanel.right(),
                          layout.dashboard.content.right()),
              "stats panel reaches the right content edge");
        check(layout.dashboard.content.bottom() <= 900.0f - ui::kPagePadding + 0.5f,
              "content stops before the bottom padding");

        bool rowsValid = layout.dashboard.marketRowCount > 0 &&
                         layout.dashboard.marketRowCount <= ui::kMarketRowCount;
        for (int i = 0; i < layout.dashboard.marketRowCount; ++i)
        {
            rowsValid = rowsValid && isValidRect(layout.dashboard.marketRows[i]) &&
                        isInside(layout.dashboard.marketRows[i], layout.dashboard.marketPanel);
            if (i > 0)
            {
                rowsValid = rowsValid &&
                            layout.dashboard.marketRows[i].y >
                                layout.dashboard.marketRows[i - 1].y &&
                            !ui::overlaps(layout.dashboard.marketRows[i],
                                          layout.dashboard.marketRows[i - 1]);
            }
        }
        check(rowsValid, "market rows are ordered and inside the market panel");
        check(layout.dashboard.marketRowCount == ui::kMarketRowCount,
              "default layout shows the full watchlist");

        bool navValid = true;
        for (int i = 0; i < ui::kNavItemCount; ++i)
        {
            navValid = navValid && isValidRect(layout.nav.navItems[i]) &&
                       isInside(layout.nav.navItems[i], layout.nav.sidebar);
            if (i > 0)
            {
                navValid = navValid &&
                           !ui::overlaps(layout.nav.navItems[i], layout.nav.navItems[i - 1]);
            }
        }
        check(navValid, "navigation items are ordered and inside the sidebar");

        const ui::TopBarLayout& top = layout.top;
        check(isValidRect(top.title) && isValidRect(top.search) &&
                  isValidRect(top.status) && isValidRect(top.account),
              "top bar controls have positive size");
        check(!ui::overlaps(top.title, top.search) && !ui::overlaps(top.search, top.status) &&
                  !ui::overlaps(top.status, top.account),
              "top bar controls do not overlap");
        check(top.account.right() <= 1440.0f - 24.0f + 0.5f,
              "account chip respects the right padding");
        check(isInside(top.title, top.bar) && isInside(top.search, top.bar) &&
                  isInside(top.status, top.bar) && isInside(top.account, top.bar),
              "top bar controls stay inside the bar");
    }

    // --- Minimum usable 1100x700 layout ----------------------------------
    {
        const ui::AppLayout layout = ui::computeAppLayout(1100.0f, 700.0f);
        check(nearlyEqual(layout.width, 1100.0f) && nearlyEqual(layout.height, 700.0f),
              "minimum layout is not clamped down");
        check(isValidRect(layout.dashboard.content), "minimum content has positive size");
        check(layout.dashboard.cards[0].width >= 150.0f,
              "minimum metric cards stay readable");
        check(layout.dashboard.chartPanel.width >= 300.0f,
              "minimum chart stays readable");
        check(layout.dashboard.portfolioPanel.height >= 160.0f,
              "minimum bottom row stays readable");
        check(!ui::overlaps(layout.dashboard.marketPanel, layout.dashboard.chartPanel) &&
                  !ui::overlaps(layout.dashboard.portfolioPanel, layout.dashboard.indexPanel),
              "minimum layout has no panel overlap");
        check(layout.dashboard.content.bottom() <= 700.0f - ui::kPagePadding + 0.5f,
              "minimum content stops before the bottom padding");
        check(!ui::overlaps(layout.top.title, layout.top.search),
              "minimum top bar keeps the title clear");
    }

    // --- Phase 6 pages at both supported sizes ----------------------------
    {
        check(ui::clampScrollOffset(5, 10, 13) == 3, "scroll clamps to the last page");
        check(ui::clampScrollOffset(-4, 10, 13) == 0, "scroll never goes negative");
        check(ui::clampScrollOffset(9, 10, 4) == 0, "scroll collapses when every row fits");
        check(ui::clampScrollOffset(2, 0, 5) == 0, "scroll is zero without visible rows");
        check(ui::rowIndexAt({0.0f, 0.0f, 200.0f, 80.0f}, 40.0f, 2, 10.0f, 45.0f) == 3,
              "row hit testing adds the scroll offset");
        check(ui::rowIndexAt({0.0f, 0.0f, 200.0f, 80.0f}, 40.0f, 2, 10.0f, 120.0f) == -1,
              "row hit testing rejects points below the table");
        check(ui::navItemAt(-1) == ui::NavItem::Dashboard &&
                  ui::navItemAt(2) == ui::NavItem::Signals &&
                  ui::navItemAt(4) == ui::NavItem::TradeHistory &&
                  ui::navItemAt(5) == ui::NavItem::SectorGraph &&
                  ui::navItemAt(6) == ui::NavItem::Settings &&
                  ui::navItemAt(99) == ui::NavItem::Dashboard,
              "navigation indices map safely to pages");
        check(ui::kNavigationItemCount == ui::kNavItemCount &&
                  ui::kNavigationItemCount == 7,
              "every sidebar destination has matching layout and state counts");
        check(std::string(ui::navItemTitle(ui::NavItem::TradeHistory)) == "Trade History" &&
                  std::string(ui::navItemTitle(ui::NavItem::Signals)) == "Signals" &&
                  std::string(ui::navItemTitle(ui::NavItem::SectorGraph)) == "Sector Graph" &&
                  std::string(ui::navItemSubtitle(ui::NavItem::Signals)).find("BUY") !=
                      std::string::npos &&
                  std::string(ui::navItemSubtitle(ui::NavItem::Settings)).find("Application") !=
                      std::string::npos,
              "every page has a title and a descriptive subtitle");
    }

    const float sizes[2][2] = {{1440.0f, 900.0f}, {1100.0f, 700.0f}};
    const std::string sizeNames[2] = {"1440x900", "1100x700"};
    for (int s = 0; s < 2; ++s)
    {
        const ui::AppLayout layout = ui::computeAppLayout(sizes[s][0], sizes[s][1]);
        const ui::Rect& content = layout.dashboard.content;
        const std::string prefix = sizeNames[s] + ": ";

        // --- Markets ------------------------------------------------------
        {
            const ui::MarketsLayout& markets = layout.markets;
            check(isValidRect(markets.listPanel) && isValidRect(markets.chartPanel) &&
                      isValidRect(markets.ticketPanel),
                  prefix + "market panels have positive size");
            check(isInside(markets.listPanel, content) && isInside(markets.chartPanel, content) &&
                      isInside(markets.ticketPanel, content),
                  prefix + "market panels stay inside the content");
            check(!ui::overlaps(markets.listPanel, markets.chartPanel) &&
                      !ui::overlaps(markets.listPanel, markets.ticketPanel) &&
                      !ui::overlaps(markets.chartPanel, markets.ticketPanel),
                  prefix + "markets panels do not overlap");
            check(nearlyEqual(markets.listPanel.x, content.x) &&
                      nearlyEqual(markets.chartPanel.right(), content.right()) &&
                      nearlyEqual(markets.ticketPanel.right(), content.right()),
                  prefix + "markets columns reach the content edges");
            check(nearlyEqual(markets.chartPanel.bottom() + ui::kGap, markets.ticketPanel.y) &&
                      markets.chartPanel.height >= 220.0f,
                  prefix + "chart and ticket stack with a readable chart");

            check(isValidRect(markets.listArea) && isInside(markets.listArea, markets.listPanel) &&
                      markets.visibleRows > 0,
                  prefix + "instrument list has scrollable rows");
            check(isInside(markets.search, markets.listPanel) &&
                      isInside(markets.listHeader, markets.listPanel) &&
                      isInside(markets.listFooter, markets.listPanel),
                  prefix + "search, header and footer stay inside the list panel");
            check(markets.search.bottom() < markets.sortButtons[0].y &&
                      markets.sortButtons[0].bottom() < markets.listHeader.y &&
                      markets.listHeader.bottom() <= markets.listArea.y,
                  prefix + "search, sort and list header are ordered");
            bool sortsInside = true;
            for (int i = 0; i < ui::kSortButtonCount; ++i)
            {
                sortsInside = sortsInside && isInside(markets.sortButtons[i], markets.listPanel);
                if (i > 0)
                {
                    sortsInside = sortsInside && markets.sortButtons[i].x >
                                                     markets.sortButtons[i - 1].right();
                }
            }
            check(sortsInside, prefix + "sort buttons fit without overlap");

            check(isInside(markets.quantityBox, markets.ticketPanel) &&
                      isInside(markets.quantityMinus, markets.ticketPanel) &&
                      isInside(markets.quantityPlus, markets.ticketPanel) &&
                      isInside(markets.buyButton, markets.ticketPanel) &&
                      isInside(markets.sellButton, markets.ticketPanel) &&
                      isInside(markets.messageArea, markets.ticketPanel),
                  prefix + "ticket controls stay inside the ticket");
            check(markets.quantityMinus.x > markets.quantityBox.right() &&
                      markets.quantityPlus.x > markets.quantityMinus.right(),
                  prefix + "quantity stepper is ordered");
            check(!ui::overlaps(markets.buyButton, markets.sellButton) &&
                      markets.buyButton.right() < markets.sellButton.x &&
                      markets.buyButton.bottom() < markets.messageArea.y,
                  prefix + "buy, sell and status message do not overlap");
            check(nearlyEqual(markets.confirmButton.x, markets.buyButton.x) &&
                      nearlyEqual(markets.cancelButton.x, markets.sellButton.x),
                  prefix + "confirmation buttons reuse the action row");
        }

        // --- Portfolio ----------------------------------------------------
        {
            const ui::PortfolioLayout& portfolio = layout.portfolio;
            check(isValidRect(portfolio.performancePanel) &&
                      isValidRect(portfolio.holdingsPanel) &&
                      isInside(portfolio.performancePanel, content) &&
                      isInside(portfolio.holdingsPanel, content),
                  prefix + "portfolio panels are valid and inside the content");
            check(!ui::overlaps(portfolio.performancePanel, portfolio.holdingsPanel) &&
                      nearlyEqual(portfolio.holdingsPanel.y,
                                  portfolio.performancePanel.bottom() + ui::kGap),
                  prefix + "portfolio panels stack without overlap");
            check(nearlyEqual(portfolio.holdingsPanel.bottom(), content.bottom()),
                  prefix + "holdings panel fills the remaining height");
            check(isValidRect(portfolio.holdingsArea) &&
                      isInside(portfolio.holdingsArea, portfolio.holdingsPanel) &&
                      portfolio.visibleRows > 0,
                  prefix + "holdings table has scrollable rows");
            check(portfolio.holdingsHeader.bottom() <= portfolio.holdingsColumns.y &&
                      portfolio.holdingsColumns.bottom() < portfolio.holdingsArea.y,
                  prefix + "portfolio title, columns and rows are ordered");
            check(isInside(portfolio.browseButton, portfolio.holdingsPanel),
                  prefix + "portfolio empty-state button fits");
        }

        // --- Trade history -------------------------------------------------
        {
            const ui::HistoryLayout& history = layout.history;
            check(isValidRect(history.panel) && isInside(history.panel, content),
                  prefix + "history panel fills the content");
            check(isValidRect(history.rowsArea) && isInside(history.rowsArea, history.panel) &&
                      history.visibleRows > 0,
                  prefix + "history table has scrollable rows");
            check(isInside(history.header, history.panel) &&
                      isInside(history.columns, history.panel) &&
                      isInside(history.footer, history.panel),
                  prefix + "history header, columns and footer stay inside");
            check(history.columns.bottom() < history.rowsArea.y &&
                      history.rowsArea.bottom() < history.footer.y,
                  prefix + "history columns, rows and footer are ordered");
            check(isInside(history.browseButton, history.panel),
                  prefix + "history empty-state button fits");
        }

        // --- Sector graph --------------------------------------------------
        {
            const ui::SectorGraphLayout& graph = layout.sectorGraph;
            check(isValidRect(graph.panel) && isValidRect(graph.sidePanel) &&
                      isInside(graph.panel, content) && isInside(graph.sidePanel, content),
                  prefix + "sector graph panels are valid and inside the content");
            check(!ui::overlaps(graph.panel, graph.sidePanel) &&
                      nearlyEqual(graph.panel.right() + ui::kGap, graph.sidePanel.x) &&
                      nearlyEqual(graph.sidePanel.bottom(), content.bottom()),
                  prefix + "sector graph panels sit side by side with the shared gap");
            check(isValidRect(graph.graphCanvas) && isInside(graph.graphCanvas, graph.panel) &&
                      graph.graphCanvas.height > 150.0f,
                  prefix + "sector graph canvas has room to draw the nodes");
            check(isValidRect(graph.listArea) && isInside(graph.listArea, graph.panel) &&
                      graph.listVisibleRows > 0,
                  prefix + "sector list has scrollable rows");
            check(isInside(graph.graphFooter, graph.panel) &&
                      isInside(graph.listHeader, graph.panel) &&
                      isInside(graph.listFooter, graph.panel),
                  prefix + "sector graph header and footer stay inside the panel");
            bool tabsValid = true;
            for (int i = 0; i < ui::kSectorTabCount; ++i)
            {
                tabsValid = tabsValid && isValidRect(graph.tabs[i]) &&
                            isInside(graph.tabs[i], graph.panel);
                if (i > 0)
                {
                    tabsValid = tabsValid && graph.tabs[i].x > graph.tabs[i - 1].right() &&
                                !ui::overlaps(graph.tabs[i], graph.tabs[i - 1]);
                }
            }
            check(tabsValid, prefix + "sector graph tabs fit without overlap");
            bool actionsValid = true;
            for (int i = 0; i < ui::kSectorActionButtonCount; ++i)
            {
                actionsValid = actionsValid && isValidRect(graph.actionButtons[i]) &&
                               isInside(graph.actionButtons[i], graph.sidePanel);
                if (i > 0)
                {
                    actionsValid = actionsValid &&
                                  graph.actionButtons[i].x > graph.actionButtons[i - 1].right();
                }
            }
            check(actionsValid, prefix + "sector traversal buttons fit inside the side panel");
        }

        // --- Signals --------------------------------------------------------
        {
            const ui::SignalsLayout& signals = layout.signals;
            check(isValidRect(signals.panel) && isValidRect(signals.sidePanel) &&
                      isInside(signals.panel, content) && isInside(signals.sidePanel, content),
                  prefix + "signals panels are valid and inside the content");
            check(!ui::overlaps(signals.panel, signals.sidePanel) &&
                      nearlyEqual(signals.panel.right() + ui::kGap, signals.sidePanel.x) &&
                      nearlyEqual(signals.sidePanel.bottom(), content.bottom()),
                  prefix + "signals panels sit side by side with the shared gap");
            check(isValidRect(signals.listArea) && isInside(signals.listArea, signals.panel) &&
                      signals.visibleRows > 0 && signals.rowHeight > 0.0f,
                  prefix + "signal list has scrollable rows");
            check(isInside(signals.listHeader, signals.panel) &&
                      isInside(signals.listFooter, signals.panel) &&
                      signals.listHeader.bottom() < signals.listArea.y &&
                      signals.listArea.bottom() < signals.listFooter.y,
                  prefix + "signal list header, rows and footer are ordered");
            bool tabsValid = true;
            for (int i = 0; i < ui::kSignalFilterCount; ++i)
            {
                tabsValid = tabsValid && isValidRect(signals.tabs[i]) &&
                            isInside(signals.tabs[i], signals.panel);
                if (i > 0)
                {
                    tabsValid = tabsValid && signals.tabs[i].x > signals.tabs[i - 1].right() &&
                                !ui::overlaps(signals.tabs[i], signals.tabs[i - 1]);
                }
            }
            check(tabsValid, prefix + "signal filter tabs fit without overlap");
            check(isValidRect(signals.openButton) && isInside(signals.openButton, signals.sidePanel) &&
                      signals.openButton.height >= 28.0f &&
                      signals.openButton.width >= 140.0f,
                  prefix + "signals side-panel action fits its panel");
            check(signals.listFooter.bottom() < signals.openButton.y ||
                      signals.sidePanel.x > signals.panel.right(),
                  prefix + "signals panels keep their footer and action apart");
        }

        // --- Settings -------------------------------------------------------
        {
            const ui::SettingsLayout& settings = layout.settings;
            bool cardsValid = true;
            bool cardsInside = true;
            bool noOverlap = true;
            for (int i = 0; i < ui::kSettingsCardCount; ++i)
            {
                cardsValid = cardsValid && isValidRect(settings.cards[i]) &&
                             settings.cards[i].width > 280.0f &&
                             settings.cards[i].height > 180.0f;
                cardsInside = cardsInside && isInside(settings.cards[i], content);
                for (int j = i + 1; j < ui::kSettingsCardCount; ++j)
                {
                    noOverlap = noOverlap && !ui::overlaps(settings.cards[i], settings.cards[j]);
                }
            }
            check(cardsValid, prefix + "settings cards are large enough for their content");
            check(cardsInside && noOverlap,
                  prefix + "settings cards fill the content without overlap");
            check(nearlyEqual(settings.cards[0].x, content.x) &&
                      nearlyEqual(settings.cards[1].x,
                                  settings.cards[0].right() + ui::kGap) &&
                      nearlyEqual(settings.cards[2].y,
                                  settings.cards[0].bottom() + ui::kGap) &&
                      nearlyEqual(settings.cards[3].bottom(), content.bottom()),
                  prefix + "settings grid uses the shared gap and edges");
            check(isValidRect(settings.updatePanel) &&
                      isInside(settings.updatePanel, content) &&
                      nearlyEqual(settings.updatePanel.bottom() + ui::kGap,
                                  settings.cards[0].y),
                  prefix + "market update strip sits above the settings cards");
            check(isValidRect(settings.updateButton) &&
                      isInside(settings.updateButton, settings.updatePanel) &&
                      settings.updateButton.width >= 140.0f &&
                      settings.updateButton.height >= 28.0f,
                  prefix + "market update button is large enough inside the strip");
            check(!ui::overlaps(settings.updatePanel, settings.cards[0]) &&
                      !ui::overlaps(settings.updatePanel, settings.cards[1]),
                  prefix + "market update strip does not overlap the cards");
        }
    }

    // --- 125% DPI on a maximized 1920x1111 client -------------------------
    {
        check(nearlyEqual(ui::computeUiScale(1.25f, 1920.0f, 1111.0f), 1.25f),
              "125% DPI selects a 1.25x UI density");
        check(nearlyEqual(ui::computeUiScale(1.25f, 1100.0f, 700.0f), 1.0f),
              "the minimum window caps the density back to 1.0");
        check(nearlyEqual(ui::computeUiScale(1.0f, 1920.0f, 1111.0f), 1.0f),
              "100% DPI keeps the design density");

        const ui::AppLayout layout =
            ui::computeAppLayout(1920.0f, 1111.0f,
                                 ui::computeUiScale(1.25f, 1920.0f, 1111.0f));
        check(nearlyEqual(layout.scale, 1.25f), "the scaled layout records its density");
        check(nearlyEqual(layout.nav.sidebar.width, ui::kSidebarWidth * 1.25f, 1.0f),
              "the sidebar scales with the UI density");

        const ui::Rect& content = layout.dashboard.content;
        check(nearlyEqual(content.width, ui::kMaxContentWidth * 1.25f, 1.5f),
              "the content column stops at the scaled maximum width");
        const float leftMargin = content.x - layout.nav.sidebar.right();
        const float rightMargin = layout.width - content.right();
        check(nearlyEqual(leftMargin, rightMargin, 1.5f),
              "wide content is centred between the sidebar and the window edge");
        check(isValidRect(content) && content.bottom() <= 1111.0f - layout.px(ui::kPagePadding) + 0.5f,
              "scaled content stays inside the window");
        check(layout.dashboard.marketRowCount == ui::kMarketRowCount,
              "a maximized window shows the whole watchlist");
        check(!ui::overlaps(layout.dashboard.marketPanel, layout.dashboard.chartPanel) &&
                  !ui::overlaps(layout.dashboard.portfolioPanel, layout.dashboard.indexPanel),
              "scaled dashboard panels keep their gaps");
        check(nearlyEqual(layout.dashboard.chartPanel.right(), content.right()) &&
                  nearlyEqual(layout.dashboard.indexPanel.right(), content.right()),
              "scaled dashboard rows reach the content edge");
        check(nearlyEqual(layout.markets.listPanel.right() + layout.px(ui::kGap),
                          layout.markets.chartPanel.x) &&
                  nearlyEqual(layout.markets.chartPanel.right(), content.right()),
              "scaled markets columns share one gap and edge");
        check(layout.markets.visibleRows > 0 && layout.portfolio.visibleRows > 0 &&
                  layout.history.visibleRows > 0,
              "scaled tables keep scrollable rows");
    }

    // --- Smaller windows are clamped to the minimum -----------------------
    {
        const ui::AppLayout layout = ui::computeAppLayout(800.0f, 500.0f);
        check(nearlyEqual(layout.width, ui::kMinWindowWidth) &&
                  nearlyEqual(layout.height, ui::kMinWindowHeight),
              "small windows are clamped to the minimum size");
        check(isValidRect(layout.dashboard.content),
              "clamped layout still has positive content");
    }

    // --- Density sweep: every supported size keeps panels apart ------------
    {
        bool contentInside = true;
        bool panelsSeparated = true;
        bool rowsInside = true;
        bool tablesUsable = true;

        for (float width = 1100.0f; width <= 2000.0f; width += 50.0f)
        {
            for (float height = 700.0f; height <= 1250.0f; height += 50.0f)
            {
                const float scale = ui::computeUiScale(1.25f, width, height);
                const ui::AppLayout layout = ui::computeAppLayout(width, height, scale);
                const ui::Rect& content = layout.dashboard.content;

                contentInside =
                    contentInside && content.x >= layout.nav.sidebar.right() - 0.5f &&
                    content.right() <= width + 0.5f && content.bottom() <= height + 0.5f;

                panelsSeparated =
                    panelsSeparated &&
                    !ui::overlaps(layout.dashboard.marketPanel, layout.dashboard.chartPanel) &&
                    !ui::overlaps(layout.dashboard.portfolioPanel, layout.dashboard.indexPanel) &&
                    !ui::overlaps(layout.markets.listPanel, layout.markets.chartPanel) &&
                    !ui::overlaps(layout.markets.chartPanel, layout.markets.ticketPanel) &&
                    !ui::overlaps(layout.sectorGraph.panel, layout.sectorGraph.sidePanel) &&
                    !ui::overlaps(layout.signals.panel, layout.signals.sidePanel);

                rowsInside = rowsInside && layout.dashboard.marketRowCount > 0;
                for (int i = 0; i < layout.dashboard.marketRowCount; ++i)
                {
                    rowsInside = rowsInside && isValidRect(layout.dashboard.marketRows[i]) &&
                                 isInside(layout.dashboard.marketRows[i],
                                          layout.dashboard.marketPanel);
                }

                tablesUsable = tablesUsable && layout.markets.visibleRows > 0 &&
                               layout.portfolio.visibleRows > 0 &&
                               layout.history.visibleRows > 0 &&
                               layout.sectorGraph.listVisibleRows > 0 &&
                               layout.sectorGraph.graphCanvas.height > 0.0f &&
                               layout.signals.visibleRows > 0 &&
                               layout.signals.listArea.height > 0.0f &&
                               layout.markets.chartPanel.height > 0.0f &&
                               layout.markets.ticketPanel.height > 0.0f;
            }
        }

        check(contentInside, "every window size keeps the content inside the window");
        check(panelsSeparated, "every window size keeps panels from overlapping");
        check(rowsInside, "every window size places each watchlist row inside the market panel");
        check(tablesUsable, "every window size keeps the tables and ticket panel usable");
    }
}

} // namespace test
} // namespace marketlab

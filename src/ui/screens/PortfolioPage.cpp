#include "ui/screens/PortfolioPage.hpp"

#include <algorithm>
#include <string>

#include "domain/AccountState.hpp"
#include "ui/Draw.hpp"
#include "ui/Formatting.hpp"
#include "ui/Movement.hpp"
#include "ui/SectorStyle.hpp"
#include "ui/Theme.hpp"
#include "ui/components/Button.hpp"
#include "ui/screens/DashboardPage.hpp"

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


struct HoldingColumns
{
    Rect instrument;
    Rect quantity;
    Rect average;
    Rect cost;
    Rect last;
    Rect value;
    Rect pnl;
};

HoldingColumns holdingColumnsFor(const Rect& row)
{
    const float left = row.x + P(12.0f);
    const float width = row.width - P(24.0f);
    HoldingColumns columns;
    columns.instrument = {left, row.y, width * 0.25f, row.height};
    columns.quantity = {left + width * 0.26f, row.y, width * 0.07f, row.height};
    columns.average = {left + width * 0.34f, row.y, width * 0.10f, row.height};
    columns.cost = {left + width * 0.45f, row.y, width * 0.11f, row.height};
    columns.last = {left + width * 0.57f, row.y, width * 0.10f, row.height};
    columns.value = {left + width * 0.68f, row.y, width * 0.13f, row.height};
    columns.pnl = {left + width * 0.82f, row.y, width * 0.18f, row.height};
    return columns;
}

void drawPerformancePanel(sf::RenderTarget& target, const Rect& rect, const UiFonts& fonts,
                          const AccountSummary& account)
{
    draw::panel(target, rect, theme::surface, theme::border, P(12.0f));
    draw::text(target, fonts.medium(), "PERFORMANCE", 8,
               {rect.x + P(16.0f), rect.y + P(13.0f), P(140.0f), P(12.0f)}, theme::textDim);

    struct Segment
    {
        const char* label;
        std::string value;
        sf::Color color;
    };

    const Segment segments[4] = {
        {"REALIZED P/L", formatSignedMoney(account.realizedPnL),
         movementColor(account.realizedPnL, theme::textPrimary)},
        {"UNREALIZED P/L", formatSignedMoney(account.unrealizedPnL),
         movementColor(account.unrealizedPnL, theme::textPrimary)},
        {"TOTAL P/L", formatSignedMoney(account.totalPnL),
         movementColor(account.totalPnL, theme::textPrimary)},
        {"RETURN VS START", formatSignedPercent(account.returnPercent),
         movementColor(account.returnPercent, theme::textPrimary)},
    };

    const float usable = rect.width - P(32.0f);
    const float segmentWidth = usable / P(4.0f);
    for (int i = 0; i < 4; ++i)
    {
        const float x = rect.x + P(16.0f) + static_cast<float>(i) * segmentWidth;
        if (i > 0)
        {
            draw::separator(target, x - P(8.0f), rect.y + P(34.0f), P(1.0f), theme::borderSoft);
        }
        draw::textElided(target, fonts.medium(), segments[i].label, 8,
                         {x, rect.y + P(30.0f), segmentWidth - P(18.0f), P(12.0f)}, theme::textDim);
        draw::textElided(target, fonts.semibold(), segments[i].value, 14,
                         {x, rect.y + P(45.0f), segmentWidth - P(18.0f), P(18.0f)}, segments[i].color);
    }
}

void drawEmptyState(sf::RenderTarget& target, const PortfolioLayout& layout, const UiFonts& fonts,
                    const AppUiState& state)
{
    const Rect& area = layout.holdingsArea;
    draw::text(target, fonts.semibold(), "No open positions yet", 13,
               {area.x, area.centerY() - P(42.0f), area.width, P(20.0f)}, theme::textSecondary,
               draw::HAlign::Center);
    draw::text(target, fonts.regular(),
               "Buy whole shares or commodity units from the market explorer to start the paper account.", 9,
               {area.x, area.centerY() - P(20.0f), area.width, P(14.0f)}, theme::textMuted,
               draw::HAlign::Center);
    components::drawButton(target, layout.browseButton, fonts, "BROWSE MARKETS",
                           components::ButtonStyle::Primary,
                           state.hoveredControl == TicketControl::BrowseMarkets, false, 10);
}

} // namespace

void drawPortfolioPage(sf::RenderTarget& target, const PortfolioLayout& layout, const UiFonts& fonts,
                       const DashboardModel& model, const AppUiState& state)
{
    drawAccountCards(target, layout.cards, fonts, model.account);
    drawPerformancePanel(target, layout.performancePanel, fonts, model.account);

    const Rect& panel = layout.holdingsPanel;
    draw::panel(target, panel, theme::surface, theme::border, P(12.0f));

    draw::text(target, fonts.semibold(), "Holdings", 14,
               {panel.x + P(16.0f), panel.y + P(12.0f), panel.width - P(260.0f), P(18.0f)},
               theme::textPrimary);
    draw::textElided(target, fonts.regular(), "Valued at the latest historical close", 9,
                     {panel.x + P(16.0f), panel.y + P(33.0f), panel.width - P(260.0f), P(13.0f)},
                     theme::textMuted);
    draw::pill(target, fonts.medium(),
               std::to_string(model.holdings.size()) +
                   (model.holdings.size() == 1 ? " POSITION" : " POSITIONS"),
               {panel.right() - P(16.0f) - P(104.0f), panel.y + P(16.0f), P(104.0f), P(18.0f)},
               theme::accentSoft, theme::accent, 8);

    const HoldingColumns header = holdingColumnsFor(layout.holdingsColumns);
    draw::text(target, fonts.medium(), "INSTRUMENT", 8,
               {header.instrument.x, header.instrument.y, header.instrument.width,
                header.instrument.height},
               theme::textDim);
    draw::text(target, fonts.medium(), "QTY", 8,
               {header.quantity.x, header.quantity.y, header.quantity.width,
                header.quantity.height},
               theme::textDim, draw::HAlign::Right);
    draw::text(target, fonts.medium(), "AVG COST", 8,
               {header.average.x, header.average.y, header.average.width, header.average.height},
               theme::textDim, draw::HAlign::Right);
    draw::text(target, fonts.medium(), "COST BASIS", 8,
               {header.cost.x, header.cost.y, header.cost.width, header.cost.height},
               theme::textDim, draw::HAlign::Right);
    draw::text(target, fonts.medium(), "LAST", 8,
               {header.last.x, header.last.y, header.last.width, header.last.height},
               theme::textDim, draw::HAlign::Right);
    draw::text(target, fonts.medium(), "MARKET VALUE", 8,
               {header.value.x, header.value.y, header.value.width, header.value.height},
               theme::textDim, draw::HAlign::Right);
    draw::text(target, fonts.medium(), "UNREALIZED", 8,
               {header.pnl.x, header.pnl.y, header.pnl.width, header.pnl.height},
               theme::textDim, draw::HAlign::Right);

    if (model.holdings.empty())
    {
        drawEmptyState(target, layout, fonts, state);
    }
    else
    {
        const int itemCount = static_cast<int>(model.holdings.size());
        for (int visibleIndex = 0; visibleIndex < layout.visibleRows; ++visibleIndex)
        {
            const int dataIndex = state.portfolioScroll + visibleIndex;
            if (dataIndex >= itemCount)
            {
                break;
            }

            const HoldingRowModel& holding = model.holdings[static_cast<std::size_t>(dataIndex)];
            const Rect row{layout.holdingsArea.x,
                           layout.holdingsArea.y +
                               static_cast<float>(visibleIndex) * layout.rowHeight,
                           layout.holdingsArea.width - P(8.0f), layout.rowHeight};
            const HoldingColumns columns = holdingColumnsFor(row);

            if (state.hoveredPortfolioRow == visibleIndex)
            {
                draw::roundedRect(target, row, P(7.0f), theme::surfaceHover);
            }

            const float symbolWidth =
                draw::measureTextWidth(fonts.semibold(), holding.symbol, 11);
            const float maxTag =
                std::max(P(32.0f), columns.instrument.width - symbolWidth - P(8.0f));
            const float tagWidth =
                holding.sector.empty()
                    ? 0.0f
                    : std::min(sectorTagWidth(fonts.medium(), holding.sector), maxTag);
            draw::textElided(target, fonts.semibold(), holding.symbol, 11,
                             {columns.instrument.x, row.y + P(1.0f),
                              columns.instrument.width - tagWidth - P(6.0f), P(15.0f)},
                             theme::textPrimary);
            if (tagWidth > 0.0f)
            {
                drawSectorTag(target, fonts, holding.sector,
                              {columns.instrument.right() - tagWidth, row.y + P(1.0f), tagWidth,
                               P(15.0f)});
            }
            draw::textElided(target, fonts.regular(), holding.name, 8,
                             {columns.instrument.x, row.y + row.height - P(15.0f),
                              columns.instrument.width - P(8.0f), P(11.0f)},
                             theme::textMuted);

            draw::text(target, fonts.medium(), std::to_string(holding.quantity), 10,
                       {columns.quantity.x, row.y, columns.quantity.width, row.height},
                       theme::textSecondary, draw::HAlign::Right, draw::VAlign::Middle);
            draw::text(target, fonts.regular(), formatPrice(holding.averageCost), 10,
                       {columns.average.x, row.y, columns.average.width, row.height},
                       theme::textSecondary, draw::HAlign::Right, draw::VAlign::Middle);
            draw::text(target, fonts.regular(), formatMoney(holding.costBasis), 10,
                       {columns.cost.x, row.y, columns.cost.width, row.height},
                       theme::textMuted, draw::HAlign::Right, draw::VAlign::Middle);
            draw::text(target, fonts.medium(), formatPrice(holding.latestPrice), 10,
                       {columns.last.x, row.y, columns.last.width, row.height},
                       theme::textPrimary, draw::HAlign::Right, draw::VAlign::Middle);
            draw::text(target, fonts.medium(), formatMoney(holding.marketValue), 10,
                       {columns.value.x, row.y, columns.value.width, row.height},
                       theme::textPrimary, draw::HAlign::Right, draw::VAlign::Middle);
            draw::text(target, fonts.semibold(),
                       formatSignedMoney(holding.unrealizedPnL) + "  " +
                           formatSignedPercent(holding.unrealizedPercent),
                       10, {columns.pnl.x, row.y, columns.pnl.width, row.height},
                       movementColor(holding.unrealizedPnL, theme::textPrimary),
                       draw::HAlign::Right, draw::VAlign::Middle);

            if (visibleIndex > 0)
            {
                draw::separator(target, row.x + P(12.0f), row.y - P(1.0f), row.width - P(24.0f),
                                theme::borderSoft);
            }
        }

        draw::scrollbar(target, layout.holdingsArea, itemCount, layout.visibleRows,
                        state.portfolioScroll);
    }

    const Rect& footer = layout.holdingsFooter;
    sf::CircleShape dot(P(2.2f));
    dot.setOrigin({P(2.2f), P(2.2f)});
    dot.setPosition({footer.x + P(4.0f), footer.centerY()});
    dot.setFillColor(theme::warning);
    target.draw(dot);

    const std::string asOf = model.asOfDate.empty()
                                 ? std::string("snapshot date unknown")
                                 : ("snapshot " + formatDateShort(model.asOfDate));
    draw::textElided(target, fonts.regular(),
                     "Historical closes - " + asOf + " - not live quotes", 8,
                     {footer.x + P(12.0f), footer.y, footer.width - P(220.0f), footer.height},
                     theme::textDim);

    draw::text(target, fonts.regular(),
               "Market value " + formatMoney(model.account.invested) + " - cash " +
                   formatMoney(model.account.cash),
               8, {footer.right() - P(300.0f), footer.y, P(300.0f), footer.height}, theme::textDim,
               draw::HAlign::Right);
}

} // namespace screens
} // namespace ui
} // namespace marketlab

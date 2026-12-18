#include "ui/screens/HistoryPage.hpp"

#include <algorithm>
#include <string>

#include "ui/Draw.hpp"
#include "ui/Formatting.hpp"
#include "ui/SectorStyle.hpp"
#include "ui/Theme.hpp"
#include "ui/components/Button.hpp"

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


struct HistoryColumns
{
    Rect id;
    Rect date;
    Rect symbol;
    Rect side;
    Rect quantity;
    Rect price;
    Rect total;
};

HistoryColumns historyColumnsFor(const Rect& row)
{
    const float left = row.x + P(12.0f);
    const float width = row.width - P(24.0f);
    HistoryColumns columns;
    columns.id = {left, row.y, width * 0.05f, row.height};
    columns.date = {left + width * 0.06f, row.y, width * 0.15f, row.height};
    columns.symbol = {left + width * 0.22f, row.y, width * 0.21f, row.height};
    columns.side = {left + width * 0.445f, row.y, width * 0.09f, row.height};
    columns.quantity = {left + width * 0.545f, row.y, width * 0.07f, row.height};
    columns.price = {left + width * 0.635f, row.y, width * 0.15f, row.height};
    columns.total = {left + width * 0.80f, row.y, width * 0.20f, row.height};
    return columns;
}

void drawEmptyState(sf::RenderTarget& target, const HistoryLayout& layout, const UiFonts& fonts,
                    const AppUiState& state)
{
    const Rect& area = layout.rowsArea;
    draw::text(target, fonts.semibold(), "No paper trades yet", 13,
               {area.x, area.centerY() - P(42.0f), area.width, P(20.0f)}, theme::textSecondary,
               draw::HAlign::Center);
    draw::text(target, fonts.regular(),
               "Every buy and sell you confirm will be listed here, oldest first.", 9,
               {area.x, area.centerY() - P(20.0f), area.width, P(14.0f)}, theme::textMuted,
               draw::HAlign::Center);
    components::drawButton(target, layout.browseButton, fonts, "OPEN MARKETS",
                           components::ButtonStyle::Primary,
                           state.hoveredControl == TicketControl::BrowseMarkets, false, 10);
}

std::string itemCountLabel(std::size_t count)
{
    return count == 1 ? "1 trade recorded" : std::to_string(count) + " trades recorded";
}

} // namespace

void drawHistoryPage(sf::RenderTarget& target, const HistoryLayout& layout, const UiFonts& fonts,
                     const DashboardModel& model, const AppUiState& state)
{
    const Rect& panel = layout.panel;
    draw::panel(target, panel, theme::surface, theme::border, P(12.0f));

    draw::text(target, fonts.semibold(), "Transaction history", 14,
               {layout.header.x, layout.header.y, layout.header.width - P(220.0f), P(20.0f)},
               theme::textPrimary);
    draw::textElided(target, fonts.regular(), "Simulated fills only - oldest first", 9,
                     {layout.header.x, layout.header.y + P(22.0f), layout.header.width - P(220.0f),
                      P(13.0f)},
                     theme::textMuted);

    const std::string countLabel =
        std::to_string(model.trades.size()) +
        (model.trades.size() == 1 ? " TRANSACTION" : " TRANSACTIONS");
    draw::pill(target, fonts.medium(), countLabel,
               {layout.header.right() - P(132.0f), layout.header.y + P(4.0f), P(132.0f), P(18.0f)},
               theme::accentSoft, theme::accent, 8);

    const HistoryColumns header = historyColumnsFor(layout.columns);
    draw::text(target, fonts.medium(), "ID", 8,
               {header.id.x, header.id.y, header.id.width, header.id.height}, theme::textDim);
    draw::text(target, fonts.medium(), "DATE / TIME", 8,
               {header.date.x, header.date.y, header.date.width, header.date.height},
               theme::textDim);
    draw::text(target, fonts.medium(), "TICKER", 8,
               {header.symbol.x, header.symbol.y, header.symbol.width, header.symbol.height},
               theme::textDim);
    draw::text(target, fonts.medium(), "SIDE", 8,
               {header.side.x, header.side.y, header.side.width, header.side.height},
               theme::textDim);
    draw::text(target, fonts.medium(), "QTY", 8,
               {header.quantity.x, header.quantity.y, header.quantity.width,
                header.quantity.height},
               theme::textDim, draw::HAlign::Right);
    draw::text(target, fonts.medium(), "PRICE", 8,
               {header.price.x, header.price.y, header.price.width, header.price.height},
               theme::textDim, draw::HAlign::Right);
    draw::text(target, fonts.medium(), "TOTAL", 8,
               {header.total.x, header.total.y, header.total.width, header.total.height},
               theme::textDim, draw::HAlign::Right);

    if (model.trades.empty())
    {
        drawEmptyState(target, layout, fonts, state);
    }
    else
    {
        const int itemCount = static_cast<int>(model.trades.size());
        for (int visibleIndex = 0; visibleIndex < layout.visibleRows; ++visibleIndex)
        {
            const int dataIndex = state.historyScroll + visibleIndex;
            if (dataIndex >= itemCount)
            {
                break;
            }

            const TradeRowModel& trade = model.trades[static_cast<std::size_t>(dataIndex)];
            const Rect row{layout.rowsArea.x,
                           layout.rowsArea.y +
                               static_cast<float>(visibleIndex) * layout.rowHeight,
                           layout.rowsArea.width - P(8.0f), layout.rowHeight};
            const HistoryColumns columns = historyColumnsFor(row);

            if (state.hoveredHistoryRow == visibleIndex)
            {
                draw::roundedRect(target, row, P(7.0f), theme::surfaceHover);
            }

            draw::text(target, fonts.regular(), "#" + std::to_string(trade.id), 9,
                       {columns.id.x, row.y, columns.id.width, row.height}, theme::textDim,
                       draw::HAlign::Left, draw::VAlign::Middle);
            draw::textElided(target, fonts.regular(), trade.dateTime, 9,
                             {columns.date.x, row.y, columns.date.width, row.height},
                             theme::textMuted, draw::HAlign::Left, draw::VAlign::Middle);
            const float tradeSymbolWidth =
                draw::measureTextWidth(fonts.semibold(), trade.symbol, 11);
            const float maxTradeTag =
                std::max(P(30.0f), columns.symbol.width - tradeSymbolWidth - P(8.0f));
            const float tradeTagWidth =
                trade.sector.empty()
                    ? 0.0f
                    : std::min(sectorTagWidth(fonts.medium(), trade.sector), maxTradeTag);
            draw::text(target, fonts.semibold(), trade.symbol, 11,
                       {columns.symbol.x, row.y, columns.symbol.width - tradeTagWidth - P(6.0f),
                        row.height},
                       theme::textPrimary, draw::HAlign::Left, draw::VAlign::Middle);
            if (tradeTagWidth > 0.0f)
            {
                drawSectorTag(target, fonts, trade.sector,
                              {columns.symbol.right() - tradeTagWidth,
                               row.y + row.height * 0.5f - P(8.0f), tradeTagWidth, P(16.0f)});
            }

            const bool buy = trade.side == TradeSide::Buy;
            draw::pill(target, fonts.medium(), toString(trade.side),
                       {columns.side.x, row.y + row.height * 0.5f - P(9.0f), P(48.0f), P(18.0f)},
                       buy ? theme::positiveSoft : theme::negativeSoft,
                       buy ? theme::positive : theme::negative, 8);

            draw::text(target, fonts.medium(), std::to_string(trade.quantity), 10,
                       {columns.quantity.x, row.y, columns.quantity.width, row.height},
                       theme::textSecondary, draw::HAlign::Right, draw::VAlign::Middle);
            draw::text(target, fonts.medium(), formatPrice(trade.price), 10,
                       {columns.price.x, row.y, columns.price.width, row.height},
                       theme::textSecondary, draw::HAlign::Right, draw::VAlign::Middle);
            draw::text(target, fonts.semibold(), formatMoney(trade.total), 10,
                       {columns.total.x, row.y, columns.total.width, row.height},
                       theme::textPrimary, draw::HAlign::Right, draw::VAlign::Middle);

            if (visibleIndex > 0)
            {
                draw::separator(target, row.x + P(12.0f), row.y - P(1.0f), row.width - P(24.0f),
                                theme::borderSoft);
            }
        }

        draw::scrollbar(target, layout.rowsArea, itemCount, layout.visibleRows,
                        state.historyScroll);
    }

    const Rect& footer = layout.footer;
    draw::textElided(target, fonts.regular(),
                     "Execution prices use the historical snapshot closes - simulated money only",
                     8, {footer.x, footer.y, footer.width - P(170.0f), footer.height},
                     theme::textDim);
    draw::text(target, fonts.regular(),
               itemCountLabel(model.trades.size()), 8,
               {footer.right() - P(160.0f), footer.y, P(160.0f), footer.height}, theme::textDim,
               draw::HAlign::Right);
}

} // namespace screens
} // namespace ui
} // namespace marketlab

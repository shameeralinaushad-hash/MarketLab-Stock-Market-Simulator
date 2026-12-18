#include "ui/screens/MarketsPage.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "ui/Draw.hpp"
#include "ui/Formatting.hpp"
#include "ui/Movement.hpp"
#include "ui/SectorStyle.hpp"
#include "ui/Theme.hpp"
#include "ui/components/Button.hpp"
#include "ui/components/ChartPanel.hpp"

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

void drawSearchIcon(sf::RenderTarget& target, float x, float y)
{
    sf::CircleShape lens(P(5.5f));
    lens.setOrigin({P(5.5f), P(5.5f)});
    lens.setPosition({x, y});
    lens.setFillColor(sf::Color::Transparent);
    lens.setOutlineThickness(P(1.4f));
    lens.setOutlineColor(theme::textMuted);
    target.draw(lens);

    sf::RectangleShape handle({P(1.4f), P(5.0f)});
    handle.setOrigin({P(0.7f), 0.0f});
    handle.setPosition({x + P(4.0f), y + P(4.0f)});
    handle.setRotation(sf::degrees(45.0f));
    handle.setFillColor(theme::textMuted);
    target.draw(handle);
}

void drawClearIcon(sf::RenderTarget& target, const Rect& rect, bool hovered)
{
    if (hovered)
    {
        draw::roundedRect(target, rect, P(5.0f), theme::surfaceHover);
    }

    const float cx = rect.centerX();
    const float cy = rect.centerY();
    const sf::Color color = hovered ? theme::textPrimary : theme::textMuted;
    for (int i = 0; i < 2; ++i)
    {
        sf::RectangleShape line({P(10.0f), P(1.4f)});
        line.setOrigin({P(5.0f), P(0.7f)});
        line.setPosition({cx, cy});
        line.setRotation(sf::degrees(i == 0 ? 45.0f : -45.0f));
        line.setFillColor(color);
        target.draw(line);
    }
}

struct ListColumns
{
    Rect asset;
    Rect price;
    Rect change;
};

ListColumns listColumnsFor(const Rect& row)
{
    const float left = row.x + P(10.0f);
    const float width = row.width - P(20.0f);
    ListColumns columns;
    columns.asset = {left, row.y, width * 0.54f, row.height};
    columns.price = {left + width * 0.56f, row.y, width * 0.22f, row.height};
    columns.change = {left + width * 0.79f, row.y, width * 0.21f, row.height};
    return columns;
}

void drawScrollbar(sf::RenderTarget& target, const Rect& area, int itemCount, int visibleRows,
                   int scroll)
{
    draw::scrollbar(target, area, itemCount, visibleRows, scroll);
}

void drawTicketStatus(sf::RenderTarget& target, const Rect& area, const UiFonts& fonts,
                      const AppUiState& state, const TradePreview& preview)
{
    if (state.confirming)
    {
        const bool buying = state.pendingAction == TradeAction::Buy;
        const std::string lineOne =
            std::string("Confirm ") + (buying ? "BUY " : "SELL ") +
            std::to_string(state.pendingQuantity) + " " + state.selectedSymbol + " at " +
            formatPrice(preview.price) + "?";
        const std::string lineTwo =
            "Total " + formatMoney(preview.total) + "  -  cash after " +
            formatMoney(preview.cash + (buying ? -preview.total : preview.total));
        draw::textElided(target, fonts.medium(), lineOne, 10,
                         {area.x, area.y + P(1.0f), area.width, P(14.0f)}, theme::textPrimary);
        draw::textElided(target, fonts.regular(), lineTwo, 9,
                         {area.x, area.y + P(18.0f), area.width, P(13.0f)}, theme::textMuted);
        return;
    }

    if (!state.statusMessage.empty())
    {
        const sf::Color tone = state.statusTone == StatusTone::Error
                                   ? theme::negative
                                   : (state.statusTone == StatusTone::Success ? theme::positive
                                                                             : theme::textSecondary);
        draw::textElided(target, fonts.medium(), state.statusMessage, 9,
                         {area.x, area.y + P(1.0f), area.width, P(14.0f)}, tone);
        if (!state.statusDetail.empty())
        {
            draw::textElided(target, fonts.regular(), state.statusDetail, 8,
                             {area.x, area.y + P(18.0f), area.width, P(13.0f)}, theme::textMuted);
        }
        return;
    }

    if (!preview.problem.empty())
    {
        draw::textElided(target, fonts.regular(), preview.problem, 9, area, theme::textMuted,
                         draw::HAlign::Left, draw::VAlign::Middle);
        return;
    }

    draw::textElided(target, fonts.regular(),
                     "Review the quantity, then choose BUY or SELL. "
                     "A confirmation step follows.",
                     9, area, theme::textDim, draw::HAlign::Left, draw::VAlign::Middle);
}

} // namespace

void drawMarketsPage(sf::RenderTarget& target, const MarketsLayout& layout, const UiFonts& fonts,
                     const DashboardModel& model, const AppUiState& state,
                     const std::vector<MarketRowModel>& rows, const TradePreview& preview)
{
    // --- Instrument list ---------------------------------------------------
    const Rect& list = layout.listPanel;
    draw::panel(target, list, theme::surface, theme::border, P(12.0f));

    draw::text(target, fonts.semibold(), "Market explorer", 14,
               {list.x + P(16.0f), list.y + P(14.0f), list.width - P(140.0f), P(20.0f)},
               theme::textPrimary);
    draw::textElided(target, fonts.regular(), "Search by ticker or company name", 9,
                     {list.x + P(16.0f), list.y + P(34.0f), list.width - P(140.0f), P(13.0f)},
                     theme::textMuted);
    draw::pill(target, fonts.medium(), "HISTORICAL",
               {list.right() - P(16.0f) - P(84.0f), list.y + P(16.0f), P(84.0f), P(18.0f)},
               theme::warningSoft, theme::warning, 8);

    // Search field.
    draw::roundedRect(target, {layout.search.x - P(1.0f), layout.search.y - P(1.0f),
                               layout.search.width + P(2.0f), layout.search.height + P(2.0f)},
                      P(10.0f),
                      state.searchFocused ? theme::accent : theme::borderSoft);
    draw::roundedRect(target, layout.search, P(9.0f), theme::surfaceRaised);
    drawSearchIcon(target, layout.search.x + P(16.0f), layout.search.centerY());

    const bool hasQuery = !state.marketQuery.empty();
    draw::textElided(target, fonts.regular(), hasQuery ? state.marketQuery : "Search ticker or company",
                     10,
                     {layout.search.x + P(30.0f), layout.search.y,
                      layout.search.width - P(66.0f), layout.search.height},
                     hasQuery ? theme::textSecondary : theme::textDim, draw::HAlign::Left,
                     draw::VAlign::Middle);

    if (hasQuery)
    {
        drawClearIcon(target, layout.searchClear,
                      state.hoveredControl == TicketControl::SearchClear);
    }

    if (state.searchFocused)
    {
        const float shownWidth =
            hasQuery ? draw::measureTextWidth(fonts.regular(), state.marketQuery, 10) : 0.0f;
        sf::RectangleShape caret({P(1.4f), P(15.0f)});
        caret.setPosition({layout.search.x + P(30.0f) +
                               std::min(shownWidth, layout.search.width - P(70.0f)) + P(2.0f),
                           layout.search.centerY() - P(7.5f)});
        caret.setFillColor(theme::accent);
        target.draw(caret);
    }

    // Sort control.
    for (int i = 0; i < kSortButtonCount; ++i)
    {
        const MarketSort sort = static_cast<MarketSort>(i);
        components::drawButton(target, layout.sortButtons[i], fonts, marketSortLabel(sort),
                               state.marketSort == sort ? components::ButtonStyle::Primary
                                                        : components::ButtonStyle::Neutral,
                               state.hoveredSortButton == i, false, 8);
    }

    // List column labels.
    const ListColumns header = listColumnsFor(layout.listHeader);
    draw::text(target, fonts.medium(), "INSTRUMENT", 8,
               {header.asset.x, header.asset.y, header.asset.width, header.asset.height},
               theme::textDim);
    draw::text(target, fonts.medium(), "LAST", 8,
               {header.price.x, header.price.y, header.price.width, header.price.height},
               theme::textDim, draw::HAlign::Right);
    draw::text(target, fonts.medium(), "CHG %", 8,
               {header.change.x, header.change.y, header.change.width, header.change.height},
               theme::textDim, draw::HAlign::Right);

    const int itemCount = static_cast<int>(rows.size());
    for (int visibleIndex = 0; visibleIndex < layout.visibleRows; ++visibleIndex)
    {
        const int dataIndex = state.marketScroll + visibleIndex;
        if (dataIndex >= itemCount)
        {
            break;
        }

        const MarketRowModel& row = rows[static_cast<std::size_t>(dataIndex)];
        const Rect rowRect{layout.listArea.x, layout.listArea.y +
                                                 static_cast<float>(visibleIndex) *
                                                     layout.rowHeight,
                           layout.listArea.width - P(8.0f), layout.rowHeight};
        const ListColumns columns = listColumnsFor(rowRect);
        const bool selected = row.symbol == state.selectedSymbol;

        if (selected)
        {
            draw::roundedRect(target, rowRect, P(8.0f), theme::accentSoft);
            draw::roundedRect(target,
                              {rowRect.x, rowRect.y + rowRect.height * 0.5f - P(8.0f), P(2.5f),
                               std::min(P(16.0f), rowRect.height - P(8.0f))},
                              P(1.25f), theme::accent);
        }
        else if (state.hoveredInstrument == visibleIndex)
        {
            draw::roundedRect(target, rowRect, P(8.0f), theme::surfaceHover);
        }

        // Every instrument carries its proper sector name (stocks: Technology,
        // Financials, ...; commodities: Commodities; indices: Index).
        const std::string sector = sectorLabelFor(row);
        const float symbolWidth = draw::measureTextWidth(fonts.semibold(), row.symbol, 11);
        const float preferredTag = sectorTagWidth(fonts.medium(), sector);
        const float maxTag =
            std::max(P(34.0f), columns.asset.width - symbolWidth - P(8.0f));
        const float tagWidth = sector.empty() ? 0.0f : std::min(preferredTag, maxTag);

        draw::textElided(target, fonts.semibold(), row.symbol, 11,
                         {columns.asset.x, rowRect.y + P(3.0f),
                          columns.asset.width - tagWidth - P(6.0f), P(15.0f)},
                         theme::textPrimary);
        draw::textElided(target, fonts.regular(), row.name, 9,
                         {columns.asset.x, rowRect.y + rowRect.height - P(17.0f),
                          columns.asset.width - P(4.0f), P(12.0f)},
                         theme::textMuted);

        if (tagWidth > 0.0f)
        {
            drawSectorTag(target, fonts, sector,
                          {columns.asset.right() - tagWidth, rowRect.y + P(3.0f), tagWidth,
                           P(16.0f)});
        }

        if (row.available)
        {
            draw::text(target, fonts.medium(), formatPrice(row.latest), 10,
                       {columns.price.x, rowRect.y + P(3.0f), columns.price.width, P(15.0f)},
                       theme::textPrimary, draw::HAlign::Right);
            draw::text(target, fonts.medium(), formatSignedPercent(row.changePercent), 9,
                       {columns.change.x, rowRect.y + rowRect.height - P(17.0f),
                        columns.change.width, P(12.0f)},
                       movementColor(row.change), draw::HAlign::Right);
        }
        else
        {
            draw::text(target, fonts.regular(), "No data", 9, columns.price, theme::textDim,
                       draw::HAlign::Right, draw::VAlign::Middle);
        }

        if (visibleIndex > 0)
        {
            draw::separator(target, rowRect.x + P(10.0f), rowRect.y - P(1.0f),
                            rowRect.width - P(20.0f), theme::borderSoft);
        }
    }

    if (itemCount == 0)
    {
        // Empty search results deserve an explanation, not a blank panel.
        const float centerY = layout.listArea.centerY();
        draw::text(target, fonts.semibold(), "No instruments match this search", 11,
                   {layout.listArea.x, centerY - P(16.0f), layout.listArea.width, P(16.0f)},
                   theme::textSecondary, draw::HAlign::Center);
        draw::text(target, fonts.regular(),
                   "Try a ticker such as AAPL or a company name like Apple.", 9,
                   {layout.listArea.x, centerY + P(4.0f), layout.listArea.width, P(14.0f)},
                   theme::textMuted, draw::HAlign::Center);
    }

    drawScrollbar(target, layout.listArea, itemCount, layout.visibleRows, state.marketScroll);

    // List footer.
    const Rect& footer = layout.listFooter;
    sf::CircleShape dot(P(2.2f));
    dot.setOrigin({P(2.2f), P(2.2f)});
    dot.setPosition({footer.x + P(4.0f), footer.centerY()});
    dot.setFillColor(theme::warning);
    target.draw(dot);

    const std::string asOf = model.asOfDate.empty() ? "snapshot date unknown"
                                                    : ("snapshot " + formatDateShort(model.asOfDate));
    draw::textElided(target, fonts.regular(),
                     "Historical closes - " + asOf + " - not live quotes", 8,
                     {footer.x + P(12.0f), footer.y, footer.width - P(150.0f), footer.height},
                     theme::textDim);

    std::string shown;
    if (itemCount == 0)
    {
        shown = "0 instruments";
    }
    else if (itemCount <= layout.visibleRows)
    {
        shown = std::to_string(itemCount) + (itemCount == 1 ? " instrument" : " instruments");
    }
    else
    {
        shown = "Scroll - " + std::to_string(itemCount) + " instruments";
    }
    draw::text(target, fonts.regular(), shown, 8,
               {footer.right() - P(146.0f), footer.y, P(146.0f), footer.height}, theme::textDim,
               draw::HAlign::Right);

    // --- Chart -------------------------------------------------------------
    components::drawChartPanel(target, layout.chartPanel, fonts, model.chart);

    // --- Trade ticket ------------------------------------------------------
    const Rect& ticket = layout.ticketPanel;
    draw::panel(target, ticket, theme::surface, theme::border, P(12.0f));

    const MarketRowModel* selected = nullptr;
    for (const MarketRowModel& row : model.allRows)
    {
        if (row.symbol == state.selectedSymbol)
        {
            selected = &row;
            break;
        }
    }

    // Commodities trade in whole units; equities trade in shares.
    const std::string unitNoun = preview.commodity ? "unit" : "share";

    draw::textElided(target, fonts.semibold(),
                     selected != nullptr ? selected->symbol : state.selectedSymbol, 15,
                     {ticket.x + P(16.0f), ticket.y + P(12.0f), ticket.width - P(140.0f),
                      P(18.0f)},
                     theme::textPrimary);
    const std::string selectedSector =
        selected != nullptr ? sectorLabelFor(*selected) : std::string();
    const float ticketTagWidth =
        std::min(sectorTagWidth(fonts.medium(), selectedSector),
                 std::max(P(36.0f), ticket.width * 0.36f));
    draw::textElided(target, fonts.regular(),
                     selected != nullptr ? selected->name : "Unknown instrument", 9,
                     {ticket.x + P(16.0f), ticket.y + P(32.0f),
                      ticket.width - P(32.0f) - ticketTagWidth - P(6.0f), P(13.0f)},
                     theme::textMuted);
    if (ticketTagWidth > 0.0f)
    {
        drawSectorTag(target, fonts, selectedSector,
                      {ticket.right() - P(16.0f) - ticketTagWidth, ticket.y + P(31.0f),
                       ticketTagWidth, P(16.0f)});
    }

    if (selected != nullptr && !selected->tradable)
    {
        draw::pill(target, fonts.medium(), "DISPLAY ONLY",
                   {ticket.right() - P(16.0f) - P(88.0f), ticket.y + P(15.0f), P(88.0f),
                    P(18.0f)},
                   theme::warningSoft, theme::warning, 8);
    }
    else
    {
        draw::pill(target, fonts.medium(), "PAPER TRADE",
                   {ticket.right() - P(16.0f) - P(84.0f), ticket.y + P(15.0f), P(84.0f),
                    P(18.0f)},
                   theme::accentSoft, theme::accent, 8);
    }

    draw::separator(target, ticket.x + P(16.0f), ticket.y + P(52.0f), ticket.width - P(32.0f));

    draw::text(target, fonts.medium(), "LATEST HISTORICAL CLOSE", 8,
               {ticket.x + P(16.0f), ticket.y + P(62.0f), ticket.width - P(150.0f), P(12.0f)},
               theme::textDim);
    draw::text(target, fonts.semibold(), formatPrice(preview.price), 17,
               {ticket.x + P(16.0f), ticket.y + P(76.0f), ticket.width - P(150.0f), P(22.0f)},
               theme::textPrimary);
    draw::text(target, fonts.regular(),
               model.asOfDate.empty() ? "As of unknown" : ("As of " + formatDateShort(model.asOfDate)),
               8, {ticket.right() - P(130.0f), ticket.y + P(81.0f), P(114.0f), P(12.0f)},
               theme::textDim, draw::HAlign::Right);

    draw::text(target, fonts.medium(), "QUANTITY", 8,
               {ticket.x + P(16.0f), ticket.y + P(104.0f), P(100.0f), P(12.0f)}, theme::textDim);
    draw::text(target, fonts.regular(),
               "Holding: " + std::to_string(preview.heldQuantity) + " " + unitNoun +
                   (preview.heldQuantity == 1 ? "" : "s"),
               9, {ticket.x + P(120.0f), ticket.y + P(103.0f), ticket.width - P(136.0f),
                   P(14.0f)},
               theme::textMuted, draw::HAlign::Right);

    draw::roundedRect(target, {layout.quantityBox.x - P(1.0f), layout.quantityBox.y - P(1.0f),
                               layout.quantityBox.width + P(2.0f),
                               layout.quantityBox.height + P(2.0f)},
                      P(9.0f), state.quantityFocused ? theme::accent : theme::border);
    draw::roundedRect(target, layout.quantityBox, P(8.0f), theme::surfaceRaised);
    const std::string quantityText =
        state.quantityText.empty() ? ("Enter " + unitNoun + "s") : state.quantityText;
    draw::text(target, fonts.medium(), quantityText, 12,
               {layout.quantityBox.x + P(10.0f), layout.quantityBox.y,
                layout.quantityBox.width - P(20.0f), layout.quantityBox.height},
               state.quantityText.empty() ? theme::textDim : theme::textPrimary);
    if (state.quantityFocused)
    {
        const float width = state.quantityText.empty()
                                ? 0.0f
                                : draw::measureTextWidth(fonts.medium(), state.quantityText, 12);
        sf::RectangleShape caret({P(1.4f), P(16.0f)});
        caret.setPosition({layout.quantityBox.x + P(10.0f) + width + P(2.0f),
                           layout.quantityBox.centerY() - P(8.0f)});
        caret.setFillColor(theme::accent);
        target.draw(caret);
    }

    components::drawButton(target, layout.quantityMinus, fonts, "-",
                           components::ButtonStyle::Neutral,
                           state.hoveredControl == TicketControl::QuantityMinus, false, 16);
    components::drawButton(target, layout.quantityPlus, fonts, "+",
                           components::ButtonStyle::Neutral,
                           state.hoveredControl == TicketControl::QuantityPlus, false, 16);

    // Totals.
    const float labelX = ticket.x + P(16.0f);
    const float valueRight = ticket.right() - P(16.0f);
    draw::text(target, fonts.regular(), "Estimated total", 9,
               {labelX, ticket.y + P(160.0f), ticket.width - P(100.0f), P(14.0f)},
               theme::textMuted);
    draw::text(target, fonts.semibold(), formatMoney(preview.total), 11,
               {valueRight - P(160.0f), ticket.y + P(159.0f), P(160.0f), P(15.0f)},
               theme::textPrimary, draw::HAlign::Right);

    draw::text(target, fonts.regular(), "Available cash", 9,
               {labelX, ticket.y + P(180.0f), ticket.width - P(100.0f), P(14.0f)},
               theme::textMuted);
    draw::text(target, fonts.medium(), formatMoney(model.account.cash), 10,
               {valueRight - P(160.0f), ticket.y + P(180.0f), P(160.0f), P(14.0f)},
               theme::textSecondary, draw::HAlign::Right);

    draw::text(target, fonts.regular(), "Current holding", 9,
               {labelX, ticket.y + P(200.0f), ticket.width - P(100.0f), P(14.0f)},
               theme::textMuted);
    draw::text(target, fonts.medium(),
               std::to_string(preview.heldQuantity) + " " + unitNoun +
                   (preview.heldQuantity == 1 ? "" : "s"),
               10, {valueRight - P(160.0f), ticket.y + P(200.0f), P(160.0f), P(14.0f)},
               theme::textSecondary, draw::HAlign::Right);

    // Actions.
    if (state.confirming)
    {
        components::drawButton(target, layout.confirmButton, fonts,
                               state.pendingAction == TradeAction::Buy ? "CONFIRM BUY" : "CONFIRM SELL",
                               state.pendingAction == TradeAction::Buy
                                   ? components::ButtonStyle::Positive
                                   : components::ButtonStyle::Negative,
                               state.hoveredControl == TicketControl::Confirm, false, 10);
        components::drawButton(target, layout.cancelButton, fonts, "CANCEL",
                               components::ButtonStyle::Ghost,
                               state.hoveredControl == TicketControl::Cancel, false, 10);
    }
    else
    {
        components::drawButton(target, layout.buyButton, fonts, "BUY",
                               components::ButtonStyle::Positive,
                               state.hoveredControl == TicketControl::Buy, false, 11);
        components::drawButton(target, layout.sellButton, fonts, "SELL",
                               components::ButtonStyle::Negative,
                               state.hoveredControl == TicketControl::Sell, false, 11);
    }

    drawTicketStatus(target, layout.messageArea, fonts, state, preview);
}

} // namespace screens
} // namespace ui
} // namespace marketlab

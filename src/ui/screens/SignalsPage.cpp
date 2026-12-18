#include "ui/screens/SignalsPage.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "ui/Draw.hpp"
#include "ui/Formatting.hpp"
#include "ui/Movement.hpp"
#include "ui/SectorStyle.hpp"
#include "ui/SignalStyle.hpp"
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

struct ListColumns
{
    Rect asset;
    Rect last;
    Rect sma5;
    Rect sma20;
    Rect signal;
};

ListColumns listColumnsFor(const Rect& row)
{
    const float left = row.x + P(10.0f);
    const float width = row.width - P(20.0f);

    ListColumns columns;
    columns.asset = {left, row.y, width * 0.34f, row.height};
    columns.last = {left + width * 0.35f, row.y, width * 0.14f, row.height};
    columns.sma5 = {left + width * 0.50f, row.y, width * 0.12f, row.height};
    columns.sma20 = {left + width * 0.63f, row.y, width * 0.12f, row.height};
    columns.signal = {left + width * 0.78f, row.y, width * 0.22f, row.height};
    return columns;
}

void drawTabs(sf::RenderTarget& target, const SignalsLayout& layout, const UiFonts& fonts,
              const AppUiState& state)
{
    for (int i = 0; i < kSignalFilterCount; ++i)
    {
        const SignalFilter filter = static_cast<SignalFilter>(i);
        const bool active = state.signalFilter == filter;
        components::drawButton(target, layout.tabs[i], fonts, signalFilterLabel(filter),
                               active ? components::ButtonStyle::Primary
                                      : components::ButtonStyle::Neutral,
                               state.hoveredSignalTab == i, false, 8);
    }
}

void drawList(sf::RenderTarget& target, const SignalsLayout& layout, const UiFonts& fonts,
              const DashboardModel& model, const AppUiState& state,
              const std::vector<SignalRowModel>& rows)
{
    const ListColumns header = listColumnsFor(layout.listHeader);
    draw::text(target, fonts.medium(), "ASSET", 8,
               {header.asset.x, header.asset.y, header.asset.width, header.asset.height},
               theme::textDim);
    draw::text(target, fonts.medium(), "LAST", 8,
               {header.last.x, header.last.y, header.last.width, header.last.height},
               theme::textDim, draw::HAlign::Right);
    draw::text(target, fonts.medium(), "SMA5", 8,
               {header.sma5.x, header.sma5.y, header.sma5.width, header.sma5.height},
               theme::textDim, draw::HAlign::Right);
    draw::text(target, fonts.medium(), "SMA20", 8,
               {header.sma20.x, header.sma20.y, header.sma20.width, header.sma20.height},
               theme::textDim, draw::HAlign::Right);
    draw::text(target, fonts.medium(), "SIGNAL", 8,
               {header.signal.x, header.signal.y, header.signal.width, header.signal.height},
               theme::textDim, draw::HAlign::Right);

    const int itemCount = static_cast<int>(rows.size());
    if (itemCount == 0)
    {
        const float centerY = layout.listArea.centerY();
        const std::string heading =
            model.signalRows.empty()
                ? "No signal data loaded"
                : std::string("No ") + signalFilterLabel(state.signalFilter) + " signals right now";
        draw::text(target, fonts.semibold(), heading, 11,
                   {layout.listArea.x, centerY - P(18.0f), layout.listArea.width, P(16.0f)},
                   theme::textSecondary, draw::HAlign::Center);
        draw::text(target, fonts.regular(),
                   model.signalRows.empty() ? "Check data/market and refresh."
                                            : "Switch the filter to ALL to see every asset.",
                   9, {layout.listArea.x, centerY + P(2.0f), layout.listArea.width, P(14.0f)},
                   theme::textMuted, draw::HAlign::Center);
        return;
    }

    for (int visibleIndex = 0; visibleIndex < layout.visibleRows; ++visibleIndex)
    {
        const int dataIndex = state.signalScroll + visibleIndex;
        if (dataIndex >= itemCount)
        {
            break;
        }

        const SignalRowModel& row = rows[static_cast<std::size_t>(dataIndex)];
        const Rect rowRect{layout.listArea.x,
                           layout.listArea.y +
                               static_cast<float>(visibleIndex) * layout.rowHeight,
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
        else if (state.hoveredSignalRow == visibleIndex)
        {
            draw::roundedRect(target, rowRect, P(8.0f), theme::surfaceHover);
        }

        draw::textElided(target, fonts.semibold(), row.symbol, 11,
                         {columns.asset.x, rowRect.y + P(3.0f), columns.asset.width, P(15.0f)},
                         theme::textPrimary);
        draw::textElided(target, fonts.regular(), row.name, 9,
                         {columns.asset.x, rowRect.y + rowRect.height - P(17.0f),
                          columns.asset.width - P(4.0f), P(12.0f)},
                         theme::textMuted);

        if (row.available)
        {
            draw::text(target, fonts.medium(), formatPrice(row.latest), 10,
                       {columns.last.x, rowRect.y + P(3.0f), columns.last.width, P(15.0f)},
                       theme::textPrimary, draw::HAlign::Right);
            draw::text(target, fonts.medium(), formatSignedPercent(row.changePercent), 9,
                       {columns.last.x + columns.last.width * 0.20f,
                        rowRect.y + rowRect.height - P(17.0f), columns.last.width * 0.80f,
                        P(12.0f)},
                       movementColor(row.change), draw::HAlign::Right);

            draw::text(target, fonts.regular(), formatPrice(row.signal.sma5), 9,
                       {columns.sma5.x, rowRect.y, columns.sma5.width, rowRect.height},
                       theme::textSecondary, draw::HAlign::Right, draw::VAlign::Middle);
            draw::text(target, fonts.regular(), formatPrice(row.signal.sma20), 9,
                       {columns.sma20.x, rowRect.y, columns.sma20.width, rowRect.height},
                       theme::textSecondary, draw::HAlign::Right, draw::VAlign::Middle);

            const float badgeWidth = P(58.0f);
            const float badgeHeight = P(20.0f);
            const Rect badge{columns.signal.right() - badgeWidth,
                             rowRect.centerY() - badgeHeight * 0.5f, badgeWidth, badgeHeight};
            drawSignalBadge(target, fonts, row.signal.type, badge, 8);
        }
        else
        {
            draw::text(target, fonts.regular(), "No data", 9,
                       {columns.last.x, rowRect.y, columns.last.width, rowRect.height},
                       theme::textDim, draw::HAlign::Right, draw::VAlign::Middle);
            draw::text(target, fonts.regular(), "n/a", 9,
                       {columns.signal.x, rowRect.y, columns.signal.width, rowRect.height},
                       theme::textDim, draw::HAlign::Right, draw::VAlign::Middle);
        }

        if (visibleIndex > 0)
        {
            draw::separator(target, rowRect.x + P(10.0f), rowRect.y - P(1.0f),
                            rowRect.width - P(20.0f), theme::borderSoft);
        }
    }

    draw::scrollbar(target, layout.listArea, itemCount, layout.visibleRows, state.signalScroll);

    const Rect& footer = layout.listFooter;
    draw::textElided(target, fonts.regular(), "Decision-tree signal on historical closes - not a forecast",
                     8, {footer.x, footer.y, footer.width - P(212.0f), footer.height},
                     theme::textDim);
    const std::string counts = std::to_string(model.signalRows.size()) + " assets - " +
                               std::to_string(model.buySignalCount) + " BUY / " +
                               std::to_string(model.holdSignalCount) + " HOLD / " +
                               std::to_string(model.sellSignalCount) + " SELL";
    draw::textElided(target, fonts.regular(), counts, 8,
                     {footer.right() - P(208.0f), footer.y, P(208.0f), footer.height},
                     theme::textDim, draw::HAlign::Right);
}

void drawSidePanel(sf::RenderTarget& target, const SignalsLayout& layout, const UiFonts& fonts,
                   const DashboardModel& model, const AppUiState& state)
{
    const Rect& side = layout.sidePanel;
    draw::panel(target, side, theme::surface, theme::border, P(12.0f));

    draw::roundedRect(target, {side.x + P(16.0f), side.y + P(18.0f), P(3.0f), P(16.0f)},
                      P(1.5f), theme::accent);
    draw::text(target, fonts.medium(), "SELECTED ASSET", 8,
               {side.x + P(28.0f), side.y + P(14.0f), side.width - P(44.0f), P(12.0f)},
               theme::textDim);
    draw::separator(target, side.x + P(16.0f), side.y + P(42.0f), side.width - P(32.0f));

    const SignalRowModel* selected = nullptr;
    for (const SignalRowModel& row : model.signalRows)
    {
        if (row.symbol == state.selectedSymbol)
        {
            selected = &row;
            break;
        }
    }

    if (selected == nullptr)
    {
        draw::text(target, fonts.regular(), "No signal data available for the selected asset.", 9,
                   {side.x + P(16.0f), side.y + P(58.0f), side.width - P(32.0f), P(14.0f)},
                   theme::textDim);
        return;
    }

    const SignalRowModel& row = *selected;
    const float contentX = side.x + P(16.0f);
    const float contentWidth = side.width - P(32.0f);

    // --- Instrument heading ------------------------------------------------
    const float tagWidth =
        std::min(sectorTagWidth(fonts.medium(), row.sector), std::max(P(40.0f), side.width * 0.44f));
    draw::textElided(target, fonts.semibold(), row.symbol, 16,
                     {contentX, side.y + P(50.0f), contentWidth - tagWidth - P(8.0f), P(22.0f)},
                     theme::textPrimary);
    if (!row.sector.empty())
    {
        const Rect tag{side.right() - P(16.0f) - tagWidth, side.y + P(53.0f), tagWidth, P(17.0f)};
        drawSectorTag(target, fonts, row.sector, tag);
    }
    draw::textElided(target, fonts.regular(), row.name, 9,
                     {contentX, side.y + P(74.0f), contentWidth, P(14.0f)}, theme::textMuted);
    if (!row.tradable)
    {
        draw::text(target, fonts.medium(), "DISPLAY ONLY", 7,
                   {contentX, side.y + P(88.0f), contentWidth, P(10.0f)}, theme::warning);
    }

    // --- Verdict card ------------------------------------------------------
    const Rect hero{contentX, side.y + P(96.0f), contentWidth, P(68.0f)};
    const bool hasSignal = row.available && !row.signal.explanation.empty();
    draw::roundedRect(target, hero, P(10.0f),
                      hasSignal ? signalFill(row.signal.type) : theme::surfaceRaised);
    draw::text(target, fonts.medium(), "DECISION-TREE SIGNAL", 8,
               {hero.x + P(12.0f), hero.y + P(8.0f), hero.width - P(24.0f), P(11.0f)},
               theme::textMuted);
    if (hasSignal)
    {
        draw::text(target, fonts.semibold(), toString(row.signal.type), 18,
                   {hero.x + P(12.0f), hero.y + P(23.0f), hero.width - P(24.0f), P(25.0f)},
                   signalColor(row.signal.type));
        draw::textElided(target, fonts.medium(), row.trendLabel, 9,
                         {hero.x + P(12.0f), hero.y + P(51.0f), hero.width - P(24.0f), P(12.0f)},
                         theme::textMuted);
    }
    else
    {
        draw::text(target, fonts.semibold(), "NO DATA", 14,
                   {hero.x + P(12.0f), hero.y + P(24.0f), hero.width - P(24.0f), P(22.0f)},
                   theme::textDim);
    }

    // --- Indicator readout -------------------------------------------------
    draw::text(target, fonts.medium(), "INDICATORS", 8,
               {contentX, side.y + P(174.0f), contentWidth, P(11.0f)}, theme::textDim);

    const auto indicatorRow = [&](float offset, const std::string& label, const std::string& value,
                                  sf::Color valueColor, const UiFonts& uiFonts) {
        const float y = side.y + P(offset);
        draw::text(target, uiFonts.regular(), label, 9, {contentX, y, contentWidth * 0.52f, P(14.0f)},
                   theme::textMuted);
        draw::textElided(target, uiFonts.medium(), value, 10,
                         {contentX + contentWidth * 0.46f, y, contentWidth * 0.54f, P(14.0f)},
                         valueColor, draw::HAlign::Right);
    };

    if (row.available)
    {
        indicatorRow(190.0f, "Latest close", formatPrice(row.latest), theme::textPrimary, fonts);
        indicatorRow(208.0f, "Session change", formatSignedPercent(row.changePercent),
                     movementColor(row.change), fonts);
        indicatorRow(226.0f, "SMA5", formatPrice(row.signal.sma5), theme::textSecondary, fonts);
        indicatorRow(244.0f, "SMA20", formatPrice(row.signal.sma20), theme::textSecondary, fonts);
        indicatorRow(262.0f, "Observations", std::to_string(row.observations) + " closes",
                     theme::textSecondary, fonts);
    }
    else
    {
        draw::text(target, fonts.regular(), "No historical closes are loaded for this asset.", 9,
                   {contentX, side.y + P(190.0f), contentWidth, P(14.0f)}, theme::textMuted);
    }

    // --- Explanation -------------------------------------------------------
    const float explainTop = side.y + P(288.0f);
    draw::separator(target, contentX, explainTop, contentWidth);
    draw::text(target, fonts.medium(), "WHY THIS SIGNAL", 8,
               {contentX, explainTop + P(10.0f), contentWidth, P(11.0f)}, theme::textDim);

    const std::string explanation =
        row.signal.explanation.empty() ? "Signal unavailable for this asset." : row.signal.explanation;
    const std::vector<std::string> lines =
        draw::wrapText(fonts.regular(), explanation, 9, contentWidth, 5);
    const float textTop = explainTop + P(26.0f);
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        draw::textElided(target, fonts.regular(), lines[i], 9,
                         {contentX, textTop + static_cast<float>(i) * P(13.0f), contentWidth,
                          P(13.0f)},
                         theme::textMuted);
    }

    // --- Decision path -----------------------------------------------------
    const float pathTop = textTop + static_cast<float>(lines.size()) * P(13.0f) + P(8.0f);
    draw::separator(target, contentX, pathTop, contentWidth);
    draw::text(target, fonts.medium(), "DECISION PATH", 8,
               {contentX, pathTop + P(10.0f), contentWidth, P(11.0f)}, theme::textDim);

    const float stepsTop = pathTop + P(26.0f);
    if (row.signal.steps.empty())
    {
        draw::text(target, fonts.regular(), "No decision path recorded.", 9,
                   {contentX, stepsTop, contentWidth, P(14.0f)}, theme::textDim);
    }
    else
    {
        for (std::size_t i = 0; i < row.signal.steps.size(); ++i)
        {
            const std::string& step = row.signal.steps[i];
            const bool leaf = step.rfind("Leaf -> ", 0) == 0;
            const float y = stepsTop + static_cast<float>(i) * P(16.0f);

            sf::CircleShape dot(leaf ? P(2.8f) : P(2.0f));
            dot.setOrigin({leaf ? P(2.8f) : P(2.0f), leaf ? P(2.8f) : P(2.0f)});
            dot.setPosition({contentX + P(4.0f), y + P(7.0f)});
            dot.setFillColor(leaf ? signalColor(row.signal.type) : theme::accent);
            target.draw(dot);

            draw::textElided(target, leaf ? fonts.medium() : fonts.regular(), step, 9,
                             {contentX + P(14.0f), y, contentWidth - P(14.0f), P(14.0f)},
                             leaf ? signalColor(row.signal.type) : theme::textSecondary);
        }
    }

    // --- Actions and honesty note -----------------------------------------
    components::drawButton(target, layout.openButton, fonts, "OPEN IN MARKETS",
                           components::ButtonStyle::Neutral,
                           state.hoveredControl == TicketControl::BrowseMarkets, false, 9);

    draw::textElided(target, fonts.regular(), "Historic trend rule, not a forecast.", 8,
                     {contentX, side.bottom() - P(35.0f), contentWidth, P(11.0f)},
                     theme::textDim);
    draw::textElided(target, fonts.regular(), "SMA5 vs SMA20 decides BUY / HOLD / SELL.", 8,
                     {contentX, side.bottom() - P(21.0f), contentWidth, P(11.0f)},
                     theme::textDim);
}

} // namespace

void drawSignalsPage(sf::RenderTarget& target, const SignalsLayout& layout, const UiFonts& fonts,
                     const DashboardModel& model, const AppUiState& state,
                     const std::vector<SignalRowModel>& rows)
{
    const Rect& panel = layout.panel;
    draw::panel(target, panel, theme::surface, theme::border, P(12.0f));

    draw::text(target, fonts.semibold(), "Signal board", 14,
               {panel.x + P(16.0f), panel.y + P(13.0f), panel.width - P(280.0f), P(20.0f)},
               theme::textPrimary);
    draw::textElided(target, fonts.regular(),
                     "Decision-tree BUY / HOLD / SELL for every asset in the snapshot", 9,
                     {panel.x + P(16.0f), panel.y + P(34.0f), panel.width - P(280.0f), P(13.0f)},
                     theme::textMuted);

    drawTabs(target, layout, fonts, state);
    drawList(target, layout, fonts, model, state, rows);
    drawSidePanel(target, layout, fonts, model, state);
}

} // namespace screens
} // namespace ui
} // namespace marketlab

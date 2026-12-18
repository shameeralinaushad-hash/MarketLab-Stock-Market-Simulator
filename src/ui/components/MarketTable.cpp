#include "ui/components/MarketTable.hpp"

#include <algorithm>
#include <string>

#include "ui/Draw.hpp"
#include "ui/Formatting.hpp"
#include "ui/Movement.hpp"
#include "ui/SectorStyle.hpp"
#include "ui/Theme.hpp"

namespace marketlab
{
namespace ui
{
namespace components
{

namespace
{

/// Design-unit spacing to physical pixels for the current DPI density.
float P(float designUnits)
{
    return draw::pixel(designUnits);
}


/// Column rectangles shared by the table header and the data rows.
struct RowColumns
{
    Rect asset;
    Rect spark;
    Rect price;
    Rect change;
};

RowColumns columnsFor(const Rect& row)
{
    const float left = row.x + P(10.0f);
    const float width = row.width - P(20.0f);

    RowColumns columns;
    columns.asset = {left, row.y, width * 0.50f, row.height};
    columns.spark = {left + width * 0.505f, row.y, width * 0.095f, row.height};
    columns.price = {left + width * 0.61f, row.y, width * 0.18f, row.height};
    columns.change = {left + width * 0.80f, row.y, width * 0.20f, row.height};
    return columns;
}

} // namespace

void drawMarketTable(sf::RenderTarget& target, const DashboardLayout& layout,
                     const UiFonts& fonts, const DashboardModel& model, int hoveredRow)
{
    draw::panel(target, layout.marketPanel, theme::surface, theme::border, P(12.0f));

    const Rect& panel = layout.marketPanel;

    // --- Panel header ------------------------------------------------------
    draw::text(target, fonts.semibold(), "Market overview", 14,
               {panel.x + P(16.0f), panel.y + P(14.0f), panel.width - P(130.0f), P(20.0f)},
               theme::textPrimary);
    draw::textElided(target, fonts.regular(), "Daily closes from the historical snapshot", 9,
                     {panel.x + P(16.0f), panel.y + P(34.0f), panel.width - P(130.0f), P(13.0f)},
                     theme::textMuted);

    draw::pill(target, fonts.medium(), "HISTORICAL",
               {panel.right() - P(16.0f) - P(84.0f), panel.y + P(16.0f), P(84.0f), P(18.0f)}, theme::warningSoft,
               theme::warning, 8);

    // --- Column labels -----------------------------------------------------
    const RowColumns header = columnsFor(layout.marketHeader);
    draw::text(target, fonts.medium(), "ASSET", 8,
               {header.asset.x, header.asset.y, header.asset.width, header.asset.height},
               theme::textDim);
    const bool compactRows = layout.marketRowCount == 0 ||
                             layout.marketRows[0].height < draw::pixel(30.0f);
    // The 30-day sparkline needs a little vertical room, but the column is wide
    // enough even for the compact single-line rows.
    const bool showSpark = layout.marketRowCount > 0 &&
                           layout.marketRows[0].height >= draw::pixel(22.0f);
    if (showSpark)
    {
        draw::text(target, fonts.medium(), "30D", 8,
                   {header.spark.x, header.spark.y, header.spark.width, header.spark.height},
                   theme::textDim, draw::HAlign::Center);
    }
    draw::text(target, fonts.medium(), "LAST", 8,
               {header.price.x, header.price.y, header.price.width, header.price.height},
               theme::textDim, draw::HAlign::Right);
    draw::text(target, fonts.medium(), "CHG %", 8,
               {header.change.x, header.change.y, header.change.width, header.change.height},
               theme::textDim, draw::HAlign::Right);

    // --- Rows --------------------------------------------------------------
    for (int i = 0; i < layout.marketRowCount; ++i)
    {
        const Rect& row = layout.marketRows[i];
        if (i < static_cast<int>(model.marketRows.size()))
        {
            const MarketRowModel& data = model.marketRows[static_cast<std::size_t>(i)];
            const RowColumns columns = columnsFor(row);
            const bool selected = model.chart.symbol == data.symbol;

            if (selected)
            {
                draw::roundedRect(target, row, P(8.0f), theme::accentSoft);
                draw::roundedRect(target,
                                  {row.x, row.y + row.height * 0.5f - P(8.0f), P(2.5f),
                                   std::min(P(16.0f), row.height - P(8.0f))},
                                  P(1.25f), theme::accent);
            }
            else if (hoveredRow == i)
            {
                draw::roundedRect(target, row, P(8.0f), theme::surfaceHover);
            }

            if (!data.available)
            {
                draw::text(target, fonts.semibold(), data.symbol, 12, columns.asset,
                           theme::textPrimary, draw::HAlign::Left, draw::VAlign::Middle);
                draw::text(target, fonts.regular(), "No data", 9, columns.price, theme::textDim,
                           draw::HAlign::Right, draw::VAlign::Middle);
            }
            else if (compactRows)
            {
                // Short rows (minimum window height) keep everything on one line:
                // symbol, company name and the coloured sector tag.
                const std::string sector = sectorLabelFor(data);
                const float tickerWidth = draw::measureTextWidth(fonts.semibold(), data.symbol, 11);
                const float maxTag = std::max(P(34.0f),
                                              columns.asset.width - tickerWidth - P(12.0f));
                const float tagWidth =
                    sector.empty() ? 0.0f
                                   : std::min(sectorTagWidth(fonts.medium(), sector), maxTag);
                const float tagX = columns.asset.right() - tagWidth;
                const float nameX = columns.asset.x + tickerWidth + P(6.0f);
                const float nameWidth = tagWidth > 0.0f ? tagX - nameX - P(4.0f)
                                                        : columns.asset.right() - nameX;

                draw::text(target, fonts.semibold(), data.symbol, 11,
                           {columns.asset.x, columns.asset.y, tickerWidth + P(2.0f),
                            columns.asset.height},
                           theme::textPrimary, draw::HAlign::Left, draw::VAlign::Middle);
                if (nameWidth > P(10.0f))
                {
                    draw::textElided(target, fonts.regular(), data.name, 9,
                                     {nameX, columns.asset.y, nameWidth, columns.asset.height},
                                     theme::textMuted, draw::HAlign::Left, draw::VAlign::Middle);
                }
                if (tagWidth > 0.0f)
                {
                    drawSectorTag(target, fonts, sector,
                                  {tagX, row.y + row.height * 0.5f - P(8.0f), tagWidth, P(16.0f)});
                }
                draw::text(target, fonts.medium(), formatPrice(data.latest), 10, columns.price,
                           theme::textPrimary, draw::HAlign::Right, draw::VAlign::Middle);
                draw::text(target, fonts.medium(), formatSignedPercent(data.changePercent), 9,
                           columns.change, movementColor(data.change), draw::HAlign::Right,
                           draw::VAlign::Middle);
                if (showSpark)
                {
                    draw::sparkline(target,
                                    {columns.spark.x, row.y + P(7.0f), columns.spark.width,
                                     row.height - P(14.0f)},
                                    data.sparkline, movementColor(data.change));
                }
            }
            else
            {
                const std::string sector = sectorLabelFor(data);
                const float symbolWidth =
                    draw::measureTextWidth(fonts.semibold(), data.symbol, 12);
                const float maxTag = std::max(P(34.0f),
                                              columns.asset.width - symbolWidth - P(10.0f));
                const float tagWidth =
                    sector.empty() ? 0.0f
                                   : std::min(sectorTagWidth(fonts.medium(), sector), maxTag);
                const float symbolWidthLimit =
                    tagWidth > 0.0f ? columns.asset.width - tagWidth - P(6.0f)
                                    : columns.asset.width;

                draw::textElided(target, fonts.semibold(), data.symbol, 12,
                                 {columns.asset.x, row.y + P(4.0f), symbolWidthLimit, P(15.0f)},
                                 theme::textPrimary);
                if (tagWidth > 0.0f)
                {
                    drawSectorTag(target, fonts, sector,
                                  {columns.asset.right() - tagWidth, row.y + P(4.0f), tagWidth,
                                   P(16.0f)});
                }
                draw::textElided(target, fonts.regular(), data.name, 9,
                                 {columns.asset.x, row.y + row.height - P(17.0f), columns.asset.width,
                                  P(12.0f)},
                                 theme::textMuted);

                draw::sparkline(target,
                                {columns.spark.x, row.y + P(8.0f), columns.spark.width,
                                 row.height - P(16.0f)},
                                data.sparkline, movementColor(data.change));

                draw::text(target, fonts.medium(), formatPrice(data.latest), 11,
                           {columns.price.x, row.y + P(4.0f), columns.price.width, P(15.0f)},
                           theme::textPrimary, draw::HAlign::Right);

                draw::text(target, fonts.medium(), formatSignedPercent(data.changePercent), 9,
                           {columns.change.x, row.y + row.height - P(17.0f), columns.change.width,
                            P(12.0f)},
                           movementColor(data.change), draw::HAlign::Right);
            }
        }

        if (i > 0)
        {
            draw::separator(target, row.x + P(10.0f), row.y - P(1.0f), row.width - P(20.0f), theme::borderSoft);
        }
    }

    // --- Footer note -------------------------------------------------------
    const Rect& footer = layout.marketFooter;
    sf::CircleShape dot(P(2.2f));
    dot.setOrigin({P(2.2f), P(2.2f)});
    dot.setPosition({footer.x + P(4.0f), footer.centerY()});
    dot.setFillColor(theme::warning);
    target.draw(dot);

    draw::textElided(target, fonts.regular(), "Historical closing prices - not live quotes", 8,
                     {footer.x + P(12.0f), footer.y, footer.width - P(120.0f), footer.height},
                     theme::textDim);
    draw::text(target, fonts.regular(), "Click a row to chart", 8,
               {footer.right() - P(110.0f), footer.y, P(110.0f), footer.height}, theme::textDim,
               draw::HAlign::Right);
}

} // namespace components
} // namespace ui
} // namespace marketlab

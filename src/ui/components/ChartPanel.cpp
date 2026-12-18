#include "ui/components/ChartPanel.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "ui/Draw.hpp"
#include "ui/Formatting.hpp"
#include "ui/Movement.hpp"
#include "ui/SectorStyle.hpp"
#include "ui/SignalStyle.hpp"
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

} // namespace

void drawChartPanel(sf::RenderTarget& target, const Rect& rect, const UiFonts& fonts,
                    const ChartModel& chart)
{
    draw::panel(target, rect, theme::surface, theme::border, P(12.0f));

    // --- Header ------------------------------------------------------------
    draw::textElided(target, fonts.semibold(), chart.symbol, 16,
                     {rect.x + P(18.0f), rect.y + P(12.0f), P(200.0f), P(20.0f)},
                     theme::textPrimary);

    // The chart never shows live quotes, so the badge is part of the header.
    draw::pill(target, fonts.medium(), "HISTORICAL",
               {rect.x + P(88.0f), rect.y + P(13.0f), P(84.0f), P(18.0f)},
               theme::warningSoft, theme::warning, 8);

    const float sectorTagPx =
        chart.sector.empty()
            ? 0.0f
            : std::min(sectorTagWidth(fonts.medium(), chart.sector), P(120.0f));
    const float subtitleMax =
        std::max(P(60.0f), rect.width - P(220.0f) - (sectorTagPx > 0.0f ? sectorTagPx + P(8.0f) : 0.0f));
    const std::string shownName = draw::ellipsize(fonts.regular(), chart.name, 9, subtitleMax);
    const float nameWidth = draw::measureTextWidth(fonts.regular(), shownName, 9);
    draw::text(target, fonts.regular(), shownName, 9,
               {rect.x + P(18.0f), rect.y + P(33.0f), subtitleMax, P(13.0f)},
               theme::textMuted);
    if (sectorTagPx > 0.0f)
    {
        drawSectorTag(target, fonts, chart.sector,
                      {rect.x + P(18.0f) + nameWidth + P(8.0f), rect.y + P(32.0f), sectorTagPx,
                       P(15.0f)});
    }

    if (chart.available)
    {
        draw::text(target, fonts.semibold(), formatPrice(chart.latest), 18,
                   {rect.right() - P(178.0f), rect.y + P(11.0f), P(160.0f), P(24.0f)},
                   theme::textPrimary, draw::HAlign::Right);
        draw::text(target, fonts.medium(), formatPriceChange(chart.change, chart.changePercent), 9,
                   {rect.right() - P(218.0f), rect.y + P(37.0f), P(200.0f), P(13.0f)},
                   movementColor(chart.change), draw::HAlign::Right);
    }
    else
    {
        draw::text(target, fonts.regular(), "No chart data", 10,
                   {rect.right() - P(178.0f), rect.y + P(18.0f), P(160.0f), P(16.0f)},
                   theme::textDim, draw::HAlign::Right);
    }

    draw::separator(target, rect.x + P(18.0f), rect.y + P(58.0f), rect.width - P(36.0f));

    // --- Plot geometry -----------------------------------------------------
    const float plotLeft = rect.x + P(20.0f);
    const float plotRight = rect.right() - P(62.0f);
    const float plotTop = rect.y + P(76.0f);
    const float plotBottom = rect.bottom() - P(66.0f);

    if (plotRight <= plotLeft || plotBottom <= plotTop)
    {
        return;
    }

    draw::roundedRect(target, {plotLeft - P(7.0f), plotTop - P(7.0f),
                               plotRight - plotLeft + P(14.0f),
                               plotBottom - plotTop + P(14.0f)},
                      P(9.0f), theme::border);
    draw::roundedRect(target, {plotLeft - P(6.0f), plotTop - P(6.0f),
                               plotRight - plotLeft + P(12.0f),
                               plotBottom - plotTop + P(12.0f)},
                      P(8.0f), theme::chartBackground);

    if (!chart.available || chart.points.empty())
    {
        draw::text(target, fonts.regular(),
                   chart.symbol.empty() ? "Select a stock from the market list"
                                        : "No historical observations for this symbol",
                   10, {plotLeft, plotTop, plotRight - plotLeft, plotBottom - plotTop},
                   theme::textDim, draw::HAlign::Center, draw::VAlign::Middle);
        return;
    }

    double minimum = chart.points.front().close;
    double maximum = chart.points.front().close;
    for (const PricePoint& point : chart.points)
    {
        minimum = std::min(minimum, point.close);
        maximum = std::max(maximum, point.close);
    }
    const double padding = (maximum - minimum) * 0.06;
    minimum -= padding;
    maximum += padding;

    // --- Grid and price axis ----------------------------------------------
    constexpr int gridLines = 4;
    for (int i = 0; i < gridLines; ++i)
    {
        const float fraction = static_cast<float>(i) / static_cast<float>(gridLines - 1);
        const float y = plotTop + (plotBottom - plotTop) * fraction;
        draw::separator(target, plotLeft, y, plotRight - plotLeft,
                        i == gridLines - 1 ? theme::border : theme::borderSoft);

        const double value = maximum - (maximum - minimum) * static_cast<double>(fraction);
        draw::text(target, fonts.regular(), formatPrice(value), 9,
                   {plotRight + P(8.0f), y - P(7.0f), P(48.0f), P(14.0f)}, theme::textMuted);
    }

    // --- Series ------------------------------------------------------------
    std::vector<sf::Vector2f> points;
    points.reserve(chart.points.size());
    for (std::size_t i = 0; i < chart.points.size(); ++i)
    {
        const float x =
            chart.points.size() == 1
                ? (plotLeft + plotRight) * 0.5f
                : plotLeft + (plotRight - plotLeft) * static_cast<float>(i) /
                                  static_cast<float>(chart.points.size() - 1);
        const float y = draw::mapToRange(chart.points[i].close, minimum, maximum, plotBottom, plotTop);
        points.push_back({x, y});
    }

    const sf::Color seriesColor = movementColor(chart.change);
    if (points.size() >= 2)
    {
        draw::areaUnderLine(target, points, plotBottom,
                            sf::Color(seriesColor.r, seriesColor.g, seriesColor.b, 38),
                            sf::Color(seriesColor.r, seriesColor.g, seriesColor.b, 0));
    }
    draw::polyline(target, points, seriesColor, P(2.2f));

    // Marker on the most recent observation.
    sf::CircleShape marker(P(4.4f));
    marker.setOrigin({P(4.4f), P(4.4f)});
    marker.setPosition(points.back());
    marker.setFillColor(theme::chartBackground);
    marker.setOutlineThickness(P(2.0f));
    marker.setOutlineColor(seriesColor);
    target.draw(marker);

    // --- Date axis ---------------------------------------------------------
    const std::size_t last = chart.points.size() - 1;
    const std::size_t labelIndices[3] = {0, last / 2, last};
    for (int i = 0; i < 3; ++i)
    {
        const std::size_t index = labelIndices[i];
        const float x = plotLeft + (plotRight - plotLeft) *
                                       (last == 0 ? 0.5f
                                                  : static_cast<float>(index) /
                                                        static_cast<float>(last));
        const float labelWidth = P(58.0f);
        float labelX = x - labelWidth * 0.5f;
        labelX = std::clamp(labelX, rect.x + P(12.0f), rect.right() - labelWidth - P(8.0f));

        draw::text(target, fonts.regular(), formatDateShort(chart.points[index].date), 9,
                   {labelX, plotBottom + P(6.0f), labelWidth, P(12.0f)}, theme::textMuted,
                   draw::HAlign::Center);
    }

    // --- Signal footer -----------------------------------------------------
    const float footerTop = rect.bottom() - P(44.0f);
    draw::separator(target, rect.x + P(18.0f), footerTop, rect.width - P(36.0f));

    const sf::Color pillColor = signalColor(chart.signal.type);
    draw::pill(target, fonts.semibold(), toString(chart.signal.type),
               {rect.x + P(18.0f), footerTop + P(7.0f), P(58.0f), P(18.0f)},
               signalFill(chart.signal.type), pillColor, 9);

    const std::string explanation = chart.signal.explanation.empty()
                                        ? "Trend signal unavailable for this symbol."
                                        : chart.signal.explanation;
    // Wrap the signal explanation so the Markets chart still shows the complete
    // decision-tree reason in its narrow footer.
    const std::vector<std::string> explanationLines =
        draw::wrapText(fonts.regular(), explanation, 9, rect.width - P(104.0f), 2);
    if (!explanationLines.empty())
    {
        draw::text(target, fonts.regular(), explanationLines[0], 9,
                   {rect.x + P(86.0f), footerTop + P(3.0f), rect.width - P(104.0f), P(13.0f)},
                   theme::textMuted);
    }
    if (explanationLines.size() > 1)
    {
        draw::text(target, fonts.regular(), explanationLines[1], 9,
                   {rect.x + P(86.0f), footerTop + P(16.0f), rect.width - P(104.0f), P(13.0f)},
                   theme::textMuted);
    }
}

} // namespace components
} // namespace ui
} // namespace marketlab

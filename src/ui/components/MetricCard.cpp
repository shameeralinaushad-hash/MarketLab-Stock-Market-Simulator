#include "ui/components/MetricCard.hpp"

#include <vector>

#include "ui/Draw.hpp"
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


void drawIcon(sf::RenderTarget& target, MetricIcon icon, float centerX, float centerY,
              bool positiveTrend, const UiFonts& fonts)
{
    switch (icon)
    {
    case MetricIcon::Equity:
        draw::polyline(target,
                       {{centerX - P(10.0f), centerY + P(5.0f)},
                        {centerX - P(4.0f), centerY - P(2.0f)},
                        {centerX + P(1.0f), centerY + P(2.0f)},
                        {centerX + P(9.0f), centerY - P(6.0f)}},
                       theme::accent, P(1.8f));
        break;
    case MetricIcon::Cash:
    {
        sf::CircleShape coin(P(8.5f));
        coin.setOrigin({P(8.5f), P(8.5f)});
        coin.setPosition({centerX, centerY});
        coin.setFillColor(sf::Color::Transparent);
        coin.setOutlineThickness(P(1.5f));
        coin.setOutlineColor(theme::accent);
        target.draw(coin);
        draw::text(target, fonts.semibold(), "$", 10,
                   {centerX - P(8.5f), centerY - P(8.5f), P(17.0f), P(17.0f)}, theme::accent,
                   draw::HAlign::Center, draw::VAlign::Middle);
        break;
    }
    case MetricIcon::Invested:
    {
        const float heights[3] = {P(7.0f), P(12.0f), P(16.0f)};
        for (int i = 0; i < 3; ++i)
        {
            sf::RectangleShape bar({P(3.5f), heights[i]});
            bar.setPosition({centerX - P(9.0f) + static_cast<float>(i) * P(6.0f),
                             centerY + P(8.0f) - heights[i]});
            bar.setFillColor(theme::accent);
            target.draw(bar);
        }
        break;
    }
    case MetricIcon::ProfitLoss:
    {
        const sf::Color color = positiveTrend ? theme::positive : theme::negative;
        draw::trendArrow(target, centerX, centerY, positiveTrend, color);
        break;
    }
    }
}

} // namespace

void drawMetricCard(sf::RenderTarget& target, const Rect& rect, const UiFonts& fonts,
                    const MetricCardData& data)
{
    draw::panel(target, rect, theme::surface, theme::border, P(12.0f));

    draw::textElided(target, fonts.medium(), data.label, 9,
                     {rect.x + P(18.0f), rect.y + P(16.0f), rect.width - P(66.0f), P(13.0f)},
                     theme::textMuted);

    // Icon plate in the top-right corner. The profit/loss card tints its plate
    // with the direction of the value so the card reads at a glance.
    const float plate = P(30.0f);
    const Rect plateRect{rect.right() - P(18.0f) - plate, rect.y + P(14.0f), plate, plate};
    sf::Color plateFill = theme::accentSoft;
    if (data.icon == MetricIcon::ProfitLoss)
    {
        plateFill = data.positiveTrend ? theme::positiveSoft : theme::negativeSoft;
    }
    draw::roundedRect(target, plateRect, P(9.0f), plateFill);
    drawIcon(target, data.icon, plateRect.centerX(), plateRect.centerY(), data.positiveTrend,
             fonts);

    draw::textElided(target, fonts.semibold(), data.value, 22,
                     {rect.x + P(18.0f), rect.y + P(37.0f), rect.width - P(36.0f), P(29.0f)},
                     data.valueColor);

    draw::textElided(target, fonts.regular(), data.caption, 9,
                     {rect.x + P(18.0f), rect.y + P(72.0f), rect.width - P(36.0f), P(13.0f)},
                     data.captionColor);
}

} // namespace components
} // namespace ui
} // namespace marketlab

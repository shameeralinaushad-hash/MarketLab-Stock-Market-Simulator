#pragma once

#include <string>

#include <SFML/Graphics.hpp>

#include "ui/Layout.hpp"
#include "ui/UiFonts.hpp"

namespace marketlab
{
namespace ui
{
namespace components
{

/// Small glyph drawn in the corner of an account metric card.
enum class MetricIcon
{
    Equity,
    Cash,
    Invested,
    ProfitLoss
};

/// Text and colours for one metric card. Built by the dashboard screen from
/// real TradingService values; the card itself knows nothing about trading.
struct MetricCardData
{
    std::string label;
    std::string value;
    std::string caption;
    sf::Color valueColor = sf::Color::White;
    sf::Color captionColor = sf::Color::White;
    MetricIcon icon = MetricIcon::Equity;
    bool positiveTrend = true;
};

void drawMetricCard(sf::RenderTarget& target, const Rect& rect, const UiFonts& fonts,
                    const MetricCardData& data);

} // namespace components
} // namespace ui
} // namespace marketlab

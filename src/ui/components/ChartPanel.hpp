#pragma once

#include <SFML/Graphics.hpp>

#include "ui/DashboardModel.hpp"
#include "ui/Layout.hpp"
#include "ui/UiFonts.hpp"

namespace marketlab
{
namespace ui
{
namespace components
{

/// Draw the historical close-price chart for the selected stock, with axes,
/// price labels, a movement-coloured series and the trend-signal explanation.
void drawChartPanel(sf::RenderTarget& target, const Rect& rect, const UiFonts& fonts,
                    const ChartModel& chart);

} // namespace components
} // namespace ui
} // namespace marketlab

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

/// Draw the three display-only market indices with their latest historical
/// level, movement and a small sparkline.
void drawIndexPanel(sf::RenderTarget& target, const Rect& rect, const UiFonts& fonts,
                    const DashboardModel& model);

} // namespace components
} // namespace ui
} // namespace marketlab

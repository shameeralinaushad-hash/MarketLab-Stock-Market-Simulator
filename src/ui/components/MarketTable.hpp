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

/// Draw the six-stock watchlist with hover/selection feedback. Clicking a row
/// is handled by the screen; this function only renders the resulting state.
void drawMarketTable(sf::RenderTarget& target, const DashboardLayout& layout,
                     const UiFonts& fonts, const DashboardModel& model, int hoveredRow);

} // namespace components
} // namespace ui
} // namespace marketlab

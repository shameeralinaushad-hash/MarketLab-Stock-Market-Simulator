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

/// Draw a compact holdings preview with a friendly empty state for a new
/// account. Position values come from actual market closes.
void drawPortfolioPreview(sf::RenderTarget& target, const Rect& rect, const UiFonts& fonts,
                          const DashboardModel& model);

} // namespace components
} // namespace ui
} // namespace marketlab

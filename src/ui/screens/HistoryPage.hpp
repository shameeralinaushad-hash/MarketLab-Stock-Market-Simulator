#pragma once

#include <SFML/Graphics.hpp>

#include "ui/DashboardModel.hpp"
#include "ui/Layout.hpp"
#include "ui/UiFonts.hpp"
#include "ui/UiState.hpp"

namespace marketlab
{
namespace ui
{
namespace screens
{

/// Draw the chronological transaction log. Oldest trades come first, matching
/// the trade linked list; the table scrolls and every row keeps the execution
/// price and total that were charged at the time.
void drawHistoryPage(sf::RenderTarget& target, const HistoryLayout& layout, const UiFonts& fonts,
                     const DashboardModel& model, const AppUiState& state);

} // namespace screens
} // namespace ui
} // namespace marketlab

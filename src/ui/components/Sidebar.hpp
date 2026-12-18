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
namespace components
{

/// Draw the persistent left navigation: brand mark, five destinations and a
/// compact data-snapshot footer. Navigation state comes from `AppUiState`, so
/// the sidebar itself keeps no state.
void drawSidebar(sf::RenderTarget& target, const NavLayout& layout, const AppUiState& state,
                 const UiFonts& fonts, const DashboardModel& model);

} // namespace components
} // namespace ui
} // namespace marketlab

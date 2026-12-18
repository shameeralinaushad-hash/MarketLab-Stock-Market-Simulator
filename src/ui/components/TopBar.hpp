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

/// Draw the top bar: page title, live search field, market-status pill and the
/// paper-account chip. `accountRestoreFailed` switches the status to a warning
/// so a reader can see that this session will not overwrite the saved files.
/// `showSearch` is false on the market explorer, which has its own search field,
/// so the page never shows two focused inputs at once.
void drawTopBar(sf::RenderTarget& target, const TopBarLayout& layout, const UiFonts& fonts,
                NavItem page, const DashboardModel& model, bool accountRestoreFailed,
                const std::string& searchQuery, bool searchFocused, bool searchClearHovered,
                bool showSearch);

} // namespace components
} // namespace ui
} // namespace marketlab

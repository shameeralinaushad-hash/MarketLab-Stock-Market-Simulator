#pragma once

#include <SFML/Graphics.hpp>

#include "ui/DashboardModel.hpp"
#include "ui/Layout.hpp"
#include "ui/UiFonts.hpp"

namespace marketlab
{
namespace ui
{
namespace screens
{

/// Draw the four account cards shared by the dashboard and portfolio screens.
void drawAccountCards(sf::RenderTarget& target, const Rect* cards, const UiFonts& fonts,
                      const AccountSummary& account);

/// Draw the Phase 5 dashboard (account cards, watchlist, chart, portfolio
/// preview and indices) from the live view model. Interaction is handled by the
/// application shell.
void drawDashboardPage(sf::RenderTarget& target, const DashboardLayout& layout,
                       const UiFonts& fonts, const DashboardModel& model, int hoveredRow);

} // namespace screens
} // namespace ui
} // namespace marketlab

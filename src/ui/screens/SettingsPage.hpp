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

/// Draw the on-demand market-data update strip plus the application, market
/// data, account and data-safety information cards. The update button is the
/// only control here; hit testing and the background download live in the
/// screen shell and the MarketDataUpdater service.
void drawSettingsPage(sf::RenderTarget& target, const SettingsLayout& layout, const UiFonts& fonts,
                      const DashboardModel& model, const AppUiState& state);

} // namespace screens
} // namespace ui
} // namespace marketlab

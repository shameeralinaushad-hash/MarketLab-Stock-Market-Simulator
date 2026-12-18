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

/// Draw the full portfolio: account cards, performance strip and the holdings
/// table valued at the latest historical close. The browse button leads back to
/// the market explorer and is the portfolio's empty state.
void drawPortfolioPage(sf::RenderTarget& target, const PortfolioLayout& layout, const UiFonts& fonts,
                       const DashboardModel& model, const AppUiState& state);

} // namespace screens
} // namespace ui
} // namespace marketlab

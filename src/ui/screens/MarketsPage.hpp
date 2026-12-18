#pragma once

#include <vector>

#include <SFML/Graphics.hpp>

#include "ui/DashboardModel.hpp"
#include "ui/Layout.hpp"
#include "ui/TradeTicket.hpp"
#include "ui/UiFonts.hpp"
#include "ui/UiState.hpp"

namespace marketlab
{
namespace ui
{
namespace screens
{

/// Draw the market explorer, chart and buy/sell ticket. `rows` is the filtered
/// and sorted instrument list; `state` supplies scroll, selection, hover and
/// ticket input; `preview` is the current validation of the ticket.
void drawMarketsPage(sf::RenderTarget& target, const MarketsLayout& layout, const UiFonts& fonts,
                     const DashboardModel& model, const AppUiState& state,
                     const std::vector<MarketRowModel>& rows, const TradePreview& preview);

} // namespace screens
} // namespace ui
} // namespace marketlab

#pragma once

#include <vector>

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

/// Draw the Signals page: a filterable table of every asset's decision-tree
/// outcome (BUY / HOLD / SELL) on the left, and the selected asset's
/// indicators, explanation and root-to-leaf decision path on the right.
/// `rows` is the already-filtered list produced by the screen.
void drawSignalsPage(sf::RenderTarget& target, const SignalsLayout& layout, const UiFonts& fonts,
                     const DashboardModel& model, const AppUiState& state,
                     const std::vector<SignalRowModel>& rows);

} // namespace screens
} // namespace ui
} // namespace marketlab

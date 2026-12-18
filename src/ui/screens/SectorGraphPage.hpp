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

/// Draw the Sector Graph page: the left panel toggles between the drawn graph
/// and the full sector list, while the right panel shows the selected
/// instrument, its same-sector peers, the traversal controls and the real
/// BFS/DFS order from `MarketService`.
void drawSectorGraphPage(sf::RenderTarget& target, const SectorGraphLayout& layout,
                         const UiFonts& fonts, const DashboardModel& model,
                         const AppUiState& state);

} // namespace screens
} // namespace ui
} // namespace marketlab

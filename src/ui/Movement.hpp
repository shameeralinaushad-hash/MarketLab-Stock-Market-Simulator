#pragma once

#include <SFML/Graphics/Color.hpp>

#include "ui/Theme.hpp"

namespace marketlab
{
namespace ui
{

/// Values smaller than half a cent (or half a hundredth of a percent) have no
/// visible sign once formatted, so they must not be painted red or green: a
/// holding bought at the latest close would otherwise show a scary red "$0.00".
constexpr double kMovementEpsilon = 0.005;

/// Green for a rise, red for a fall, `neutral` when the change is not visible.
inline sf::Color movementColor(double value, sf::Color neutral = theme::textMuted)
{
    if (value > kMovementEpsilon)
    {
        return theme::positive;
    }
    if (value < -kMovementEpsilon)
    {
        return theme::negative;
    }
    return neutral;
}

} // namespace ui
} // namespace marketlab

#pragma once

#include <string>

#include <SFML/Graphics.hpp>

#include "ui/Layout.hpp"
#include "ui/UiFonts.hpp"

namespace marketlab
{
namespace ui
{
namespace components
{

/// Visual role of a button. Solid roles are reserved for the primary action,
/// neutral roles for sorting/navigation and ghost for secondary actions.
enum class ButtonStyle
{
    Primary,
    Positive,
    Negative,
    Neutral,
    Ghost
};

/// Draw a rounded, theme-consistent button. Hit testing stays in the screen so
/// the button remains a pure visual component.
void drawButton(sf::RenderTarget& target, const Rect& rect, const UiFonts& fonts,
                const std::string& label, ButtonStyle style, bool hovered = false,
                bool disabled = false, unsigned int textSize = 10);

} // namespace components
} // namespace ui
} // namespace marketlab

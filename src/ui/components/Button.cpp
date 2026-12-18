#include "ui/components/Button.hpp"

#include <algorithm>
#include <cstdint>

#include "ui/Draw.hpp"
#include "ui/Theme.hpp"

namespace marketlab
{
namespace ui
{
namespace components
{

namespace
{

/// Design-unit spacing to physical pixels for the current DPI density.
float P(float designUnits)
{
    return draw::pixel(designUnits);
}


/// Shift every channel by `amount` (negative darkens, positive lightens). Solid
/// buttons on the light theme darken on hover so they stay readable.
sf::Color shade(sf::Color color, int amount)
{
    const auto channel = [amount](std::uint8_t value) -> std::uint8_t {
        return static_cast<std::uint8_t>(
            std::clamp(static_cast<int>(value) + amount, 0, 255));
    };
    return {channel(color.r), channel(color.g), channel(color.b), color.a};
}

} // namespace

void drawButton(sf::RenderTarget& target, const Rect& rect, const UiFonts& fonts,
                const std::string& label, ButtonStyle style, bool hovered, bool disabled,
                unsigned int textSize)
{
    sf::Color fill = theme::surface;
    sf::Color border = theme::border;
    sf::Color textColor = theme::textSecondary;

    switch (style)
    {
    case ButtonStyle::Primary:
        fill = theme::accent;
        border = theme::accent;
        textColor = theme::onAccent;
        break;
    case ButtonStyle::Positive:
        fill = theme::positive;
        border = theme::positive;
        textColor = theme::onAccent;
        break;
    case ButtonStyle::Negative:
        fill = theme::negative;
        border = theme::negative;
        textColor = theme::onAccent;
        break;
    case ButtonStyle::Neutral:
        fill = theme::surface;
        border = theme::border;
        textColor = theme::textSecondary;
        break;
    case ButtonStyle::Ghost:
        fill = theme::background;
        border = theme::border;
        textColor = theme::textMuted;
        break;
    }

    const bool solid = style == ButtonStyle::Primary || style == ButtonStyle::Positive ||
                       style == ButtonStyle::Negative;

    if (disabled)
    {
        fill = theme::background;
        border = theme::border;
        textColor = theme::textDim;
    }
    else if (hovered)
    {
        if (solid)
        {
            fill = shade(fill, -16);
            border = fill;
        }
        else
        {
            fill = theme::surfaceHover;
            border = theme::border;
            textColor = theme::textPrimary;
        }
    }

    draw::roundedRect(target, {rect.x - P(1.0f), rect.y - P(1.0f), rect.width + P(2.0f),
                               rect.height + P(2.0f)},
                      P(9.0f), border);
    draw::roundedRect(target, rect, P(8.0f), fill);
    draw::textElided(target, fonts.medium(), label, textSize, rect.inset(P(6.0f), 0.0f), textColor,
                     draw::HAlign::Center, draw::VAlign::Middle);
}

} // namespace components
} // namespace ui
} // namespace marketlab

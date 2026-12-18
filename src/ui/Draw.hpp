#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include <SFML/Graphics.hpp>

#include "ui/Layout.hpp"
#include "ui/Theme.hpp"

namespace marketlab
{
namespace ui
{
namespace draw
{

/// Set the physical pixels per design unit for the current frame. The screen
/// recomputes it from the monitor DPI and window size before drawing. Text sizes
/// and stroke widths are multiplied by this value; layout rectangles already
/// arrive in physical pixels and are never rescaled here.
void setDensity(float density);

/// Current density (1.0 at 100% Windows scaling).
float density();

/// Convert a design font size to a whole physical pixel size. Small sizes carry a
/// slight boost so 8-9 px labels stay legible instead of dissolving into the
/// background.
unsigned int fontSize(unsigned int designSize);

/// Convert a design-unit measurement to whole physical pixels, never below one.
float pixel(float designUnits);

/// Horizontal anchoring inside a layout rectangle.
enum class HAlign
{
    Left,
    Center,
    Right
};

/// Vertical anchoring inside a layout rectangle.
enum class VAlign
{
    Top,
    Middle,
    Bottom
};

/// Filled rounded rectangle. Used for cards, panels, pills and buttons.
void roundedRect(sf::RenderTarget& target, const Rect& rect, float radius, sf::Color fill);

/// Card-style panel: a soft shadow, a one-pixel border and a slightly lighter
/// fill. This is the standard container used across the dashboard.
void panel(sf::RenderTarget& target, const Rect& rect, sf::Color fill = theme::surface,
           sf::Color border = theme::border, float radius = 12.0f);

/// One-pixel horizontal divider inside a panel.
void separator(sf::RenderTarget& target, float x, float y, float width,
               sf::Color color = theme::borderSoft);

/// Width of a text run in pixels. Useful for truncation and right alignment.
float measureTextWidth(const sf::Font& font, const std::string& text, unsigned int size);

/// Shorten `text` with a trailing ellipsis until it fits `maxWidth`.
std::string ellipsize(const sf::Font& font, const std::string& text, unsigned int size,
                      float maxWidth);

/// Greedy word-wrap `text` into at most `maxLines` lines of width `maxWidth`.
/// When the text overflows, the final line is shortened with an ellipsis so the
/// caller can draw every returned line without overflowing its panel.
std::vector<std::string> wrapText(const sf::Font& font, const std::string& text,
                                  unsigned int size, float maxWidth, std::size_t maxLines);

/// Draw a single line of text anchored inside `area`.
void text(sf::RenderTarget& target, const sf::Font& font, const std::string& value,
          unsigned int size, const Rect& area, sf::Color color, HAlign horizontal = HAlign::Left,
          VAlign vertical = VAlign::Top);

/// Draw text truncated with an ellipsis so it never escapes `area`.
void textElided(sf::RenderTarget& target, const sf::Font& font, const std::string& value,
                unsigned int size, const Rect& area, sf::Color color,
                HAlign horizontal = HAlign::Left, VAlign vertical = VAlign::Top);

/// Rounded badge with centred text (used for BUY/HOLD/SELL and data labels).
void pill(sf::RenderTarget& target, const sf::Font& font, const std::string& label, const Rect& area,
          sf::Color fill, sf::Color textColor, unsigned int textSize = 11);

/// Draw a direction triangle: up for positive values, down for negative ones.
void trendArrow(sf::RenderTarget& target, float centerX, float centerY, bool up,
                sf::Color color);

/// Draw a connected line with an even thickness. A single point is rendered as
/// a small dot so callers never draw an empty chart by accident.
void polyline(sf::RenderTarget& target, const std::vector<sf::Vector2f>& points, sf::Color color,
              float thickness = 2.0f);

/// Filled area under a polyline, fading towards the baseline.
void areaUnderLine(sf::RenderTarget& target, const std::vector<sf::Vector2f>& points,
                   float baselineY, sf::Color topColor, sf::Color bottomColor);

/// Compact trend line used in market rows and index cards.
void sparkline(sf::RenderTarget& target, const Rect& area, const std::vector<double>& values,
               sf::Color color);

/// Thin vertical scrollbar for scrollable tables. Draws nothing when every row
/// fits, so callers can use it unconditionally.
void scrollbar(sf::RenderTarget& target, const Rect& area, int itemCount, int visibleRows,
               int scroll);

/// Map a value inside [minimum, maximum] to a pixel inside the given range.
/// Equal bounds collapse to the middle so flat series still render.
float mapToRange(double value, double minimum, double maximum, float low, float high);

/// Small helper that turns a rectangle into an SFML float rectangle.
sf::FloatRect toFloatRect(const Rect& rect);

} // namespace draw
} // namespace ui
} // namespace marketlab

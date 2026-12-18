#include "ui/Draw.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace marketlab
{
namespace ui
{
namespace draw
{

namespace
{

constexpr float pi = 3.14159265358979323846f;

/// Physical pixels per design unit for the frame currently being drawn.
float g_density = 1.0f;

/// Build a clockwise rounded-rectangle outline in local coordinates.
sf::ConvexShape makeRoundedShape(float width, float height, float radius)
{
    width = std::max(width, 1.0f);
    height = std::max(height, 1.0f);
    radius = std::clamp(radius, 0.0f, std::min(width, height) * 0.5f);

    constexpr int segments = 6;
    sf::ConvexShape shape;
    shape.setPointCount(static_cast<std::size_t>(4 * (segments + 1)));

    // Corner centres and the angle sweep for each corner (degrees, clockwise).
    const sf::Vector2f centres[4] = {
        {width - radius, radius},
        {width - radius, height - radius},
        {radius, height - radius},
        {radius, radius},
    };
    const float startAngles[4] = {270.0f, 0.0f, 90.0f, 180.0f};

    std::size_t index = 0;
    for (int corner = 0; corner < 4; ++corner)
    {
        for (int step = 0; step <= segments; ++step)
        {
            const float angle =
                (startAngles[corner] + 90.0f * static_cast<float>(step) / segments) * pi / 180.0f;
            shape.setPoint(index++, {centres[corner].x + std::cos(angle) * radius,
                                     centres[corner].y + std::sin(angle) * radius});
        }
    }

    return shape;
}

void drawRoundedAt(sf::RenderTarget& target, const Rect& rect, float radius, sf::Color color)
{
    sf::ConvexShape shape = makeRoundedShape(rect.width, rect.height, pixel(radius));
    shape.setPosition({rect.x, rect.y});
    shape.setFillColor(color);
    target.draw(shape);
}

sf::Vector2f normalise(const sf::Vector2f& value)
{
    const float length = std::sqrt(value.x * value.x + value.y * value.y);
    if (length <= 0.0001f)
    {
        return {0.0f, 0.0f};
    }
    return {value.x / length, value.y / length};
}

std::string makeEllipsis(const sf::Font& font, const std::string& text, unsigned int size,
                         float maxWidth)
{
    if (maxWidth <= 0.0f)
    {
        return {};
    }
    if (measureTextWidth(font, text, size) <= maxWidth)
    {
        return text;
    }

    const std::string suffix = "...";
    if (measureTextWidth(font, suffix, size) > maxWidth)
    {
        return {};
    }

    std::string shortened = text;
    while (!shortened.empty() &&
           measureTextWidth(font, shortened + suffix, size) > maxWidth)
    {
        shortened.pop_back();
    }
    return shortened + suffix;
}

} // namespace

void setDensity(float value)
{
    g_density = std::clamp(value, 0.5f, 3.0f);
}

float density()
{
    return g_density;
}

unsigned int fontSize(unsigned int designSize)
{
    float value = static_cast<float>(designSize) * g_density;
    // The smallest labels were the ones that looked blurry on a 125% display.
    // A modest boost keeps their stroke weight above the anti-aliasing floor.
    if (designSize <= 11)
    {
        value *= 1.12f;
    }
    return static_cast<unsigned int>(std::max(1.0f, std::round(value)));
}

float pixel(float designUnits)
{
    if (designUnits <= 0.0f)
    {
        return 0.0f;
    }
    return std::max(1.0f, std::round(designUnits * g_density));
}

void roundedRect(sf::RenderTarget& target, const Rect& rect, float radius, sf::Color fill)
{
    if (rect.width <= 0.0f || rect.height <= 0.0f)
    {
        return;
    }
    drawRoundedAt(target, rect, radius, fill);
}

void panel(sf::RenderTarget& target, const Rect& rect, sf::Color fill, sf::Color border,
           float radius)
{
    if (rect.width <= 0.0f || rect.height <= 0.0f)
    {
        return;
    }

    // Soft drop shadow, then a one-pixel border, then the panel fill. On the
    // light theme the border carries most of the separation, so the shadow stays
    // very faint.
    const float borderWidth = pixel(1.0f);
    drawRoundedAt(target, {rect.x, rect.y + pixel(2.0f), rect.width, rect.height}, radius,
                  theme::shadow);
    drawRoundedAt(target,
                  {rect.x - borderWidth, rect.y - borderWidth, rect.width + 2.0f * borderWidth,
                   rect.height + 2.0f * borderWidth},
                  radius + borderWidth, border);
    drawRoundedAt(target, rect, radius, fill);
}

void separator(sf::RenderTarget& target, float x, float y, float width, sf::Color color)
{
    sf::RectangleShape line({std::max(width, 0.0f), pixel(1.0f)});
    line.setPosition({std::round(x), std::round(y)});
    line.setFillColor(color);
    target.draw(line);
}

float measureTextWidth(const sf::Font& font, const std::string& text, unsigned int size)
{
    if (text.empty())
    {
        return 0.0f;
    }
    sf::Text probe(font, sf::String(text), fontSize(size));
    return probe.getLocalBounds().size.x;
}

std::string ellipsize(const sf::Font& font, const std::string& text, unsigned int size,
                      float maxWidth)
{
    return makeEllipsis(font, text, size, maxWidth);
}

std::vector<std::string> wrapText(const sf::Font& font, const std::string& text,
                                  unsigned int size, float maxWidth, std::size_t maxLines)
{
    std::vector<std::string> lines;
    if (text.empty() || maxLines == 0 || maxWidth <= 0.0f)
    {
        return lines;
    }

    std::string line;
    std::size_t start = 0;
    while (start <= text.size())
    {
        const std::size_t space = text.find(' ', start);
        const std::string word =
            space == std::string::npos ? text.substr(start) : text.substr(start, space - start);
        if (!word.empty())
        {
            const std::string candidate = line.empty() ? word : line + " " + word;
            if (!line.empty() && measureTextWidth(font, candidate, size) > maxWidth)
            {
                lines.push_back(line);
                line = word;
            }
            else
            {
                line = candidate;
            }
        }

        if (space == std::string::npos)
        {
            break;
        }
        start = space + 1;
    }
    if (!line.empty())
    {
        lines.push_back(line);
    }

    if (lines.size() > maxLines)
    {
        std::string tail = lines[maxLines - 1];
        for (std::size_t i = maxLines; i < lines.size(); ++i)
        {
            tail += " " + lines[i];
        }
        lines[maxLines - 1] = makeEllipsis(font, tail, size, maxWidth);
        lines.resize(maxLines);
    }
    return lines;
}

void text(sf::RenderTarget& target, const sf::Font& font, const std::string& value,
          unsigned int size, const Rect& area, sf::Color color, HAlign horizontal,
          VAlign vertical)
{
    if (value.empty())
    {
        return;
    }

    sf::Text label(font, sf::String(value), fontSize(size));
    label.setFillColor(color);
    const sf::FloatRect bounds = label.getLocalBounds();

    float x = area.x;
    if (horizontal == HAlign::Center)
    {
        x = area.centerX() - bounds.size.x * 0.5f;
    }
    else if (horizontal == HAlign::Right)
    {
        x = area.right() - bounds.size.x;
    }

    float y = area.y;
    if (vertical == VAlign::Middle)
    {
        y = area.centerY() - bounds.size.y * 0.5f;
    }
    else if (vertical == VAlign::Bottom)
    {
        y = area.bottom() - bounds.size.y;
    }

    // Whole-pixel placement keeps every glyph on the same sampling grid, which is
    // what removes the soft, smeared look on a fractional layout position.
    label.setPosition({std::round(x - bounds.position.x), std::round(y - bounds.position.y)});
    target.draw(label);
}

void textElided(sf::RenderTarget& target, const sf::Font& font, const std::string& value,
                unsigned int size, const Rect& area, sf::Color color, HAlign horizontal,
                VAlign vertical)
{
    text(target, font, makeEllipsis(font, value, size, area.width), size, area, color, horizontal,
         vertical);
}

void pill(sf::RenderTarget& target, const sf::Font& font, const std::string& label, const Rect& area,
          sf::Color fill, sf::Color textColor, unsigned int textSize)
{
    roundedRect(target, area, area.height * 0.5f, fill);
    text(target, font, label, textSize, area, textColor, HAlign::Center, VAlign::Middle);
}

void trendArrow(sf::RenderTarget& target, float centerX, float centerY, bool up, sf::Color color)
{
    const float reach = pixel(4.0f);
    const float base = pixel(3.0f);
    sf::ConvexShape arrow(3);
    if (up)
    {
        arrow.setPoint(0, {centerX, centerY - reach});
        arrow.setPoint(1, {centerX - reach, centerY + base});
        arrow.setPoint(2, {centerX + reach, centerY + base});
    }
    else
    {
        arrow.setPoint(0, {centerX, centerY + reach});
        arrow.setPoint(1, {centerX - reach, centerY - base});
        arrow.setPoint(2, {centerX + reach, centerY - base});
    }
    arrow.setFillColor(color);
    target.draw(arrow);
}

void polyline(sf::RenderTarget& target, const std::vector<sf::Vector2f>& points, sf::Color color,
              float thickness)
{
    if (points.empty())
    {
        return;
    }

    const float lineWidth = pixel(thickness);

    if (points.size() == 1)
    {
        sf::CircleShape dot(lineWidth * 0.5f);
        dot.setOrigin({lineWidth * 0.5f, lineWidth * 0.5f});
        dot.setPosition(points.front());
        dot.setFillColor(color);
        target.draw(dot);
        return;
    }

    const float half = lineWidth * 0.5f;
    sf::VertexArray strip(sf::PrimitiveType::TriangleStrip, points.size() * 2);

    for (std::size_t i = 0; i < points.size(); ++i)
    {
        sf::Vector2f direction;
        if (i == 0)
        {
            direction = normalise(points[1] - points[0]);
        }
        else if (i + 1 == points.size())
        {
            direction = normalise(points[i] - points[i - 1]);
        }
        else
        {
            const sf::Vector2f before = normalise(points[i] - points[i - 1]);
            const sf::Vector2f after = normalise(points[i + 1] - points[i]);
            direction = normalise(before + after);
            if (direction.x == 0.0f && direction.y == 0.0f)
            {
                direction = before;
            }
        }

        const sf::Vector2f normal{-direction.y * half, direction.x * half};
        strip[i * 2].position = points[i] + normal;
        strip[i * 2].color = color;
        strip[i * 2 + 1].position = points[i] - normal;
        strip[i * 2 + 1].color = color;
    }

    target.draw(strip);
}

void areaUnderLine(sf::RenderTarget& target, const std::vector<sf::Vector2f>& points,
                   float baselineY, sf::Color topColor, sf::Color bottomColor)
{
    if (points.size() < 2)
    {
        return;
    }

    sf::VertexArray area(sf::PrimitiveType::TriangleStrip, points.size() * 2);
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        area[i * 2].position = {points[i].x, baselineY};
        area[i * 2].color = bottomColor;
        area[i * 2 + 1].position = points[i];
        area[i * 2 + 1].color = topColor;
    }
    target.draw(area);
}

void sparkline(sf::RenderTarget& target, const Rect& area, const std::vector<double>& values,
               sf::Color color)
{
    if (values.empty() || area.width <= 0.0f || area.height <= 0.0f)
    {
        return;
    }

    const auto [minimum, maximum] = std::minmax_element(values.begin(), values.end());
    const float pad = pixel(2.0f);
    const float top = area.y + pad;
    const float bottom = area.bottom() - pad;

    std::vector<sf::Vector2f> points;
    points.reserve(values.size());
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        const float x = values.size() == 1
                            ? area.centerX()
                            : area.x + area.width * static_cast<float>(i) /
                                            static_cast<float>(values.size() - 1);
        const float y = mapToRange(values[i], *minimum, *maximum, bottom, top);
        points.push_back({x, y});
    }

    if (points.size() >= 2)
    {
        areaUnderLine(target, points, area.bottom(), sf::Color(color.r, color.g, color.b, 42),
                      sf::Color(color.r, color.g, color.b, 0));
        polyline(target, points, color, 1.6f);
    }
    else
    {
        polyline(target, points, color, 1.6f);
    }
}

void scrollbar(sf::RenderTarget& target, const Rect& area, int itemCount, int visibleRows,
               int scroll)
{
    if (visibleRows <= 0 || itemCount <= visibleRows || area.height <= 0.0f)
    {
        return;
    }

    const float trackWidth = pixel(3.0f);
    const float trackX = area.right() - pixel(4.0f);
    const float radius = pixel(1.5f);
    roundedRect(target, {trackX, area.y, trackWidth, area.height}, radius, theme::borderSoft);

    const float fraction = static_cast<float>(visibleRows) / static_cast<float>(itemCount);
    const float thumbHeight = std::max(pixel(24.0f), area.height * fraction);
    const int maxOffset = itemCount - visibleRows;
    const float travel = area.height - thumbHeight;
    const float thumbY =
        area.y + (maxOffset > 0 ? travel * static_cast<float>(scroll) / static_cast<float>(maxOffset)
                                : 0.0f);

    roundedRect(target, {trackX, thumbY, trackWidth, thumbHeight}, radius, theme::textDim);
}

float mapToRange(double value, double minimum, double maximum, float low, float high)
{
    if (maximum - minimum <= 0.000000001)
    {
        return (low + high) * 0.5f;
    }
    const double factor = (value - minimum) / (maximum - minimum);
    return low + static_cast<float>(factor) * (high - low);
}

sf::FloatRect toFloatRect(const Rect& rect)
{
    return sf::FloatRect({rect.x, rect.y}, {rect.width, rect.height});
}

} // namespace draw
} // namespace ui
} // namespace marketlab

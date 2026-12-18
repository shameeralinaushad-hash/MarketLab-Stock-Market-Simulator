#pragma once

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include <SFML/Graphics.hpp>

#include "ui/DashboardModel.hpp"
#include "ui/Draw.hpp"
#include "ui/Layout.hpp"
#include "ui/UiFonts.hpp"

namespace marketlab
{
namespace ui
{

/// Light-theme palette for one sector: a readable text/outline colour and a
/// translucent tint used for pills and unselected graph nodes. The sector strings
/// match the `sector` column of `data/market/instruments.csv`.
struct SectorPalette
{
    sf::Color accent;
    sf::Color soft;
};

inline sf::Color tintOf(sf::Color color, unsigned int alpha)
{
    return sf::Color(color.r, color.g, color.b, static_cast<std::uint8_t>(alpha));
}

inline SectorPalette sectorPalette(const std::string& sector)
{
    if (sector == "Technology")
    {
        return {sf::Color(0x25, 0x63, 0xEB), tintOf(sf::Color(0x25, 0x63, 0xEB), 26)};
    }
    if (sector == "Semiconductors")
    {
        return {sf::Color(0x7C, 0x3A, 0xED), tintOf(sf::Color(0x7C, 0x3A, 0xED), 26)};
    }
    if (sector == "Communication Services")
    {
        return {sf::Color(0x08, 0x91, 0xB2), tintOf(sf::Color(0x08, 0x91, 0xB2), 28)};
    }
    if (sector == "Financials")
    {
        return {sf::Color(0x0F, 0x76, 0x6E), tintOf(sf::Color(0x0F, 0x76, 0x6E), 28)};
    }
    if (sector == "Energy")
    {
        return {sf::Color(0xB4, 0x53, 0x09), tintOf(sf::Color(0xB4, 0x53, 0x09), 28)};
    }
    if (sector == "Healthcare")
    {
        return {sf::Color(0xBE, 0x18, 0x5D), tintOf(sf::Color(0xBE, 0x18, 0x5D), 26)};
    }
    if (sector == "Consumer Discretionary")
    {
        return {sf::Color(0xEA, 0x58, 0x0C), tintOf(sf::Color(0xEA, 0x58, 0x0C), 26)};
    }
    if (sector == "Consumer Staples")
    {
        return {sf::Color(0xDB, 0x27, 0x77), tintOf(sf::Color(0xDB, 0x27, 0x77), 26)};
    }
    if (sector == "Industrials")
    {
        return {sf::Color(0x47, 0x55, 0x69), tintOf(sf::Color(0x47, 0x55, 0x69), 28)};
    }
    if (sector == "Commodities")
    {
        return {sf::Color(0x93, 0x33, 0xEA), tintOf(sf::Color(0x93, 0x33, 0xEA), 26)};
    }
    if (sector == "Index")
    {
        return {sf::Color(0xA8, 0x6C, 0x12), tintOf(sf::Color(0xA8, 0x6C, 0x12), 34)};
    }
    return {sf::Color(0x5D, 0x69, 0x7C), tintOf(sf::Color(0x5D, 0x69, 0x7C), 26)};
}

/// Width a sector tag needs to show `sector` without truncation. Callers clamp
/// this against the available column width, so long names degrade gracefully.
inline float sectorTagWidth(const sf::Font& font, const std::string& sector,
                            unsigned int textSize = 7)
{
    if (sector.empty())
    {
        return 0.0f;
    }
    return draw::measureTextWidth(font, sector, textSize) + draw::pixel(10.0f);
}

/// Small coloured pill displaying the proper sector name. Uses an elided text
/// run so a narrow row never lets the label escape its pill.
inline void drawSectorTag(sf::RenderTarget& target, const UiFonts& fonts,
                          const std::string& sector, const Rect& area,
                          unsigned int textSize = 7)
{
    if (sector.empty() || area.width <= 1.0f || area.height <= 1.0f)
    {
        return;
    }

    const SectorPalette palette = sectorPalette(sector);
    draw::roundedRect(target, area, area.height * 0.5f, palette.soft);
    draw::textElided(target, fonts.medium(), sector, textSize,
                     area.inset(draw::pixel(4.0f), 0.0f), palette.accent, draw::HAlign::Center,
                     draw::VAlign::Middle);
}

/// The label attached to an instrument row. Index and commodity rows already
/// carry a proper sector string in the snapshot ("Index" / "Commodities"); the
/// fallbacks keep hand-built test rows sensible.
inline std::string sectorLabelFor(const MarketRowModel& row)
{
    if (!row.sector.empty())
    {
        return row.sector;
    }
    if (row.isIndex)
    {
        return "Index";
    }
    if (row.isCommodity)
    {
        return "Commodities";
    }
    return {};
}

/// Canvas position of a sector-graph node. Model coordinates are normalized to
/// the canvas with a margin built in, so the hit test and the renderer share one
/// mapping.
inline sf::Vector2f sectorNodeCenter(const Rect& canvas, const SectorNodeModel& node)
{
    return {std::round(canvas.x + node.x * canvas.width),
            std::round(canvas.y + node.y * canvas.height)};
}

inline float sectorNodeRadius()
{
    return draw::pixel(9.0f);
}

/// Index of the node under a point, or -1 when the point misses every node.
inline int sectorNodeIndexAt(const Rect& canvas, const std::vector<SectorNodeModel>& nodes,
                             float x, float y)
{
    const float hitRadius = std::max(draw::pixel(15.0f), sectorNodeRadius() + draw::pixel(4.0f));
    for (std::size_t i = 0; i < nodes.size(); ++i)
    {
        const sf::Vector2f center = sectorNodeCenter(canvas, nodes[i]);
        const float dx = x - center.x;
        const float dy = y - center.y;
        if (dx * dx + dy * dy <= hitRadius * hitRadius)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

} // namespace ui
} // namespace marketlab

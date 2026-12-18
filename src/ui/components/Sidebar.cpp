#include "ui/components/Sidebar.hpp"

#include <cmath>
#include <string>

#include "ui/Draw.hpp"
#include "ui/Formatting.hpp"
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


void drawNavIcon(sf::RenderTarget& target, NavItem item, float centerX, float centerY,
                 sf::Color color)
{
    switch (item)
    {
    case NavItem::Dashboard:
    {
        for (int row = 0; row < 2; ++row)
        {
            for (int column = 0; column < 2; ++column)
            {
                sf::RectangleShape tile({P(5.0f), P(5.0f)});
                tile.setPosition({centerX - P(6.0f) + static_cast<float>(column) * P(7.0f),
                                  centerY - P(6.0f) + static_cast<float>(row) * P(7.0f)});
                tile.setFillColor(color);
                target.draw(tile);
            }
        }
        break;
    }
    case NavItem::Markets:
    {
        const float heights[3] = {P(6.0f), P(11.0f), P(8.0f)};
        for (int i = 0; i < 3; ++i)
        {
            sf::RectangleShape bar({P(3.0f), heights[i]});
            bar.setPosition({centerX - P(5.0f) + static_cast<float>(i) * P(4.5f), centerY + P(6.0f) - heights[i]});
            bar.setFillColor(color);
            target.draw(bar);
        }
        break;
    }
    case NavItem::Portfolio:
    {
        sf::CircleShape ring(P(7.0f));
        ring.setOrigin({P(7.0f), P(7.0f)});
        ring.setPosition({centerX, centerY});
        ring.setFillColor(sf::Color::Transparent);
        ring.setOutlineThickness(P(1.6f));
        ring.setOutlineColor(color);
        target.draw(ring);

        sf::CircleShape core(P(2.6f));
        core.setOrigin({P(2.6f), P(2.6f)});
        core.setPosition({centerX, centerY});
        core.setFillColor(color);
        target.draw(core);
        break;
    }
    case NavItem::TradeHistory:
    {
        for (int i = 0; i < 3; ++i)
        {
            sf::RectangleShape line({i == 2 ? P(8.0f) : P(12.0f), P(1.6f)});
            line.setPosition({centerX - P(6.0f), centerY - P(5.0f) + static_cast<float>(i) * P(5.0f)});
            line.setFillColor(color);
            target.draw(line);
        }
        break;
    }
    case NavItem::Signals:
    {
        // A tiny decision tree: one root branching into two outcomes, with the
        // right-hand outcome filled to suggest BUY vs SELL.
        const sf::Vector2f root{centerX, centerY - P(5.0f)};
        const sf::Vector2f left{centerX - P(5.5f), centerY + P(5.0f)};
        const sf::Vector2f right{centerX + P(5.5f), centerY + P(5.0f)};

        const auto link = [&](const sf::Vector2f& from, const sf::Vector2f& to) {
            const float dx = to.x - from.x;
            const float dy = to.y - from.y;
            const float length = std::sqrt(dx * dx + dy * dy);
            sf::RectangleShape line({length, P(1.4f)});
            line.setOrigin({0.0f, P(0.7f)});
            line.setPosition(from);
            line.setRotation(sf::degrees(std::atan2(dy, dx) * 180.0f / 3.14159265f));
            line.setFillColor(color);
            target.draw(line);
        };
        link(root, left);
        link(root, right);

        sf::CircleShape top(P(2.8f));
        top.setOrigin({P(2.8f), P(2.8f)});
        top.setPosition(root);
        top.setFillColor(color);
        target.draw(top);

        sf::CircleShape bottomLeft(P(2.6f));
        bottomLeft.setOrigin({P(2.6f), P(2.6f)});
        bottomLeft.setPosition(left);
        bottomLeft.setFillColor(sf::Color::Transparent);
        bottomLeft.setOutlineThickness(P(1.4f));
        bottomLeft.setOutlineColor(color);
        target.draw(bottomLeft);

        sf::CircleShape bottomRight(P(2.6f));
        bottomRight.setOrigin({P(2.6f), P(2.6f)});
        bottomRight.setPosition(right);
        bottomRight.setFillColor(color);
        target.draw(bottomRight);
        break;
    }
    case NavItem::SectorGraph:
    {
        const float leftX = centerX - P(5.0f);
        const float rightX = centerX + P(5.0f);
        const float topY = centerY - P(4.0f);
        const float bottomY = centerY + P(5.0f);

        const auto link = [&](float x1, float y1, float x2, float y2) {
            const float dx = x2 - x1;
            const float dy = y2 - y1;
            const float length = std::sqrt(dx * dx + dy * dy);
            sf::RectangleShape line({length, P(1.4f)});
            line.setOrigin({0.0f, P(0.7f)});
            line.setPosition({x1, y1});
            line.setRotation(sf::degrees(std::atan2(dy, dx) * 180.0f / 3.14159265f));
            line.setFillColor(color);
            target.draw(line);
        };
        link(leftX, topY, rightX, topY);
        link(leftX, topY, centerX, bottomY);
        link(rightX, topY, centerX, bottomY);

        const sf::Vector2f points[3] = {{leftX, topY}, {rightX, topY}, {centerX, bottomY}};
        for (const sf::Vector2f& point : points)
        {
            sf::CircleShape node(P(3.2f));
            node.setOrigin({P(3.2f), P(3.2f)});
            node.setPosition(point);
            node.setFillColor(color);
            target.draw(node);
        }
        break;
    }
    case NavItem::Settings:
    {
        sf::CircleShape ring(P(6.5f));
        ring.setOrigin({P(6.5f), P(6.5f)});
        ring.setPosition({centerX, centerY});
        ring.setFillColor(sf::Color::Transparent);
        ring.setOutlineThickness(P(1.6f));
        ring.setOutlineColor(color);
        target.draw(ring);

        for (int i = 0; i < 4; ++i)
        {
            const float angle = static_cast<float>(i) * P(90.0f) * P(3.14159265f) / P(180.0f);
            sf::RectangleShape spoke({P(1.6f), P(3.0f)});
            spoke.setOrigin({0.8f, P(1.5f)});
            spoke.setPosition({centerX + std::cos(angle) * P(7.5f), centerY + std::sin(angle) * P(7.5f)});
            spoke.setRotation(sf::degrees(static_cast<float>(i) * 90.0f));
            spoke.setFillColor(color);
            target.draw(spoke);
        }
        break;
    }
    }
}

} // namespace

void drawSidebar(sf::RenderTarget& target, const NavLayout& layout, const AppUiState& state,
                 const UiFonts& fonts, const DashboardModel& model)
{
    // Background and right edge.
    sf::RectangleShape background({layout.sidebar.width, layout.sidebar.height});
    background.setPosition({layout.sidebar.x, layout.sidebar.y});
    background.setFillColor(theme::sidebar);
    target.draw(background);

    draw::separator(target, layout.sidebar.right() - P(1.0f), 0.0f, P(1.0f), theme::border);

    // --- Brand mark --------------------------------------------------------
    const float markSize = P(38.0f);
    const float markY = layout.logo.centerY() - markSize * 0.5f;
    draw::roundedRect(target, {layout.logo.x, markY, markSize, markSize}, P(10.0f), theme::accent);
    draw::text(target, fonts.semibold(), "M", 20,
               {layout.logo.x, markY, markSize, markSize}, theme::onAccent, draw::HAlign::Center,
               draw::VAlign::Middle);

    draw::text(target, fonts.semibold(), "MarketLab", 16,
               {layout.logo.x + markSize + P(12.0f), layout.logo.y + P(4.0f), P(150.0f), P(22.0f)},
               theme::textPrimary);
    draw::text(target, fonts.medium(), "PAPER TERMINAL", 9,
               {layout.logo.x + markSize + P(12.0f), layout.logo.y + P(26.0f), P(150.0f), P(14.0f)},
               theme::textDim);

    // --- Section label -----------------------------------------------------
    draw::text(target, fonts.medium(), "WORKSPACE", 9,
               {layout.navItems[0].x + P(12.0f), layout.navItems[0].y - P(20.0f),
                layout.navItems[0].width, P(12.0f)},
               theme::textDim);

    // --- Navigation items --------------------------------------------------
    for (int i = 0; i < kNavItemCount; ++i)
    {
        const NavItem item = static_cast<NavItem>(i);
        const Rect& itemRect = layout.navItems[i];
        const bool selected = state.selectedNav == item;
        const bool hovered = state.hoveredNav == i;

        if (selected)
        {
            draw::roundedRect(target, itemRect, P(9.0f), theme::accentSoft);
            draw::roundedRect(target, {itemRect.x, itemRect.y + P(11.0f), P(3.0f), itemRect.height - P(22.0f)},
                              P(1.5f), theme::accent);
        }
        else if (hovered)
        {
            draw::roundedRect(target, itemRect, P(9.0f), theme::surfaceHover);
        }

        const sf::Color itemColor = selected ? theme::accent
                                             : (hovered ? theme::textPrimary : theme::textMuted);
        drawNavIcon(target, item, itemRect.x + P(22.0f), itemRect.centerY(), itemColor);

        draw::text(target, selected ? fonts.medium() : fonts.regular(), navItemTitle(item), 13,
                   {itemRect.x + P(42.0f), itemRect.y, itemRect.width - P(50.0f), itemRect.height},
                   selected ? theme::textPrimary : (hovered ? theme::textPrimary : theme::textSecondary),
                   draw::HAlign::Left, draw::VAlign::Middle);
    }

    // --- Data snapshot footer ---------------------------------------------
    draw::panel(target, layout.footer, theme::background, theme::border, P(10.0f));

    sf::CircleShape statusDot(P(3.0f));
    statusDot.setOrigin({P(3.0f), P(3.0f)});
    statusDot.setPosition({layout.footer.x + P(16.0f), layout.footer.y + P(18.0f)});
    statusDot.setFillColor(model.marketLoaded ? theme::warning : theme::negative);
    target.draw(statusDot);

    draw::text(target, fonts.medium(), "DATA SNAPSHOT", 9,
               {layout.footer.x + P(26.0f), layout.footer.y + P(11.0f), layout.footer.width - P(38.0f), P(14.0f)},
               theme::textMuted);

    const std::string asOf = model.asOfDate.empty() ? "Not available" : formatDateLong(model.asOfDate);
    draw::textElided(target, fonts.medium(), asOf, 11,
                     {layout.footer.x + P(16.0f), layout.footer.y + P(30.0f),
                      layout.footer.width - P(32.0f), P(16.0f)},
                     theme::textPrimary);

    draw::separator(target, layout.footer.x + P(16.0f), layout.footer.y + P(54.0f),
                    layout.footer.width - P(32.0f));

    draw::text(target, fonts.regular(), "Historical prices, not live", 9,
               {layout.footer.x + P(16.0f), layout.footer.y + P(63.0f), layout.footer.width - P(32.0f), P(12.0f)},
               theme::textMuted);

    const std::string counts =
        model.marketLoaded
            ? (std::to_string(model.instrumentCount) + " instruments | " +
               std::to_string(model.priceRecordCount) + " closes")
            : std::string("Market data not loaded");
    draw::textElided(target, fonts.regular(), counts, 9,
                     {layout.footer.x + P(16.0f), layout.footer.y + P(80.0f),
                      layout.footer.width - P(32.0f), P(12.0f)},
                     theme::textDim);

    draw::text(target, fonts.regular(), "MarketLab v0.4", 8,
               {layout.footer.x, layout.footer.bottom() + P(8.0f), layout.footer.width, P(12.0f)},
               theme::textDim, draw::HAlign::Center);
}

} // namespace components
} // namespace ui
} // namespace marketlab

#include "ui/components/TopBar.hpp"

#include <algorithm>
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


void drawSearchIcon(sf::RenderTarget& target, float centerX, float centerY, sf::Color color)
{
    sf::CircleShape lens(P(5.5f));
    lens.setOrigin({P(5.5f), P(5.5f)});
    lens.setPosition({centerX, centerY - P(1.0f)});
    lens.setFillColor(sf::Color::Transparent);
    lens.setOutlineThickness(P(1.4f));
    lens.setOutlineColor(color);
    target.draw(lens);

    sf::RectangleShape handle({P(1.4f), P(5.0f)});
    handle.setOrigin({0.7f, 0.0f});
    handle.setPosition({centerX + P(4.0f), centerY + P(3.0f)});
    handle.setRotation(sf::degrees(45.0f));
    handle.setFillColor(color);
    target.draw(handle);
}

void drawClearIcon(sf::RenderTarget& target, const Rect& rect, bool hovered)
{
    if (hovered)
    {
        draw::roundedRect(target, rect, P(5.0f), theme::surfaceHover);
    }

    const float cx = rect.centerX();
    const float cy = rect.centerY();
    const sf::Color color = hovered ? theme::textPrimary : theme::textMuted;
    for (int i = 0; i < 2; ++i)
    {
        sf::RectangleShape line({P(8.0f), P(1.3f)});
        line.setOrigin({P(4.0f), 0.65f});
        line.setPosition({cx, cy});
        line.setRotation(sf::degrees(i == 0 ? 45.0f : -45.0f));
        line.setFillColor(color);
        target.draw(line);
    }
}

} // namespace

void drawTopBar(sf::RenderTarget& target, const TopBarLayout& layout, const UiFonts& fonts,
                NavItem page, const DashboardModel& model, bool accountRestoreFailed,
                const std::string& searchQuery, bool searchFocused, bool searchClearHovered,
                bool showSearch)
{
    // Background and lower edge.
    sf::RectangleShape background({layout.bar.width, layout.bar.height});
    background.setPosition({layout.bar.x, layout.bar.y});
    background.setFillColor(theme::topBar);
    target.draw(background);
    draw::separator(target, layout.bar.x, layout.bar.bottom() - P(1.0f), layout.bar.width,
                    theme::border);

    // --- Page title --------------------------------------------------------
    draw::text(target, fonts.semibold(), navItemTitle(page), 17,
               {layout.title.x, layout.title.y + P(7.0f), layout.title.width, P(23.0f)},
               theme::textPrimary);

    // The subtitle may use the space between the title and the search field.
    const float subtitleWidth = std::max(P(120.0f), layout.search.x - layout.title.x - P(24.0f));
    draw::textElided(target, fonts.regular(), navItemSubtitle(page), 10,
                     {layout.title.x, layout.title.y + P(31.0f), subtitleWidth, P(14.0f)},
                     theme::textMuted);

    // --- Search field ------------------------------------------------------
    // The market explorer owns its own (larger) search box, so the global field
    // is only drawn on the other four pages.
    if (showSearch)
    {
        draw::roundedRect(target, layout.search, P(9.0f),
                          searchFocused ? theme::accent : theme::border);
        draw::roundedRect(target, layout.search.inset(P(1.0f)), P(8.0f), theme::surface);

        drawSearchIcon(target, layout.search.x + P(16.0f), layout.search.centerY(),
                       searchFocused ? theme::accent : theme::textMuted);

        const bool hasQuery = !searchQuery.empty();
        const float hintWidth = (!hasQuery && !searchFocused) ? P(52.0f) : 0.0f;
        const float trailing = hasQuery ? P(24.0f) : 0.0f;
        draw::textElided(target, fonts.regular(),
                         hasQuery ? searchQuery : "Search markets", 10,
                         {layout.search.x + P(30.0f), layout.search.y,
                          layout.search.width - P(42.0f) - hintWidth - trailing,
                          layout.search.height},
                         hasQuery ? theme::textPrimary : theme::textDim, draw::HAlign::Left,
                         draw::VAlign::Middle);

        if (searchFocused)
        {
            const float textWidth =
                std::min(draw::measureTextWidth(fonts.regular(),
                                                hasQuery ? searchQuery
                                                         : std::string("Search markets"),
                                                10),
                         layout.search.width - P(46.0f) - trailing);
            sf::RectangleShape caret({P(1.4f), P(15.0f)});
            caret.setPosition({layout.search.x + P(30.0f) + textWidth + P(2.0f),
                               layout.search.centerY() - P(7.5f)});
            caret.setFillColor(theme::accent);
            target.draw(caret);
        }
        else if (hintWidth > 0.0f)
        {
            const Rect hint{layout.search.right() - P(12.0f) - hintWidth,
                            layout.search.centerY() - P(9.0f), hintWidth, P(18.0f)};
            draw::roundedRect(target, hint, P(5.0f), theme::background);
            draw::text(target, fonts.medium(), "CTRL K", 7, hint, theme::textDim,
                       draw::HAlign::Center, draw::VAlign::Middle);
        }

        if (hasQuery)
        {
            drawClearIcon(target, topSearchClearRect(layout.search), searchClearHovered);
        }
    }

    // --- Market status -----------------------------------------------------
    draw::roundedRect(target, layout.status, P(9.0f), theme::border);
    draw::roundedRect(target, layout.status.inset(P(1.0f)), P(8.0f), theme::background);

    sf::Color dotColor = theme::warning;
    std::string statusTitle = "Historical data";
    std::string statusDetail =
        model.asOfDate.empty() ? "No session date" : ("As of " + formatDateShort(model.asOfDate));

    if (!model.marketLoaded)
    {
        dotColor = theme::negative;
        statusTitle = "No market data";
        statusDetail = "Check data/market";
    }
    else if (accountRestoreFailed)
    {
        dotColor = theme::negative;
        statusTitle = "Account not saved";
        statusDetail = "See console output";
    }

    sf::CircleShape statusDot(P(3.5f));
    statusDot.setOrigin({P(3.5f), P(3.5f)});
    statusDot.setPosition({layout.status.x + P(14.0f), layout.status.centerY()});
    statusDot.setFillColor(dotColor);
    target.draw(statusDot);

    draw::textElided(target, fonts.medium(), statusTitle, 9,
                     {layout.status.x + P(26.0f), layout.status.y + P(5.0f),
                      layout.status.width - P(34.0f), P(12.0f)},
                     theme::textSecondary);
    draw::textElided(target, fonts.regular(), statusDetail, 9,
                     {layout.status.x + P(26.0f), layout.status.y + P(18.0f),
                      layout.status.width - P(34.0f), P(12.0f)},
                     theme::textMuted);

    // --- Account chip ------------------------------------------------------
    draw::roundedRect(target, layout.account, P(10.0f), theme::border);
    draw::roundedRect(target, layout.account.inset(P(1.0f)), P(9.0f), theme::surface);

    sf::CircleShape avatar(P(14.0f));
    avatar.setOrigin({P(14.0f), P(14.0f)});
    avatar.setPosition({layout.account.x + P(23.0f), layout.account.centerY()});
    avatar.setFillColor(theme::accentSoft);
    target.draw(avatar);

    draw::text(target, fonts.semibold(), "P", 12,
               {layout.account.x + P(9.0f), layout.account.y, P(28.0f), layout.account.height},
               theme::accent, draw::HAlign::Center, draw::VAlign::Middle);

    draw::textElided(target, fonts.medium(), "Paper account", 10,
                     {layout.account.x + P(44.0f), layout.account.y + P(6.0f),
                      layout.account.width - P(52.0f), P(14.0f)},
                     theme::textSecondary);
    draw::textElided(target, fonts.semibold(), formatMoney(model.account.cash), 10,
                     {layout.account.x + P(44.0f), layout.account.y + P(21.0f),
                      layout.account.width - P(52.0f), P(14.0f)},
                     theme::textPrimary);
}

} // namespace components
} // namespace ui
} // namespace marketlab

#include "ui/components/PortfolioPreview.hpp"

#include <algorithm>
#include <string>

#include "ui/Draw.hpp"
#include "ui/Formatting.hpp"
#include "ui/Movement.hpp"
#include "ui/SectorStyle.hpp"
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


struct HoldingColumns
{
    Rect asset;
    Rect shares;
    Rect average;
    Rect value;
    Rect profit;
};

HoldingColumns columnsFor(float left, float width, float y, float height)
{
    HoldingColumns columns;
    columns.asset = {left, y, width * 0.30f, height};
    columns.shares = {left + width * 0.30f, y, width * 0.09f, height};
    columns.average = {left + width * 0.39f, y, width * 0.15f, height};
    columns.value = {left + width * 0.54f, y, width * 0.20f, height};
    columns.profit = {left + width * 0.74f, y, width * 0.26f, height};
    return columns;
}

void drawEmptyState(sf::RenderTarget& target, const Rect& rect, const UiFonts& fonts)
{
    const float top = rect.y + P(76.0f);
    const float centerX = rect.centerX();
    const float centerY = (top + rect.bottom()) * 0.5f;

    sf::CircleShape ring(P(20.0f));
    ring.setOrigin({P(20.0f), P(20.0f)});
    ring.setPosition({centerX, centerY - P(14.0f)});
    ring.setFillColor(sf::Color::Transparent);
    ring.setOutlineThickness(P(1.6f));
    ring.setOutlineColor(theme::border);

    target.draw(ring);

    sf::RectangleShape plusHorizontal({P(12.0f), P(1.6f)});
    plusHorizontal.setOrigin({P(6.0f), 0.8f});
    plusHorizontal.setPosition({centerX, centerY - P(14.0f)});
    plusHorizontal.setFillColor(theme::textDim);
    target.draw(plusHorizontal);

    sf::RectangleShape plusVertical({P(1.6f), P(12.0f)});
    plusVertical.setOrigin({0.8f, P(6.0f)});
    plusVertical.setPosition({centerX, centerY - P(14.0f)});
    plusVertical.setFillColor(theme::textDim);
    target.draw(plusVertical);

    draw::text(target, fonts.medium(), "No open positions", 12,
               {rect.x + P(16.0f), centerY + P(12.0f), rect.width - P(32.0f), P(16.0f)},
               theme::textSecondary, draw::HAlign::Center);

    draw::textElided(target, fonts.regular(),
                     "Your paper holdings will appear here after your first trade.", 9,
                     {rect.x + P(24.0f), centerY + P(31.0f), rect.width - P(48.0f), P(13.0f)},
                     theme::textMuted, draw::HAlign::Center);
}

} // namespace

void drawPortfolioPreview(sf::RenderTarget& target, const Rect& rect, const UiFonts& fonts,
                          const DashboardModel& model)
{
    draw::panel(target, rect, theme::surface, theme::border, P(12.0f));

    draw::text(target, fonts.semibold(), "Portfolio", 14,
               {rect.x + P(16.0f), rect.y + P(12.0f), P(200.0f), P(20.0f)}, theme::textPrimary);
    draw::textElided(target, fonts.regular(), "Open positions at the latest close", 9,
                     {rect.x + P(16.0f), rect.y + P(32.0f), rect.width - P(190.0f), P(13.0f)},
                     theme::textMuted);

    draw::text(target, fonts.semibold(), formatMoney(model.account.invested), 13,
               {rect.right() - P(176.0f), rect.y + P(11.0f), P(160.0f), P(18.0f)}, theme::textPrimary,
               draw::HAlign::Right);
    draw::text(target, fonts.medium(), "MARKET VALUE", 8,
               {rect.right() - P(176.0f), rect.y + P(31.0f), P(160.0f), P(12.0f)}, theme::textDim,
               draw::HAlign::Right);

    draw::separator(target, rect.x + P(16.0f), rect.y + P(52.0f), rect.width - P(32.0f));

    if (model.holdings.empty())
    {
        drawEmptyState(target, rect, fonts);
        return;
    }

    const float left = rect.x + P(16.0f);
    const float width = rect.width - P(32.0f);

    const HoldingColumns header = columnsFor(left, width, rect.y + P(58.0f), P(12.0f));
    draw::text(target, fonts.medium(), "ASSET", 8, header.asset, theme::textDim);
    draw::text(target, fonts.medium(), "QTY", 8, header.shares, theme::textDim,
               draw::HAlign::Right);
    draw::text(target, fonts.medium(), "AVG COST", 8, header.average, theme::textDim,
               draw::HAlign::Right);
    draw::text(target, fonts.medium(), "VALUE", 8, header.value, theme::textDim,
               draw::HAlign::Right);
    draw::text(target, fonts.medium(), "UNREALIZED", 8, header.profit, theme::textDim,
               draw::HAlign::Right);

    draw::separator(target, rect.x + P(16.0f), rect.y + P(72.0f), rect.width - P(32.0f), theme::border);

    const int total = static_cast<int>(model.holdings.size());
    const int visible = std::min(total, 4);
    const float rowsTop = rect.y + P(78.0f);
    const float rowsSpace = std::max(rect.bottom() - rowsTop - P(20.0f), P(18.0f));
    const float rowHeight = std::min(P(36.0f), rowsSpace / static_cast<float>(visible));

    for (int i = 0; i < visible; ++i)
    {
        const HoldingRowModel& holding = model.holdings[static_cast<std::size_t>(i)];
        const float y = rowsTop + static_cast<float>(i) * rowHeight;
        const HoldingColumns columns = columnsFor(left, width, y, rowHeight);

        const float symbolWidth = draw::measureTextWidth(fonts.semibold(), holding.symbol, 10);
        const float maxTag =
            std::max(P(28.0f), columns.asset.width - symbolWidth - P(6.0f));
        const float tagWidth =
            holding.sector.empty()
                ? 0.0f
                : std::min(sectorTagWidth(fonts.medium(), holding.sector), maxTag);
        draw::text(target, fonts.semibold(), holding.symbol, 10,
                   {columns.asset.x, columns.asset.y,
                    columns.asset.width - tagWidth - P(4.0f), columns.asset.height},
                   theme::textPrimary, draw::HAlign::Left, draw::VAlign::Middle);
        if (tagWidth > 0.0f)
        {
            drawSectorTag(target, fonts, holding.sector,
                          {columns.asset.right() - tagWidth,
                           columns.asset.centerY() - P(7.5f), tagWidth, P(15.0f)});
        }
        draw::text(target, fonts.regular(), std::to_string(holding.quantity), 9, columns.shares,
                   theme::textSecondary, draw::HAlign::Right, draw::VAlign::Middle);
        draw::text(target, fonts.regular(), formatPrice(holding.averageCost), 9, columns.average,
                   theme::textSecondary, draw::HAlign::Right, draw::VAlign::Middle);
        draw::text(target, fonts.medium(), formatMoney(holding.marketValue), 9, columns.value,
                   theme::textPrimary, draw::HAlign::Right, draw::VAlign::Middle);
        draw::text(target, fonts.medium(), formatSignedMoney(holding.unrealizedPnL), 9,
                   columns.profit, movementColor(holding.unrealizedPnL, theme::textSecondary),
                   draw::HAlign::Right, draw::VAlign::Middle);

        if (i + 1 < visible)
        {
            draw::separator(target, rect.x + P(20.0f), y + rowHeight - P(1.0f), rect.width - P(40.0f),
                            theme::borderSoft);
        }
    }

    if (total > visible)
    {
        draw::text(target, fonts.regular(), "+" + std::to_string(total - visible) + " more positions",
                   8, {left, rect.bottom() - P(18.0f), width, P(12.0f)}, theme::textDim,
                   draw::HAlign::Right);
    }
}

} // namespace components
} // namespace ui
} // namespace marketlab

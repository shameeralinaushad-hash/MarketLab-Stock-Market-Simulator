#include "ui/components/IndexPanel.hpp"

#include <algorithm>
#include <string>

#include "ui/Draw.hpp"
#include "ui/Formatting.hpp"
#include "ui/Movement.hpp"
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

} // namespace

void drawIndexPanel(sf::RenderTarget& target, const Rect& rect, const UiFonts& fonts,
                    const DashboardModel& model)
{
    draw::panel(target, rect, theme::surface, theme::border, P(12.0f));

    draw::text(target, fonts.semibold(), "Market indices", 14,
               {rect.x + P(16.0f), rect.y + P(12.0f), rect.width - P(130.0f), P(20.0f)},
               theme::textPrimary);
    draw::textElided(target, fonts.regular(), "Latest available close - not tradable", 9,
                     {rect.x + P(16.0f), rect.y + P(32.0f), rect.width - P(130.0f), P(13.0f)},
                     theme::textMuted);

    draw::pill(target, fonts.medium(), "DISPLAY ONLY",
               {rect.right() - P(16.0f) - P(88.0f), rect.y + P(15.0f), P(88.0f), P(18.0f)}, theme::warningSoft,
               theme::warning, 8);

    draw::separator(target, rect.x + P(16.0f), rect.y + P(52.0f), rect.width - P(32.0f));

    if (model.indexRows.empty())
    {
        draw::text(target, fonts.regular(), "Index data not available", 10,
                   {rect.x + P(16.0f), rect.y + P(60.0f), rect.width - P(32.0f),
                    rect.height - P(80.0f)},
                   theme::textDim, draw::HAlign::Center, draw::VAlign::Middle);
        return;
    }

    const float left = rect.x + P(16.0f);
    const float width = rect.width - P(32.0f);
    const float rowsTop = rect.y + P(58.0f);
    const float rowsSpace = std::max(rect.bottom() - rowsTop - P(28.0f), P(30.0f));
    const int count = static_cast<int>(model.indexRows.size());
    const float rowHeight = std::min(P(56.0f), rowsSpace / static_cast<float>(count));
    const bool compact = rowHeight < P(46.0f);

    for (int i = 0; i < count; ++i)
    {
        const IndexRowModel& index = model.indexRows[static_cast<std::size_t>(i)];
        const float y = rowsTop + static_cast<float>(i) * rowHeight;

        const Rect textRect{left, y, width * 0.40f, rowHeight};
        const Rect sparkRect{left + width * 0.42f, y + P(6.0f), width * 0.15f, rowHeight - P(12.0f)};
        const Rect valueRect{left + width * 0.58f, y, width * 0.22f, rowHeight};
        const Rect changeRect{left + width * 0.81f, y, width * 0.19f, rowHeight};

        if (compact)
        {
            draw::text(target, fonts.semibold(), index.symbol, 10, textRect, theme::textPrimary,
                       draw::HAlign::Left, draw::VAlign::Middle);
            draw::text(target, fonts.medium(), formatNumber(index.latest), 10, valueRect,
                       theme::textPrimary, draw::HAlign::Right, draw::VAlign::Middle);
            draw::text(target, fonts.medium(), formatSignedPercent(index.changePercent), 9,
                       changeRect, movementColor(index.change), draw::HAlign::Right,
                       draw::VAlign::Middle);
        }
        else
        {
            draw::text(target, fonts.semibold(), index.symbol, 11,
                       {textRect.x, y + P(9.0f), textRect.width, P(15.0f)}, theme::textPrimary);
            draw::textElided(target, fonts.regular(), index.name, 9,
                             {textRect.x, y + P(29.0f), textRect.width, P(12.0f)}, theme::textMuted);

            draw::text(target, fonts.semibold(), formatNumber(index.latest), 12,
                       {valueRect.x, y + P(8.0f), valueRect.width, P(16.0f)}, theme::textPrimary,
                       draw::HAlign::Right);
            draw::text(target, fonts.medium(), formatSignedPercent(index.changePercent), 8,
                       {changeRect.x, y + P(9.0f), changeRect.width, P(14.0f)},
                       movementColor(index.change), draw::HAlign::Right);
            draw::text(target, fonts.regular(), formatSignedNumber(index.change), 8,
                       {changeRect.x, y + P(27.0f), changeRect.width, P(12.0f)},
                       movementColor(index.change), draw::HAlign::Right);
        }

        draw::sparkline(target, sparkRect, index.sparkline, movementColor(index.change));

        if (i + 1 < count)
        {
            draw::separator(target, rect.x + P(20.0f), y + rowHeight - P(1.0f), rect.width - P(40.0f),
                            theme::borderSoft);
        }
    }

    draw::textElided(target, fonts.regular(), "Index levels are historical points, not quotes.", 8,
                     {rect.x + P(16.0f), rect.bottom() - P(20.0f), rect.width - P(32.0f), P(12.0f)},
                     theme::textDim);
}

} // namespace components
} // namespace ui
} // namespace marketlab

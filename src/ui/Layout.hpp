#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace marketlab
{
namespace ui
{

/// Minimal axis-aligned rectangle used by layout and hit testing. Keeping this
/// independent of SFML lets the headless tests verify the geometry.
struct Rect
{
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;

    float right() const { return x + width; }
    float bottom() const { return y + height; }
    float centerX() const { return x + width * 0.5f; }
    float centerY() const { return y + height * 0.5f; }
    bool contains(float pointX, float pointY) const
    {
        return pointX >= x && pointX <= right() && pointY >= y && pointY <= bottom();
    }

    Rect inset(float amount) const
    {
        return {x + amount, y + amount, width - 2.0f * amount, height - 2.0f * amount};
    }

    Rect inset(float horizontal, float vertical) const
    {
        return {x + horizontal, y + vertical, width - 2.0f * horizontal,
                height - 2.0f * vertical};
    }
};

/// True when two rectangles share any interior area.
inline bool overlaps(const Rect& a, const Rect& b)
{
    return a.x < b.right() && b.x < a.right() && a.y < b.bottom() && b.y < a.bottom();
}

// Window and dashboard spacing, expressed in design units. The layout is
// multiplied by a density factor so the same proportions hold at 100%, 125% and
// 150% Windows scaling instead of rendering 8 px text on a high-DPI monitor.
// The window is clamped to these minimum sizes so panels never collapse or
// overlap at small dimensions.
constexpr float kMinWindowWidth = 1100.0f;
constexpr float kMinWindowHeight = 700.0f;
constexpr float kSidebarWidth = 232.0f;
constexpr float kTopBarHeight = 72.0f;
constexpr float kPagePadding = 24.0f;
constexpr float kGap = 16.0f;

/// The content column stops growing past this design width. On a very wide
/// monitor the extra space becomes balanced side margins instead of panels that
/// stretch until the text looks lost inside them.
constexpr float kMaxContentWidth = 1240.0f;

/// Smallest watchlist row the dashboard will draw before showing fewer
/// instruments. Keeping rows at least this tall keeps the two-line layout legible.
constexpr float kMinMarketRowHeight = 24.0f;

constexpr int kNavItemCount = 7;
constexpr int kMetricCardCount = 4;
constexpr int kMarketRowCount = 8; ///< Maximum dashboard watchlist rows.
constexpr int kSortButtonCount = 3;
constexpr int kSettingsCardCount = 4;
constexpr int kSectorTabCount = 2;
constexpr int kSectorActionButtonCount = 3;
constexpr int kSignalFilterCount = 4; ///< ALL, BUY, HOLD, SELL.

/// Pick the UI density for a window. The monitor DPI sets the preferred scale;
/// the window size caps it so a small window never produces a layout that is
/// smaller than the supported minimum. The result is always at least 1.0 so text
/// never shrinks below the design size.
inline float computeUiScale(float monitorScale, float width, float height)
{
    float scale = std::clamp(monitorScale, 1.0f, 1.5f);
    if (width > 0.0f)
    {
        scale = std::min(scale, width / kMinWindowWidth);
    }
    if (height > 0.0f)
    {
        scale = std::min(scale, height / kMinWindowHeight);
    }
    return std::max(scale, 1.0f);
}

/// Clamp a table scroll offset so at least one row stays visible and the last
/// page cannot scroll past the end. Used by all scrollable screens.
inline int clampScrollOffset(int offset, int visibleRows, int itemCount)
{
    const int maxOffset = visibleRows > 0 ? std::max(0, itemCount - visibleRows) : 0;
    if (offset < 0)
    {
        return 0;
    }
    return offset > maxOffset ? maxOffset : offset;
}

/// Index of the row under a point, or -1 when the point is outside the table.
inline int rowIndexAt(const Rect& area, float rowHeight, int scroll, float pointX, float pointY)
{
    if (rowHeight <= 0.0f || !area.contains(pointX, pointY))
    {
        return -1;
    }
    const int visibleIndex = static_cast<int>((pointY - area.y) / rowHeight);
    return scroll + visibleIndex;
}


struct NavLayout
{
    Rect sidebar;
    Rect logo;
    Rect navItems[kNavItemCount];
    Rect footer;
};

struct TopBarLayout
{
    Rect bar;
    Rect title;
    Rect search;
    Rect status;
    Rect account;
};

/// Hit area of the clear "x" inside the top-bar search field. It is derived from
/// the field height so it scales with the rest of the UI. It matches the padded
/// control used by the market explorer so both searches behave the same.
inline Rect topSearchClearRect(const Rect& search)
{
    const float size = std::max(16.0f, search.height * 0.52f);
    return {search.right() - size - 8.0f, search.centerY() - size * 0.5f, size, size};
}

struct DashboardLayout
{
    Rect content;
    Rect cards[kMetricCardCount];
    Rect marketPanel;
    Rect marketHeader;
    Rect marketRows[kMarketRowCount];
    int marketRowCount = 0; ///< Rows that fit at the current window height.
    Rect marketFooter;
    Rect chartPanel;
    Rect portfolioPanel;
    Rect indexPanel;
};

struct MarketsLayout
{
    Rect listPanel;
    Rect search;
    Rect searchClear;
    Rect sortButtons[kSortButtonCount];
    Rect listHeader;
    Rect listArea;
    Rect listFooter;
    float rowHeight = 0.0f;
    int visibleRows = 0;

    Rect chartPanel;
    Rect ticketPanel;
    Rect quantityBox;
    Rect quantityMinus;
    Rect quantityPlus;
    Rect buyButton;
    Rect sellButton;
    Rect confirmButton;
    Rect cancelButton;
    Rect messageArea;
};

struct PortfolioLayout
{
    Rect cards[kMetricCardCount];
    Rect performancePanel;
    Rect holdingsPanel;
    Rect holdingsHeader;
    Rect holdingsColumns;
    Rect holdingsArea;
    Rect holdingsFooter;
    Rect browseButton;
    float rowHeight = 0.0f;
    int visibleRows = 0;
};

struct HistoryLayout
{
    Rect panel;
    Rect header;
    Rect columns;
    Rect rowsArea;
    Rect footer;
    Rect browseButton;
    float rowHeight = 0.0f;
    int visibleRows = 0;
};

struct SettingsLayout
{
    Rect updatePanel;  ///< Full-width "Market data updates" action strip.
    Rect updateButton; ///< Speeds up the on-demand downloader + reload.
    Rect cards[kSettingsCardCount];
};

/// Sector Graph page. The left panel is shared by the Graph and Sector List
/// tabs; the right panel always shows the selected instrument, the three
/// traversal actions and the ordered traversal result.
struct SectorGraphLayout
{
    Rect panel;
    Rect sidePanel;
    Rect tabs[kSectorTabCount];
    Rect graphCanvas;
    Rect graphFooter;
    Rect listHeader;
    Rect listArea;
    Rect listFooter;
    Rect actionButtons[kSectorActionButtonCount];
    float listRowHeight = 0.0f;
    int listVisibleRows = 0;
};

/// Signals page. The left panel lists every asset (filtered by outcome) and
/// the right panel explains the selected asset's decision-tree path.
struct SignalsLayout
{
    Rect panel;
    Rect sidePanel;
    Rect tabs[kSignalFilterCount];
    Rect listHeader;
    Rect listArea;
    Rect listFooter;
    Rect openButton; ///< Jump to the Markets page for the selected asset.
    float rowHeight = 0.0f;
    int visibleRows = 0;
};

struct AppLayout
{
    float width = 0.0f;
    float height = 0.0f;
    float scale = 1.0f; ///< Physical pixels per design unit.
    NavLayout nav;
    TopBarLayout top;
    DashboardLayout dashboard;
    MarketsLayout markets;
    PortfolioLayout portfolio;
    HistoryLayout history;
    SectorGraphLayout sectorGraph;
    SignalsLayout signals;
    SettingsLayout settings;

    /// Convert a design-unit measurement to whole physical pixels.
    float px(float designUnits) const { return std::round(designUnits * scale); }
};

/// Compute every rectangle for one window size at the given density. Inputs below
/// the minimum window size are clamped, so callers always receive a usable
/// layout.
AppLayout computeAppLayout(float width, float height, float scale);

/// Convenience overload for callers that render at 1:1 pixels (headless tests and
/// the default 100% scaling case).
AppLayout computeAppLayout(float width, float height);

} // namespace ui
} // namespace marketlab

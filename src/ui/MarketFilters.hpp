#pragma once

#include <string>
#include <vector>

#include "ui/DashboardModel.hpp"

namespace marketlab
{
namespace ui
{

/// Ordering choices offered by the market explorer. Every option is a stable
/// sort over the immutable snapshot, so new trades cannot reshuffle positions.
enum class MarketSort
{
    TickerAscending = 0,
    PriceLowToHigh = 1,
    PriceHighToLow = 2
};

constexpr int kMarketSortCount = 3;

/// Short label used by the segmented sort control.
const char* marketSortLabel(MarketSort sort);

/// Case-insensitive filter over ticker and company name, followed by the chosen
/// ordering. An empty query keeps every instrument. Indices are included so
/// they can be charted, but their `isIndex` flag lets the caller mark them as
/// display-only.
std::vector<MarketRowModel> filterAndSortMarketRows(const std::vector<MarketRowModel>& rows,
                                                    const std::string& query, MarketSort sort);

} // namespace ui
} // namespace marketlab

#include "ui/MarketFilters.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

#include "util/TextUtils.hpp"

namespace marketlab
{
namespace ui
{

namespace
{

bool containsCaseInsensitive(const std::string& haystack, const std::string& needleUpper)
{
    return toUpper(haystack).find(needleUpper) != std::string::npos;
}

bool priceLess(const MarketRowModel& left, const MarketRowModel& right)
{
    // Rows without a close stay at the end regardless of direction, so a broken
    // instrument can never masquerade as the cheapest stock.
    if (left.available != right.available)
    {
        return left.available;
    }
    if (left.latest != right.latest)
    {
        return left.latest < right.latest;
    }
    return left.symbol < right.symbol;
}

} // namespace

const char* marketSortLabel(MarketSort sort)
{
    switch (sort)
    {
    case MarketSort::TickerAscending:
        return "TICKER A-Z";
    case MarketSort::PriceLowToHigh:
        return "PRICE LOW";
    case MarketSort::PriceHighToLow:
        return "PRICE HIGH";
    }
    return "TICKER A-Z";
}

std::vector<MarketRowModel> filterAndSortMarketRows(const std::vector<MarketRowModel>& rows,
                                                    const std::string& query, MarketSort sort)
{
    const std::string needle = toUpper(trim(query));

    std::vector<MarketRowModel> result;
    result.reserve(rows.size());
    for (const MarketRowModel& row : rows)
    {
        if (needle.empty() || containsCaseInsensitive(row.symbol, needle) ||
            containsCaseInsensitive(row.name, needle))
        {
            result.push_back(row);
        }
    }

    switch (sort)
    {
    case MarketSort::TickerAscending:
        std::stable_sort(result.begin(), result.end(),
                         [](const MarketRowModel& left, const MarketRowModel& right) {
                             return left.symbol < right.symbol;
                         });
        break;
    case MarketSort::PriceLowToHigh:
        std::stable_sort(result.begin(), result.end(), priceLess);
        break;
    case MarketSort::PriceHighToLow:
        std::stable_sort(result.begin(), result.end(),
                         [](const MarketRowModel& left, const MarketRowModel& right) {
                             if (left.available != right.available)
                             {
                                 return left.available;
                             }
                             if (left.latest != right.latest)
                             {
                                 return left.latest > right.latest;
                             }
                             return left.symbol < right.symbol;
                         });
        break;
    }

    return result;
}

} // namespace ui
} // namespace marketlab

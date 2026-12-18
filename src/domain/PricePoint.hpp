#pragma once

#include <string>

namespace marketlab
{

/// One daily observation for an instrument.
///
/// `date` is an ISO 8601 calendar date ("YYYY-MM-DD"). Because that format is
/// fixed width and big-endian, plain string comparison is also chronological
/// comparison - the repositories rely on this when sorting.
struct PricePoint
{
    std::string date;
    double close = 0.0; ///< Adjusted close for stocks, index close for indices.
};

} // namespace marketlab

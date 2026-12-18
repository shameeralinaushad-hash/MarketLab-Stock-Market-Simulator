#pragma once

#include <string>
#include <vector>

#include "domain/PricePoint.hpp"

namespace marketlab
{

/// Whether an instrument is a tradable company, a tradable commodity, or a
/// display-only index.
enum class InstrumentType
{
    Stock,
    Commodity,
    Index
};

/// Static description of one instrument plus its loaded price history.
///
/// The history vector is kept in ascending date order by the repository, so
/// `history.back()` is always the latest available close. A vector is the right
/// container here: charts and moving averages walk the observations in order.
struct Instrument
{
    std::string symbol; ///< Yahoo Finance symbol, e.g. "AAPL" or "^IXIC".
    std::string name;
    std::string sector;
    InstrumentType instrumentType = InstrumentType::Stock;
    bool tradable = false; ///< Indices are display-only and never tradable.
    std::vector<PricePoint> history;
};

} // namespace marketlab

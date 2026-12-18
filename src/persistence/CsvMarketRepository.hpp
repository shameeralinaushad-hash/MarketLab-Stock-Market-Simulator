#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "domain/Instrument.hpp"

namespace marketlab
{

/// Everything the runtime knows about the market snapshot on disk.
struct MarketData
{
    std::vector<Instrument> instruments;
    std::vector<std::string> warnings; ///< Non-fatal problems, e.g. skipped rows.
    std::size_t priceRecordCount = 0;
    std::size_t skippedInstrumentRows = 0;
    std::size_t skippedPriceRows = 0;
    std::size_t duplicatePriceRows = 0;
};

/// Reads `instruments.csv` and `prices.csv` from one market directory.
///
/// The repository is the only layer that touches the filesystem for market
/// data. It never invents values: rows that cannot be validated are skipped
/// and reported through `MarketData::warnings`.
class CsvMarketRepository
{
public:
    /// Load the whole snapshot. Returns false and fills `errorMessage` when a
    /// file is missing or structurally wrong (bad header, no instruments).
    static bool load(const std::string& marketDirectory, MarketData& data, std::string& errorMessage);
};

} // namespace marketlab

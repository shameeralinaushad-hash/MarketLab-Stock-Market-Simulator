#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "domain/Instrument.hpp"
#include "domain/Signal.hpp"
#include "persistence/CsvMarketRepository.hpp"
#include "structures/PriceBST.hpp"
#include "structures/SectorGraph.hpp"
#include "structures/SignalDecisionTree.hpp"
#include "structures/StockHashTable.hpp"

namespace marketlab
{

/// Read-only view over the loaded market snapshot plus the indexes built on
/// top of it.
///
/// This is the only thing the UI needs in order to ask "which instruments
/// exist?", "what is AAPL's latest close?", "give me the stocks ordered by
/// price", "who shares AAPL's sector?" and "what is the trend signal?". It
/// contains no SFML code, so tests can exercise it without opening a window.
///
/// After `load()` the service owns three indexes:
///  * a `StockHashTable` mapping ticker -> index in `instruments()`,
///  * a `PriceBST` of tradable stocks keyed by (latest close, ticker),
///  * a `SectorGraph` connecting tradable stocks that share a sector.
/// They are rebuilt from scratch on every load, so they never hold stale data.
class MarketService
{
public:
    MarketService();

    /// Load `instruments.csv` and `prices.csv` from `marketDirectory` and
    /// rebuild all indexes. Returns false and sets `loadError()` when the
    /// snapshot is unusable.
    bool load(const std::string& marketDirectory);

    bool isLoaded() const { return loaded_; }
    const std::string& loadError() const { return loadError_; }
    const std::vector<std::string>& warnings() const { return data_.warnings; }

    /// All instruments in file order (stocks, then indices, then commodities).
    const std::vector<Instrument>& instruments() const { return data_.instruments; }

    std::size_t priceRecordCount() const { return data_.priceRecordCount; }
    std::size_t skippedPriceRowCount() const { return data_.skippedPriceRows; }
    std::size_t duplicatePriceRowCount() const { return data_.duplicatePriceRows; }

    /// Case-insensitive ticker lookup backed by StockHashTable.
    /// Returns nullptr for unknown symbols.
    const Instrument* findInstrument(const std::string& symbol) const;

    /// Chronological history for a ticker, or an empty vector if unknown.
    const std::vector<PricePoint>& priceHistory(const std::string& symbol) const;

    /// Latest observation for a ticker. Returns false if it has no history.
    bool latestPrice(const std::string& symbol, PricePoint& result) const;

    /// The observation immediately before the latest one. Returns false when
    /// the ticker is unknown or has fewer than two observations, so callers
    /// never compare against an invented price.
    bool previousClose(const std::string& symbol, PricePoint& result) const;

    /// The last `count` observations in chronological order (fewer if the
    /// history is shorter, empty if the ticker is unknown).
    std::vector<PricePoint> recentCloses(const std::string& symbol, std::size_t count) const;

    /// Arithmetic mean of the last `window` closes. Returns false when the
    /// ticker is unknown or has fewer than `window` observations.
    bool simpleMovingAverage(const std::string& symbol, std::size_t window, double& result) const;

    /// Run the decision tree for a ticker. Returns false only for unknown
    /// tickers or empty histories; with fewer than 20 closes the result is a
    /// HOLD that explains the missing history.
    bool recommendation(const std::string& symbol, Signal& result) const;

    /// The indexes built after loading (exposed for tests and diagnostics).
    const StockHashTable& tickerIndex() const { return tickerIndex_; }
    const PriceBST& priceTree() const { return priceTree_; }
    const SectorGraph& sectorGraph() const { return sectorGraph_; }

    /// Tradable stocks ordered by latest close, cheapest first.
    std::vector<PriceEntry> stocksByPrice() const;

    /// Same stocks, most expensive first.
    std::vector<PriceEntry> stocksByPriceDescending() const;

    /// Tradable stocks whose latest close lies in [minPrice, maxPrice].
    std::vector<PriceEntry> stocksInPriceRange(double minPrice, double maxPrice) const;

    /// Same-sector peers of a stock (empty for unknown symbols or singletons).
    std::vector<std::string> sectorPeers(const std::string& symbol) const;

    /// BFS / DFS over the sector graph, starting at `symbol`.
    std::vector<std::string> sectorBreadthFirst(const std::string& symbol) const;
    std::vector<std::string> sectorDepthFirst(const std::string& symbol) const;

private:
    /// Fill the hash table, price tree and sector graph from `data_`.
    void rebuildIndexes();

    MarketData data_;
    StockHashTable tickerIndex_{31};
    PriceBST priceTree_;
    SectorGraph sectorGraph_;
    SignalDecisionTree decisionTree_;
    bool loaded_ = false;
    std::string loadError_;
};

} // namespace marketlab

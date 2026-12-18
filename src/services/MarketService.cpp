#include "services/MarketService.hpp"

#include "util/TextUtils.hpp"

namespace marketlab
{
namespace
{

/// Shared empty result so unknown tickers can return a reference safely.
const std::vector<PricePoint>& emptyHistory()
{
    static const std::vector<PricePoint> empty;
    return empty;
}

} // namespace

MarketService::MarketService() = default;

bool MarketService::load(const std::string& marketDirectory)
{
    loadError_.clear();

    // Parse into a fresh snapshot first. If the files are missing or malformed
    // the previous snapshot and its indexes stay intact, so a failed reload
    // (for example after a bad market-data update) never discards usable data.
    MarketData fresh;
    std::string error;
    if (!CsvMarketRepository::load(marketDirectory, fresh, error))
    {
        loadError_ = error;
        return false;
    }

    // Only now drop the old indexes and swap in the validated snapshot.
    tickerIndex_.clear();
    priceTree_.clear();
    sectorGraph_.clear();
    data_ = std::move(fresh);
    rebuildIndexes();
    loaded_ = true;
    return true;
}

void MarketService::rebuildIndexes()
{
    for (std::size_t i = 0; i < data_.instruments.size(); ++i)
    {
        const Instrument& instrument = data_.instruments[i];

        // Every instrument is searchable, including the display-only indices.
        tickerIndex_.insert(instrument.symbol, i);

        if (!instrument.tradable)
        {
            continue;
        }

        sectorGraph_.addVertex(instrument.symbol);

        // The tree is keyed by the latest available close, which is the last
        // element because histories are chronologically sorted.
        if (!instrument.history.empty())
        {
            priceTree_.insert(instrument.history.back().close, instrument.symbol);
        }
    }

    // Connect every pair of tradable stocks whose sector matches.
    for (std::size_t i = 0; i < data_.instruments.size(); ++i)
    {
        if (!data_.instruments[i].tradable)
        {
            continue;
        }

        for (std::size_t j = i + 1; j < data_.instruments.size(); ++j)
        {
            if (!data_.instruments[j].tradable)
            {
                continue;
            }

            if (toUpper(data_.instruments[i].sector) == toUpper(data_.instruments[j].sector))
            {
                sectorGraph_.addEdge(data_.instruments[i].symbol, data_.instruments[j].symbol);
            }
        }
    }
}

const Instrument* MarketService::findInstrument(const std::string& symbol) const
{
    const std::size_t* index = tickerIndex_.find(symbol);
    if (index == nullptr || *index >= data_.instruments.size())
    {
        return nullptr;
    }

    return &data_.instruments[*index];
}

const std::vector<PricePoint>& MarketService::priceHistory(const std::string& symbol) const
{
    const Instrument* instrument = findInstrument(symbol);
    return instrument != nullptr ? instrument->history : emptyHistory();
}

bool MarketService::latestPrice(const std::string& symbol, PricePoint& result) const
{
    const std::vector<PricePoint>& history = priceHistory(symbol);
    if (history.empty())
    {
        return false;
    }

    result = history.back();
    return true;
}

bool MarketService::previousClose(const std::string& symbol, PricePoint& result) const
{
    const std::vector<PricePoint>& history = priceHistory(symbol);
    if (history.size() < 2)
    {
        return false;
    }

    result = history[history.size() - 2];
    return true;
}

std::vector<PricePoint> MarketService::recentCloses(const std::string& symbol,
                                                    std::size_t count) const
{
    const std::vector<PricePoint>& history = priceHistory(symbol);
    if (history.empty() || count == 0)
    {
        return {};
    }

    const std::size_t start = count >= history.size() ? 0 : history.size() - count;
    return std::vector<PricePoint>(history.begin() + static_cast<std::ptrdiff_t>(start),
                                   history.end());
}

bool MarketService::simpleMovingAverage(const std::string& symbol, std::size_t window,
                                        double& result) const
{
    const std::vector<PricePoint>& history = priceHistory(symbol);
    if (window == 0 || history.size() < window)
    {
        return false;
    }

    double sum = 0.0;
    for (std::size_t i = history.size() - window; i < history.size(); ++i)
    {
        sum += history[i].close;
    }

    result = sum / static_cast<double>(window);
    return true;
}

bool MarketService::recommendation(const std::string& symbol, Signal& result) const
{
    const Instrument* instrument = findInstrument(symbol);
    if (instrument == nullptr || instrument->history.empty())
    {
        result = Signal{};
        return false;
    }

    double sma5 = 0.0;
    double sma20 = 0.0;
    const bool hasSma5 = simpleMovingAverage(symbol, 5, sma5);
    const bool hasSma20 = simpleMovingAverage(symbol, 20, sma20);

    // The tree itself rejects histories shorter than 20 observations, so the
    // zero sentinel is only ever used by that guard branch.
    result = decisionTree_.evaluate(instrument->history.size(), instrument->history.back().close,
                                    hasSma5 ? sma5 : 0.0, hasSma20 ? sma20 : 0.0);
    return true;
}

std::vector<PriceEntry> MarketService::stocksByPrice() const
{
    return priceTree_.inOrder();
}

std::vector<PriceEntry> MarketService::stocksByPriceDescending() const
{
    return priceTree_.reverseInOrder();
}

std::vector<PriceEntry> MarketService::stocksInPriceRange(double minPrice,
                                                          double maxPrice) const
{
    return priceTree_.rangeQuery(minPrice, maxPrice);
}

std::vector<std::string> MarketService::sectorPeers(const std::string& symbol) const
{
    return sectorGraph_.neighbors(symbol);
}

std::vector<std::string> MarketService::sectorBreadthFirst(const std::string& symbol) const
{
    return sectorGraph_.breadthFirst(symbol);
}

std::vector<std::string> MarketService::sectorDepthFirst(const std::string& symbol) const
{
    return sectorGraph_.depthFirst(symbol);
}

} // namespace marketlab

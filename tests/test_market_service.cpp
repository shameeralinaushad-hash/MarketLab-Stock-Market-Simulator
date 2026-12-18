// Integration tests: MarketService must use the hash table, price BST,
// sector graph and decision tree that Phase 2 added.

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "services/MarketService.hpp"

namespace marketlab
{
namespace test
{
namespace
{

bool contains(const std::vector<std::string>& values, const std::string& wanted)
{
    return std::find(values.begin(), values.end(), wanted) != values.end();
}

bool isAscending(const std::vector<PriceEntry>& entries)
{
    for (std::size_t i = 1; i < entries.size(); ++i)
    {
        if (entries[i - 1].price > entries[i].price)
        {
            return false;
        }
        if (entries[i - 1].price == entries[i].price && entries[i - 1].symbol > entries[i].symbol)
        {
            return false;
        }
    }
    return true;
}

} // namespace

void runMarketServiceTests(const std::string& marketDirectory)
{
    std::cout << "\n[Suite] MarketService data-structure integration\n";

    MarketService service;
    check(service.load(marketDirectory), "market data loads through MarketService");
    if (!service.isLoaded())
    {
        std::cout << "      load error: " << service.loadError() << '\n';
        return;
    }

    // --- Hash table ------------------------------------------------------
    checkEqual(service.tickerIndex().size(), service.instruments().size(),
               "the hash table indexes every instrument");
    checkEqual(service.tickerIndex().size(), 31, "all 31 instruments are indexed");
    check(service.tickerIndex().contains("AAPL"), "the hash table contains AAPL");
    check(service.tickerIndex().contains("^GSPC"), "the hash table also indexes the indices");

    const Instrument* apple = service.findInstrument("aapl");
    check(apple != nullptr && apple->symbol == "AAPL",
          "findInstrument is case-insensitive and uses the hash table");
    check(service.findInstrument("ZZZZ") == nullptr, "unknown ticker is not found");

    // Every instrument must be reachable through the hash table.
    bool everyInstrumentFound = true;
    for (const Instrument& instrument : service.instruments())
    {
        const Instrument* found = service.findInstrument(instrument.symbol);
        if (found == nullptr || found->symbol != instrument.symbol)
        {
            everyInstrumentFound = false;
        }
    }
    check(everyInstrumentFound, "every loaded instrument is reachable by ticker");

    // --- Price BST -------------------------------------------------------
    const std::vector<PriceEntry> byPrice = service.stocksByPrice();
    checkEqual(byPrice.size(), 28, "the price tree holds exactly the 28 tradable instruments");
    check(isAscending(byPrice), "stocksByPrice is ordered by (price, ticker)");

    std::size_t tradableCount = 0;
    for (const Instrument& instrument : service.instruments())
    {
        if (instrument.tradable)
        {
            ++tradableCount;
        }
    }
    checkEqual(byPrice.size(), tradableCount, "the tree size equals the tradable instrument count");

    const std::vector<PriceEntry> descending = service.stocksByPriceDescending();
    checkEqual(descending.size(), byPrice.size(), "descending view has the same size");
    check(descending.front().symbol == byPrice.back().symbol,
          "descending view starts with the most expensive stock");

    const std::vector<PriceEntry> midRange = service.stocksInPriceRange(100.0, 200.0);
    check(!midRange.empty(), "a price range matching real closes returns results");
    bool inRange = true;
    for (const PriceEntry& entry : midRange)
    {
        if (entry.price < 100.0 || entry.price > 200.0)
        {
            inRange = false;
        }
    }
    check(inRange, "every range-query result lies inside the requested bounds");
    check(midRange.size() < byPrice.size(), "the range query excludes expensive stocks");

    const PriceEntry* cheapest = service.priceTree().minimum();
    const PriceEntry* priciest = service.priceTree().maximum();
    check(cheapest != nullptr && cheapest->price == byPrice.front().price,
          "the tree minimum matches the first in-order entry");
    check(priciest != nullptr && priciest->price == byPrice.back().price,
          "the tree maximum matches the last in-order entry");

    // Indices are display-only, so they must not appear in the price tree.
    PricePoint indexLatest;
    check(service.latestPrice("^GSPC", indexLatest), "the index has a latest close");
    check(!service.priceTree().contains(indexLatest.close, "^GSPC"),
          "display-only indices are excluded from the price tree");

    // --- Sector graph ----------------------------------------------------
    checkEqual(service.sectorGraph().vertexCount(), 28,
               "the sector graph has the 28 tradable instruments");
    checkEqual(service.sectorGraph().edgeCount(), 31,
               "every pair inside a multi-instrument sector contributes one edge");
    check(service.sectorGraph().hasEdge("AAPL", "MSFT"),
          "AAPL and MSFT share the Technology sector");
    check(service.sectorGraph().hasEdge("AMZN", "TSLA"),
          "AMZN and TSLA share Consumer Discretionary");
    check(!service.sectorGraph().hasVertex("^IXIC"), "indices are not graph vertices");

    const std::vector<std::string> applePeers = service.sectorPeers("AAPL");
    checkEqual(applePeers.size(), 3, "AAPL has three same-sector peers");
    check(contains(applePeers, "MSFT"), "AAPL's peers include MSFT");
    check(contains(applePeers, "ORCL"), "AAPL's peers include ORCL");

    const std::vector<std::string> amazonPeers = service.sectorPeers("AMZN");
    check(contains(amazonPeers, "TSLA"), "AMZN's peers include TSLA");
    check(contains(amazonPeers, "HD"), "AMZN's peers include HD");

    check(!service.sectorPeers("JPM").empty(), "JPM now shares the financials sector");
    check(contains(service.sectorPeers("NVDA"), "AMD"), "NVDA's semiconductor peer is AMD");
    check(!service.sectorPeers("GOOGL").empty(), "GOOGL now shares communication services");
    check(service.sectorPeers("CAT").empty(), "CAT's industrials sector is a singleton");

    // Commodities are tradable vertices too, grouped in their own sector.
    check(service.sectorGraph().hasVertex("GC=F"), "gold is a sector-graph vertex");
    check(service.sectorGraph().hasEdge("GC=F", "SI=F"), "gold and silver share a sector");
    check(contains(service.sectorPeers("CL=F"), "GC=F"), "oil's peers include gold");

    const std::vector<std::string> bfs = service.sectorBreadthFirst("AAPL");
    checkEqual(bfs.size(), 4, "BFS from AAPL reaches the four technology names");
    check(bfs.front() == "AAPL", "BFS starts at AAPL");
    check(contains(bfs, "MSFT"), "BFS reaches MSFT");

    const std::vector<std::string> dfs = service.sectorDepthFirst("AAPL");
    checkEqual(dfs.size(), bfs.size(), "DFS and BFS cover the same component");
    check(dfs.front() == "AAPL", "DFS starts at AAPL");

    check(service.sectorBreadthFirst("ZZZZ").empty(), "BFS for an unknown ticker is empty");
    check(service.sectorDepthFirst("ZZZZ").empty(), "DFS for an unknown ticker is empty");

    // --- SMA + decision tree --------------------------------------------
    double sma5 = 0.0;
    double sma20 = 0.0;
    check(service.simpleMovingAverage("AAPL", 5, sma5), "SMA5 is computable for AAPL");
    check(service.simpleMovingAverage("AAPL", 20, sma20), "SMA20 is computable for AAPL");
    check(sma5 > 0.0 && sma20 > 0.0, "both averages are positive with real data");
    check(!service.simpleMovingAverage("AAPL", 100000, sma20),
          "SMA rejects a window longer than the history");
    check(!service.simpleMovingAverage("ZZZZ", 5, sma5), "SMA of an unknown ticker fails");

    Signal signal;
    check(service.recommendation("AAPL", signal), "a recommendation is available for AAPL");
    check(std::fabs(signal.sma5 - sma5) < 1e-9, "the signal carries the computed SMA5");
    check(std::fabs(signal.sma20 - sma20) < 1e-9, "the signal carries the computed SMA20");
    check(!signal.explanation.empty(), "the recommendation explains itself");
    check(signal.type == SignalType::Buy || signal.type == SignalType::Hold ||
              signal.type == SignalType::Sell,
          "the recommendation is BUY, HOLD or SELL");

    check(!service.recommendation("ZZZZ", signal), "an unknown ticker has no recommendation");
    check(service.simpleMovingAverage("^IXIC", 5, sma5),
          "index histories can be averaged even though they are not tradable");
}

} // namespace test
} // namespace marketlab

// Market-data tests: the real dataset in data/market (integration) plus
// deliberately broken CSV fixtures (error handling).
//
// The suite is called from test_main.cpp so all structure tests share one
// summary and one exit code. It never opens an SFML window.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "domain/Instrument.hpp"
#include "persistence/CsvMarketRepository.hpp"
#include "services/MarketService.hpp"

using marketlab::test::check;
using marketlab::test::checkEqual;

namespace
{

const std::vector<std::string>& expectedSymbols()
{
    static const std::vector<std::string> symbols = {
        "AAPL", "MSFT", "NVDA", "GOOGL", "AMZN", "TSLA", "JPM", "XOM", "JNJ", "WMT",
        "META", "AMD",  "ORCL", "CRM",   "NFLX", "DIS",  "BAC", "GS",  "V",   "UNH",
        "PFE",  "KO",   "PG",   "HD",    "CAT",  "^IXIC", "^GSPC", "^DJI",
        "GC=F", "SI=F", "CL=F",
    };
    return symbols;
}

/// Count the data rows of prices.csv per symbol using a completely separate
/// parser. Comparing this with the repository output proves that every row was
/// attached to the right instrument.
struct SymbolCount
{
    std::string symbol;
    std::size_t rows = 0;
};

std::vector<SymbolCount> countRowsPerSymbolIndependently(const std::string& path)
{
    std::vector<SymbolCount> counts;
    std::ifstream file(path);
    std::string line;
    bool headerSkipped = false;

    while (std::getline(file, line))
    {
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        if (line.empty())
        {
            continue;
        }
        if (!headerSkipped)
        {
            headerSkipped = true;
            continue;
        }

        const std::size_t comma = line.find(',');
        if (comma == std::string::npos)
        {
            continue;
        }
        const std::string symbol = line.substr(0, comma);

        bool found = false;
        for (SymbolCount& entry : counts)
        {
            if (entry.symbol == symbol)
            {
                ++entry.rows;
                found = true;
                break;
            }
        }
        if (!found)
        {
            counts.push_back(SymbolCount{symbol, 1});
        }
    }

    return counts;
}

std::filesystem::path makeFixtureDirectory(const std::string& name)
{
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() / "marketlab_phase1_fixtures" / name;
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory);
    return directory;
}

void writeTextFile(const std::filesystem::path& path, const std::string& content)
{
    std::ofstream out(path, std::ios::binary);
    out << content;
}

// ---------------------------------------------------------------------------
// Integration tests against the real downloaded dataset
// ---------------------------------------------------------------------------

void testRealDataset(const std::string& marketDirectory)
{
    std::cout << "\n[1] Real dataset: " << marketDirectory << '\n';

    marketlab::MarketService service;
    const bool loaded = service.load(marketDirectory);
    check(loaded, "market data loads");
    if (!loaded)
    {
        std::cout << "      load error: " << service.loadError() << '\n';
        return;
    }

    checkEqual(service.instruments().size(), expectedSymbols().size(),
               "every expected instrument is loaded");
    check(service.skippedPriceRowCount() == 0, "no price rows were skipped");
    check(service.duplicatePriceRowCount() == 0, "no duplicate dates in the dataset");

    std::size_t historyTotal = 0;
    std::size_t missingHistory = 0;
    std::size_t shortHistory = 0;
    std::size_t unorderedHistory = 0;
    std::size_t nonPositiveClose = 0;

    std::cout << "\n      " << std::left << std::setw(7) << "SYMBOL" << std::setw(32) << "NAME"
              << std::right << std::setw(7) << "ROWS" << "  " << std::setw(10) << "FIRST" << "  "
              << std::setw(10) << "LAST" << "  " << std::setw(10) << "LATEST" << '\n';

    for (const std::string& symbol : expectedSymbols())
    {
        const marketlab::Instrument* instrument = service.findInstrument(symbol);
        check(instrument != nullptr, "instrument present: " + symbol);
        if (instrument == nullptr)
        {
            continue;
        }

        checkEqual(service.priceHistory(symbol).size(), instrument->history.size(),
                   "priceHistory(" + symbol + ") matches the instrument history");

        const std::vector<marketlab::PricePoint>& history = instrument->history;
        if (history.empty())
        {
            ++missingHistory;
            continue;
        }

        if (history.size() < 90)
        {
            ++shortHistory;
        }

        for (std::size_t i = 0; i < history.size(); ++i)
        {
            if (!(history[i].close > 0.0) || !std::isfinite(history[i].close))
            {
                ++nonPositiveClose;
            }
            if (i > 0 && !(history[i - 1].date < history[i].date))
            {
                ++unorderedHistory;
            }
        }

        historyTotal += history.size();

        std::cout << "      " << std::left << std::setw(7) << instrument->symbol << std::setw(32)
                  << instrument->name.substr(0, 31) << std::right << std::setw(7) << history.size()
                  << "  " << std::setw(10) << history.front().date << "  " << std::setw(10)
                  << history.back().date << "  " << std::setw(10) << std::fixed
                  << std::setprecision(2) << history.back().close << '\n';
    }

    check(missingHistory == 0, "every instrument has at least one observation");
    check(shortHistory == 0, "every instrument has at least 90 observations");
    check(unorderedHistory == 0, "every history is strictly chronological");
    check(nonPositiveClose == 0, "every close is positive and finite");
    checkEqual(service.priceRecordCount(), historyTotal, "record count equals the sum of histories");

    // Independent cross-check: count rows per symbol straight from the file.
    const std::string pricesPath = marketDirectory + "/prices.csv";
    const std::vector<SymbolCount> independentCounts = countRowsPerSymbolIndependently(pricesPath);
    checkEqual(independentCounts.size(), expectedSymbols().size(),
               "prices.csv holds every expected symbol");

    std::size_t associationMismatches = 0;
    std::size_t independentTotal = 0;
    for (const SymbolCount& entry : independentCounts)
    {
        independentTotal += entry.rows;
        if (service.priceHistory(entry.symbol).size() != entry.rows)
        {
            ++associationMismatches;
        }
    }
    check(associationMismatches == 0, "every ticker is associated with the correct history");
    checkEqual(service.priceRecordCount(), independentTotal, "all rows in prices.csv were parsed");

    // Lookup and retrieval behaviour.
    const marketlab::Instrument* apple = service.findInstrument("aapl");
    check(apple != nullptr && apple->symbol == "AAPL", "ticker lookup is case-insensitive");

    const marketlab::Instrument* index = service.findInstrument("^IXIC");
    check(index != nullptr && index->instrumentType == marketlab::InstrumentType::Index,
          "^IXIC is typed as an index");
    check(index != nullptr && !index->tradable, "^IXIC is not tradable");

    const marketlab::Instrument* nvda = service.findInstrument("NVDA");
    check(nvda != nullptr && nvda->tradable, "NVDA is tradable");

    const marketlab::Instrument* gold = service.findInstrument("gc=f");
    check(gold != nullptr && gold->instrumentType == marketlab::InstrumentType::Commodity,
          "GC=F is typed as a commodity");
    check(gold != nullptr && gold->tradable, "commodities are tradable");
    check(gold != nullptr && !gold->history.empty(), "gold has a price history");

    const marketlab::Instrument* oil = service.findInstrument("CL=F");
    check(oil != nullptr && oil->instrumentType == marketlab::InstrumentType::Commodity &&
              oil->sector == "Commodities",
          "crude oil is a commodity in the commodities sector");

    marketlab::PricePoint latest;
    check(service.latestPrice("AAPL", latest), "latestPrice works for AAPL");
    if (apple != nullptr && !apple->history.empty())
    {
        check(latest.date == apple->history.back().date && latest.close == apple->history.back().close,
              "latestPrice returns the final observation");
    }

    marketlab::PricePoint previous;
    check(service.previousClose("AAPL", previous), "previousClose works for AAPL");
    if (apple != nullptr && apple->history.size() >= 2)
    {
        const marketlab::PricePoint& expected = apple->history[apple->history.size() - 2];
        check(previous.date == expected.date && previous.close == expected.close,
              "previousClose returns the observation before the latest");
        check(previous.date < latest.date, "previousClose is older than the latest close");
    }
    check(!service.previousClose("ZZZZ", previous), "unknown ticker has no previous close");

    const std::vector<marketlab::PricePoint> recent = service.recentCloses("AAPL", 5);
    checkEqual(recent.size(), 5, "recentCloses returns the requested count");
    if (apple != nullptr && apple->history.size() >= 5)
    {
        const std::size_t offset = apple->history.size() - 5;
        bool matchesTail = true;
        for (std::size_t i = 0; i < 5; ++i)
        {
            if (recent[i].date != apple->history[offset + i].date)
            {
                matchesTail = false;
            }
        }
        check(matchesTail, "recentCloses returns the newest observations in order");
    }

    checkEqual(service.recentCloses("AAPL", 100000).size(), apple != nullptr ? apple->history.size() : 0,
               "recentCloses caps at the available history");
    check(service.recentCloses("AAPL", 0).empty(), "recentCloses(0) returns an empty result");

    // Unknown tickers must never crash or return invented data.
    check(service.findInstrument("ZZZZ") == nullptr, "unknown ticker is not found");
    check(service.priceHistory("ZZZZ").empty(), "unknown ticker has no history");
    check(!service.latestPrice("ZZZZ", latest), "unknown ticker has no latest price");
    check(service.recentCloses("ZZZZ", 10).empty(), "unknown ticker has no recent closes");
}

// ---------------------------------------------------------------------------
// Fixture tests for parsing and error handling
// ---------------------------------------------------------------------------

void testBrokenRowsAreSkipped()
{
    std::cout << "\n[2] Malformed CSV fixture\n";

    const std::filesystem::path directory = makeFixtureDirectory("messy");

    writeTextFile(directory / "instruments.csv",
                  "symbol,name,sector,type,tradable\r\n"
                  "AAA,\"Alpha, Inc.\",Technology,STOCK,true\r\n"
                  "BBB,Beta Corp,Energy,STOCK,false\r\n"
                  "^IDX,Test Index,Index,INDEX,false\r\n");

    writeTextFile(directory / "prices.csv",
                  "symbol,date,close\r\n"
                  "AAA,2026-01-05,10.5\r\n"
                  "AAA,2026-01-02,10.0\r\n"
                  "AAA,2026-01-02,10.1\r\n"   // duplicate date
                  "AAA,2026-13-01,11.0\r\n"   // invalid month
                  "AAA,2026-02-30,11.0\r\n"   // invalid day
                  "AAA,2026-01-06,-1\r\n"     // negative price
                  "AAA,2026-01-07,abc\r\n"    // not a number
                  "ZZZ,2026-01-05,5.0\r\n"    // unknown symbol
                  "BBB,2026-01-05,20.0\r\n");

    marketlab::MarketData data;
    std::string error;
    const bool loaded = marketlab::CsvMarketRepository::load(directory.string(), data, error);
    check(loaded, "fixture loads despite bad rows");
    if (!loaded)
    {
        std::cout << "      load error: " << error << '\n';
        return;
    }

    checkEqual(data.instruments.size(), 3, "three instruments parsed from the fixture");
    checkEqual(data.skippedPriceRows, 5, "five unusable price rows were skipped");
    checkEqual(data.duplicatePriceRows, 1, "one duplicate date was removed");
    checkEqual(data.priceRecordCount, 3, "three valid price rows were kept");
    check(!data.warnings.empty(), "problems were reported as warnings");

    const marketlab::Instrument& alpha = data.instruments[0];
    check(alpha.name == "Alpha, Inc.", "quoted field with a comma is parsed");
    checkEqual(alpha.history.size(), 2, "AAA keeps two observations");
    if (alpha.history.size() == 2)
    {
        check(alpha.history[0].date == "2026-01-02" && alpha.history[1].date == "2026-01-05",
              "unsorted rows are reordered chronologically");
        check(alpha.history[0].close == 10.0, "the first value of a duplicate date is kept");
    }

    checkEqual(data.instruments[1].history.size(), 1, "BBB keeps its single observation");
    checkEqual(data.instruments[2].history.size(), 0, "an index with no prices has empty history");

    // A ticker with one observation must not produce a previous close.
    marketlab::MarketService fixtureService;
    check(fixtureService.load(directory.string()), "MarketService loads the fixture");
    marketlab::PricePoint point;
    check(fixtureService.previousClose("AAA", point), "fixture ticker with two rows has a previous close");
    check(!fixtureService.previousClose("BBB", point), "previousClose fails with a single observation");
    check(!fixtureService.previousClose("^IDX", point), "previousClose fails with no observations");
}

void testMissingFiles()
{
    std::cout << "\n[3] Missing and malformed files\n";

    marketlab::MarketData data;
    std::string error;

    const std::filesystem::path emptyDirectory = makeFixtureDirectory("empty");
    const bool missing = marketlab::CsvMarketRepository::load(emptyDirectory.string(), data, error);
    check(!missing, "missing instruments.csv is reported as an error");
    check(!error.empty(), "the error explains what is missing");
    if (!error.empty())
    {
        std::cout << "      error: " << error << '\n';
    }

    const std::filesystem::path badHeaderDirectory = makeFixtureDirectory("badheader");
    writeTextFile(badHeaderDirectory / "instruments.csv", "ticker,company\nAAA,Alpha\n");
    writeTextFile(badHeaderDirectory / "prices.csv", "symbol,date,close\n");
    const bool badHeader = marketlab::CsvMarketRepository::load(badHeaderDirectory.string(), data, error);
    check(!badHeader, "an unexpected header is reported as an error");
    if (!badHeader)
    {
        std::cout << "      error: " << error << '\n';
    }

    const std::filesystem::path noPricesDirectory = makeFixtureDirectory("noprices");
    writeTextFile(noPricesDirectory / "instruments.csv",
                  "symbol,name,sector,type,tradable\nAAA,Alpha,Technology,STOCK,true\n");
    const bool noPrices = marketlab::CsvMarketRepository::load(noPricesDirectory.string(), data, error);
    check(!noPrices, "missing prices.csv is reported as an error");

    // A failed load must not leave half-populated state behind.
    marketlab::MarketService service;
    check(!service.load(emptyDirectory.string()), "MarketService reports a failed load");
    check(!service.isLoaded(), "a failed load leaves the service unloaded");
    check(!service.loadError().empty(), "the service exposes the load error");
    check(service.instruments().empty(), "a failed load exposes no instruments");
}

} // namespace

namespace marketlab
{
namespace test
{

void runMarketDataTests(const std::string& marketDirectory)
{
    std::cout << "\n[Suite] Market data (real CSV + malformed fixtures)\n";

    testRealDataset(marketDirectory);
    testBrokenRowsAreSkipped();
    testMissingFiles();
}

} // namespace test
} // namespace marketlab

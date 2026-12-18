// Headless tests for the market explorer's search and sort helpers. The filter
// is the only place the Markets screen decides which instruments are visible,
// so these checks keep the UI honest without opening a window.

#include <string>
#include <vector>

#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "ui/MarketFilters.hpp"

namespace marketlab
{
namespace test
{
namespace
{

ui::MarketRowModel makeRow(const std::string& symbol, const std::string& name, double latest,
                           bool available = true, bool isIndex = false)
{
    ui::MarketRowModel row;
    row.symbol = symbol;
    row.name = name;
    row.available = available;
    row.tradable = !isIndex;
    row.isIndex = isIndex;
    row.latest = latest;
    return row;
}

std::vector<std::string> symbolsOf(const std::vector<ui::MarketRowModel>& rows)
{
    std::vector<std::string> symbols;
    symbols.reserve(rows.size());
    for (const ui::MarketRowModel& row : rows)
    {
        symbols.push_back(row.symbol);
    }
    return symbols;
}

bool containsSymbol(const std::vector<ui::MarketRowModel>& rows, const std::string& symbol)
{
    for (const ui::MarketRowModel& row : rows)
    {
        if (row.symbol == symbol)
        {
            return true;
        }
    }
    return false;
}

} // namespace

void runMarketFilterTests()
{
    std::cout << "\n[Suite] Market search and sorting\n";

    const std::vector<ui::MarketRowModel> rows = {
        makeRow("MSFT", "Microsoft Corporation", 420.10),
        makeRow("AAPL", "Apple Inc.", 349.46),
        makeRow("^IXIC", "NASDAQ Composite", 20123.45, true, true),
        makeRow("BRK", "Berkshire Hathaway", 0.0, false),
        makeRow("NVDA", "NVIDIA Corporation", 349.46),
        makeRow("JPM", "JPMorgan Chase & Co.", 210.75),
    };

    // --- Ticker ordering is the default ----------------------------------
    {
        const std::vector<ui::MarketRowModel> result =
            ui::filterAndSortMarketRows(rows, "", ui::MarketSort::TickerAscending);
        checkEqual(result.size(), rows.size(), "empty query keeps every instrument");
        const std::vector<std::string> expected = {"AAPL", "BRK", "JPM", "MSFT", "NVDA", "^IXIC"};
        check(symbolsOf(result) == expected, "ticker sort is alphabetical");
    }

    // --- Case-insensitive ticker search ----------------------------------
    {
        const std::vector<ui::MarketRowModel> result =
            ui::filterAndSortMarketRows(rows, "aapl", ui::MarketSort::TickerAscending);
        checkEqual(result.size(), 1, "lowercase ticker matches one instrument");
        check(!result.empty() && result.front().symbol == "AAPL", "ticker search is case-insensitive");
    }

    // --- Company-name search ---------------------------------------------
    {
        const std::vector<ui::MarketRowModel> result =
            ui::filterAndSortMarketRows(rows, "nvidia", ui::MarketSort::TickerAscending);
        checkEqual(result.size(), 1, "company-name search finds NVDA");
        check(!result.empty() && result.front().name == "NVIDIA Corporation",
              "company-name match keeps the full name");
    }

    // --- Partial search, trimming and index inclusion --------------------
    {
        const std::vector<ui::MarketRowModel> result =
            ui::filterAndSortMarketRows(rows, "  INC  ", ui::MarketSort::TickerAscending);
        checkEqual(result.size(), 1, "query whitespace is trimmed");
        check(!result.empty() && result.front().symbol == "AAPL", "partial company names match");

        const std::vector<ui::MarketRowModel> indices =
            ui::filterAndSortMarketRows(rows, "nasdaq", ui::MarketSort::TickerAscending);
        check(indices.size() == 1 && indices.front().symbol == "^IXIC" &&
                  indices.front().isIndex,
              "indices stay searchable and marked display-only");
    }

    // --- No matches -------------------------------------------------------
    {
        const std::vector<ui::MarketRowModel> result =
            ui::filterAndSortMarketRows(rows, "zzz", ui::MarketSort::TickerAscending);
        check(result.empty(), "an unmatched query returns an empty list");
    }

    // --- Price sorts ------------------------------------------------------
    {
        const std::vector<ui::MarketRowModel> ascending =
            ui::filterAndSortMarketRows(rows, "", ui::MarketSort::PriceLowToHigh);
        const std::vector<std::string> expected = {"JPM", "AAPL", "NVDA", "MSFT", "^IXIC", "BRK"};
        check(symbolsOf(ascending) == expected,
              "price ascending ties break by ticker and unavailable rows stay last");

        const std::vector<ui::MarketRowModel> descending =
            ui::filterAndSortMarketRows(rows, "", ui::MarketSort::PriceHighToLow);
        const std::vector<std::string> expectedDesc = {"^IXIC", "MSFT", "AAPL", "NVDA", "JPM",
                                                       "BRK"};
        check(symbolsOf(descending) == expectedDesc,
              "price descending puts the highest close first and missing data last");
    }

    // --- Sort labels and filter stability ---------------------------------
    {
        check(std::string(ui::marketSortLabel(ui::MarketSort::TickerAscending)) == "TICKER A-Z",
              "ticker sort has a label");
        check(std::string(ui::marketSortLabel(ui::MarketSort::PriceLowToHigh)) == "PRICE LOW",
              "ascending price sort has a label");
        check(std::string(ui::marketSortLabel(ui::MarketSort::PriceHighToLow)) == "PRICE HIGH",
              "descending price sort has a label");

        const std::vector<ui::MarketRowModel> first =
            ui::filterAndSortMarketRows(rows, "inc", ui::MarketSort::TickerAscending);
        const std::vector<ui::MarketRowModel> second =
            ui::filterAndSortMarketRows(rows, "inc", ui::MarketSort::TickerAscending);
        check(symbolsOf(first) == symbolsOf(second), "filtering is stable between calls");
        check(!containsSymbol(first, "MSFT"), "filter drops non-matching companies");
    }

    // --- Rows survive sorting intact --------------------------------------
    {
        const std::vector<ui::MarketRowModel> result =
            ui::filterAndSortMarketRows(rows, "", ui::MarketSort::PriceLowToHigh);
        bool intact = true;
        for (const ui::MarketRowModel& row : result)
        {
            intact = intact && !row.name.empty() && row.tradable == !row.isIndex;
        }
        check(intact, "sorting preserves names and tradability flags");
    }
}

} // namespace test
} // namespace marketlab

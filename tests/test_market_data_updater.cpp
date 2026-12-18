// Headless tests for the on-demand market-data update feature: project-root
// discovery, command-line quoting, staging/publication, updater lifecycle and
// the non-destructive MarketService reload. No real download runs here.

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "services/MarketDataUpdater.hpp"
#include "services/MarketService.hpp"

namespace marketlab
{
namespace test
{
namespace
{

std::filesystem::path makeFixtureDirectory(const std::string& name)
{
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() / "marketlab_update_fixtures" / name;
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory);
    return directory;
}

void writeTextFile(const std::filesystem::path& path, const std::string& content)
{
    std::ofstream out(path, std::ios::binary);
    out << content;
}

std::string readTextFile(const std::filesystem::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

} // namespace

void runMarketDataUpdaterTests(const std::string& marketDirectory)
{
    std::cout << "\n[Suite] Market data updater\n";

    // --- Project root discovery -------------------------------------------
    {
        const std::filesystem::path root = makeFixtureDirectory("proj");
        const std::filesystem::path market = root / "data" / "market";
        std::filesystem::create_directories(root / "scripts");
        std::filesystem::create_directories(market);
        writeTextFile(root / "scripts" / "download_market_data.py", "print('stub')\n");

        const std::string fromMarket = findProjectRootForMarketDirectory(market.string());
        check(!fromMarket.empty(), "project root is found from the market directory");
        check(std::filesystem::weakly_canonical(std::filesystem::u8path(fromMarket)) ==
                  std::filesystem::weakly_canonical(root),
              "project root matches the folder containing scripts/");

        const std::string fromNested = findProjectRoot(market.string());
        check(std::filesystem::weakly_canonical(std::filesystem::u8path(fromNested)) ==
                  std::filesystem::weakly_canonical(root),
              "walking upward from a nested folder finds the project root");

        const std::filesystem::path withoutScript = makeFixtureDirectory("no_script");
        check(findProjectRootForMarketDirectory(withoutScript.string()).empty(),
              "missing download script yields an empty project root");
        check(findProjectRoot(withoutScript.string()).empty(),
              "upward search reports an empty root when no script exists");
    }

    // --- Command-line quoting and arguments -------------------------------
    {
        check(quoteProcessArgument("AAPL") == "AAPL", "plain arguments are not quoted");
        check(quoteProcessArgument("C:\\Project Folder\\data") ==
                  "\"C:\\Project Folder\\data\"",
              "arguments with spaces are quoted");
        check(quoteProcessArgument("a\"b") == "\"a\\\"b\"",
              "embedded quotes are escaped for the Windows command line");
        check(quoteProcessArgument("C:\\Temp\\stage dir\\") ==
                  "\"C:\\Temp\\stage dir\\\\\"",
              "trailing backslashes before the closing quote are doubled");

        check(buildDownloaderArguments("scripts/download_market_data.py", "stage") ==
                  "scripts/download_market_data.py --output-dir stage",
              "downloader arguments stay unquoted when paths are simple");
        check(buildDownloaderArguments("C:\\My Project\\download.py", "C:\\Stage Dir") ==
                  "\"C:\\My Project\\download.py\" --output-dir \"C:\\Stage Dir\"",
              "downloader arguments quote paths with spaces");
    }

    // --- Log summarising --------------------------------------------------
    {
        check(summarizeUpdateLog("starting\nERROR: network unreachable\n  done \n", 1) ==
                  "ERROR: network unreachable",
              "the first ERROR line becomes the failure detail");
        check(summarizeUpdateLog("hello\r\nworld  \r\n\r\n", 2) == "world",
              "without an ERROR line the last non-empty line is used");
        const std::string fallback = summarizeUpdateLog("", 3);
        check(fallback.find("code 3") != std::string::npos,
              "an empty log falls back to the exit code");
        const std::string validation = summarizeUpdateLog(
            "ERROR: market data validation failed:\n  - TSLA: only 80 valid rows\n"
            "No production prices.csv was written.\n",
            1);
        check(validation == "ERROR: market data validation failed: TSLA: only 80 valid rows",
              "a trailing-colon ERROR line absorbs the first failure bullet");
        const std::string longLine = summarizeUpdateLog(std::string(300, 'x'), 1);
        check(longLine.size() <= 180 && longLine.rfind("...") != std::string::npos,
              "very long log lines are truncated for the status line");
    }

    // --- Staging and publishing -------------------------------------------
    {
        const std::filesystem::path root = makeFixtureDirectory("publish");
        const std::filesystem::path market = root / "market";
        const std::filesystem::path staging = root / "staging";
        std::filesystem::create_directories(market);
        writeTextFile(market / "instruments.csv", "old instruments\n");
        writeTextFile(market / "prices.csv", "OLD PRICES\n");
        writeTextFile(market / "manifest.txt", "OLD MANIFEST\n");

        std::string error;
        check(prepareMarketUpdateStaging(market.string(), staging.string(), error),
              "staging copies instruments.csv into the staging folder");
        check(std::filesystem::exists(staging / "instruments.csv"),
              "the staged folder contains instruments.csv");

        writeTextFile(staging / "prices.csv", "NEW PRICES\n");
        writeTextFile(staging / "manifest.txt", "NEW MANIFEST\n");
        check(publishStagedMarketUpdate(staging.string(), market.string(), error),
              "a staged update publishes into the live market folder");
        check(readTextFile(market / "prices.csv") == "NEW PRICES\n" &&
                  readTextFile(market / "manifest.txt") == "NEW MANIFEST\n",
              "live prices.csv and manifest.txt are replaced");
        check(readTextFile(market / "instruments.csv") == "old instruments\n",
              "publishing never replaces instruments.csv");
        check(!std::filesystem::exists(market / "prices.csv.tmp") &&
                  !std::filesystem::exists(market / "manifest.txt.tmp"),
              "temporary files are renamed away");

        // A failed run must leave the live files exactly as they were.
        writeTextFile(market / "prices.csv", "KEEP PRICES\n");
        writeTextFile(market / "manifest.txt", "KEEP MANIFEST\n");
        check(prepareMarketUpdateStaging(market.string(), staging.string(), error),
              "staging can be recreated for another run");
        writeTextFile(staging / "prices.csv", "PARTIAL\n");
        check(!publishStagedMarketUpdate(staging.string(), market.string(), error) &&
                  !error.empty(),
              "publishing rejects a staged folder without manifest.txt");
        check(readTextFile(market / "prices.csv") == "KEEP PRICES\n" &&
                  readTextFile(market / "manifest.txt") == "KEEP MANIFEST\n",
              "a rejected publish leaves the live files untouched");
    }

    // --- Updater lifecycle without starting a download --------------------
    {
        MarketDataUpdater updater;
        MarketUpdateResult result;
        check(!updater.isRunning() && !updater.takeResult(result),
              "a fresh updater is idle and has no result");

        const std::filesystem::path root = makeFixtureDirectory("updater_missing_script");
        std::string error;
        check(!updater.start(root.string(), (root / "stage").string(), error) &&
                  !error.empty() && !updater.isRunning(),
              "starting without scripts/download_market_data.py fails cleanly");

        updater.stop();
        check(!updater.isRunning(), "stopping an idle updater is harmless");
    }

    // --- Failed reload keeps the previous snapshot ------------------------
    {
        MarketService service;
        check(service.load(marketDirectory), "service loads the real snapshot first");
        const std::size_t instrumentsBefore = service.instruments().size();
        const std::size_t pricesBefore = service.priceRecordCount();

        const std::filesystem::path empty = makeFixtureDirectory("empty_reload");
        check(!service.load(empty.string()),
              "reloading from an empty folder reports failure");
        check(service.isLoaded() && service.instruments().size() == instrumentsBefore &&
                  service.priceRecordCount() == pricesBefore,
              "a failed reload keeps the previous snapshot and indexes usable");
        check(!service.loadError().empty(), "the failed reload still exposes its error");
    }
}

} // namespace test
} // namespace marketlab

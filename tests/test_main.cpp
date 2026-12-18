// Console entry point for every MarketLab test suite. No SFML window is
// created, so the binary runs in a terminal or in CI.
//
// Usage:
//   MarketLabTests.exe [marketDirectory]
//
// Exit code 0 means every check passed.

#include <iostream>
#include <string>

#include "TestSupport.hpp"
#include "TestSuites.hpp"

int main(int argc, char** argv)
{
    const std::string marketDirectory = argc > 1 ? argv[1] : "data/market";

    std::cout << "MarketLab test suite\n";
    std::cout << "====================\n";
    std::cout << "Market data directory: " << marketDirectory << '\n';

    marketlab::test::runMarketDataTests(marketDirectory);
    marketlab::test::runMarketServiceTests(marketDirectory);
    marketlab::test::runHashTableTests();
    marketlab::test::runPriceBstTests();
    marketlab::test::runTradeLinkedListTests();
    marketlab::test::runDecisionTreeTests();
    marketlab::test::runSectorGraphTests();
    marketlab::test::runTradingServiceTests(marketDirectory);
    marketlab::test::runTradingDifferentPriceTests();
    marketlab::test::runAccountRepositoryTests();
    marketlab::test::runUiLayoutTests();
    marketlab::test::runDashboardModelTests(marketDirectory);
    marketlab::test::runMarketFilterTests();
    marketlab::test::runTradeTicketTests(marketDirectory);
    marketlab::test::runTradePersistenceTests(marketDirectory);
    marketlab::test::runMarketDataUpdaterTests(marketDirectory);
    marketlab::test::runToastTests();

    return marketlab::test::finish();
}

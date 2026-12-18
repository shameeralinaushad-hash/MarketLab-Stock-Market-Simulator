#pragma once

#include <string>

namespace marketlab
{
namespace test
{

// Each suite is defined in its own .cpp file and called from test_main.cpp.
// Splitting them keeps failures easy to locate and mirrors the structure of
// docs/TEST_PLAN.md.

void runMarketDataTests(const std::string& marketDirectory);
void runMarketServiceTests(const std::string& marketDirectory);
void runHashTableTests();
void runPriceBstTests();
void runTradeLinkedListTests();
void runDecisionTreeTests();
void runSectorGraphTests();
void runTradingServiceTests(const std::string& marketDirectory);
void runTradingDifferentPriceTests();
void runAccountRepositoryTests();
void runUiLayoutTests();
void runDashboardModelTests(const std::string& marketDirectory);
void runMarketFilterTests();
void runTradeTicketTests(const std::string& marketDirectory);
void runTradePersistenceTests(const std::string& marketDirectory);
void runMarketDataUpdaterTests(const std::string& marketDirectory);
void runToastTests();

} // namespace test
} // namespace marketlab

cmake_minimum_required(VERSION 3.24)

project(MarketLab VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# The repository ships a portable SFML 3 installation under .tools/ so the
# project does not depend on a system-wide SFML install.
if(EXISTS "${CMAKE_SOURCE_DIR}/.tools/sfml/lib/cmake/SFML/SFMLConfig.cmake")
    list(APPEND CMAKE_PREFIX_PATH "${CMAKE_SOURCE_DIR}/.tools/sfml")
endif()

# Link SFML statically so the executable is a single self-contained file. The
# portable toolchain is a UCRT MinGW-w64 GCC build matching the runtime the
# SFML 3.1.0 binaries were compiled against, so the static archives link
# cleanly against the C++ runtime.
set(SFML_STATIC_LIBRARIES ON)

find_package(SFML 3 REQUIRED COMPONENTS Graphics Window System)

if(MSVC)
    set(MARKETLAB_WARNINGS /W4 /permissive-)
else()
    set(MARKETLAB_WARNINGS -Wall -Wextra -Wpedantic)
endif()

# Domain models, CSV repositories and services. Deliberately free of SFML so
# the same code serves the GUI and the headless test executable.
add_library(marketlab_core STATIC
    src/persistence/AccountRepository.cpp
    src/persistence/CsvMarketRepository.cpp
    src/services/MarketDataUpdater.cpp
    src/services/MarketService.cpp
    src/services/TradingService.cpp
    src/structures/PriceBST.cpp
    src/structures/SectorGraph.cpp
    src/structures/SignalDecisionTree.cpp
    src/structures/StockHashTable.cpp
    src/structures/TradeLinkedList.cpp
    src/services/TradingService.hpp
    src/ui/DashboardModel.cpp
    src/ui/Formatting.cpp
    src/ui/Layout.cpp
    src/ui/MarketFilters.cpp
    src/ui/Toast.cpp
    src/ui/TradeTicket.cpp
)
target_include_directories(marketlab_core PUBLIC src)
target_compile_options(marketlab_core PRIVATE ${MARKETLAB_WARNINGS})

add_executable(MarketLab
    src/main.cpp
    src/app/Application.cpp
    src/ui/Draw.cpp
    src/ui/UiFonts.cpp
    src/ui/components/Button.cpp
    src/ui/components/ChartPanel.cpp
    src/ui/components/IndexPanel.cpp
    src/ui/components/MarketTable.cpp
    src/ui/components/MetricCard.cpp
    src/ui/components/PortfolioPreview.cpp
    src/ui/components/Sidebar.cpp
    src/ui/components/TopBar.cpp
    src/ui/screens/DashboardPage.cpp
    src/ui/screens/DashboardScreen.cpp
    src/ui/screens/HistoryPage.cpp
    src/ui/screens/MarketsPage.cpp
    src/ui/screens/PortfolioPage.cpp
    src/ui/screens/SectorGraphPage.cpp
    src/ui/screens/SettingsPage.cpp
    src/ui/screens/SignalsPage.cpp
)
target_link_libraries(MarketLab PRIVATE marketlab_core SFML::Graphics SFML::Window SFML::System)
target_compile_options(MarketLab PRIVATE ${MARKETLAB_WARNINGS})

# The entry point opts into per-monitor DPI awareness on Windows.
if(WIN32)
    target_link_libraries(MarketLab PRIVATE user32)
endif()

# Console test runner: no window, no SFML, safe to run anywhere.
add_executable(MarketLabTests
    tests/test_main.cpp
    tests/test_market_data.cpp
    tests/test_market_service.cpp
    tests/test_hash_table.cpp
    tests/test_price_bst.cpp
    tests/test_trade_linked_list.cpp
    tests/test_decision_tree.cpp
    tests/test_sector_graph.cpp
    tests/test_trading_service.cpp
    tests/test_account_repository.cpp
    tests/test_ui_layout.cpp
    tests/test_dashboard_model.cpp
    tests/test_market_filters.cpp
    tests/test_trade_ticket.cpp
    tests/test_trade_persistence.cpp
    tests/test_market_data_updater.cpp
    tests/test_toast.cpp
)
target_include_directories(MarketLabTests PRIVATE tests)
target_link_libraries(MarketLabTests PRIVATE marketlab_core)
target_compile_options(MarketLabTests PRIVATE ${MARKETLAB_WARNINGS})

# The C++ runtime is linked statically so that no MinGW DLLs have to be shipped
# next to the binaries.
if(MINGW)
    target_link_options(MarketLab PRIVATE -static)
    target_link_options(MarketLabTests PRIVATE -static)
endif()

#if defined(_WIN32)
#ifndef WINVER
#define WINVER 0x0A00
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#endif

#include "app/Application.hpp"

#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string>

#include "domain/Instrument.hpp"
#include "persistence/AccountRepository.hpp"
#include "ui/Formatting.hpp"
#include "ui/Theme.hpp"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace marketlab
{

namespace
{
constexpr unsigned int minimumWidth = 1100;
constexpr unsigned int minimumHeight = 700;
constexpr const char* windowTitle = "MarketLab - Stock Market Simulator";

// Start with a window that fills a comfortable part of the desktop instead of a
// small 1440x900 box. The UI scales with DPI, so the logical design size stays
// close to 1344x816 on a 1920x1200 125% display.
sf::Vector2u initialWindowSize()
{
    const sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
    const unsigned int usableWidth =
        desktop.size.x > 120u ? desktop.size.x - 120u : desktop.size.x;
    const unsigned int usableHeight =
        desktop.size.y > 180u ? desktop.size.y - 180u : desktop.size.y;
    const unsigned int width = std::min({1680u, usableWidth});
    const unsigned int height = std::min({1040u, usableHeight});
    return {std::max(width, minimumWidth), std::max(height, minimumHeight)};
}

// The executable may be started from the project root or from build/bin, so
// look in the usual places before giving up.
const char* const marketDataCandidates[] = {
    "data/market",
    "../data/market",
    "../../data/market",
};

// Insert thousands separators into a count for the status line.
std::string groupDigits(std::size_t value)
{
    std::string digits = std::to_string(value);
    for (int index = static_cast<int>(digits.size()) - 3; index > 0; index -= 3)
    {
        digits.insert(static_cast<std::size_t>(index), ",");
    }
    return digits;
}
} // namespace

Application::Application()
    : window_(sf::VideoMode(initialWindowSize()), windowTitle),
      tradingService_(marketService_),
      dashboard_(marketService_, tradingService_)
{
    window_.setFramerateLimit(60);
    window_.setMinimumSize(sf::Vector2u{minimumWidth, minimumHeight});
    applyDisplayDensity();

    loadMarketData();
    projectRoot_ = resolveProjectRoot();
    userDataDirectory_ = resolveUserDataDirectory();
    loadAccount(userDataDirectory_);

    // The dashboard model is rebuilt after the account has been restored so
    // every card and holding reflects the live account, not the defaults.
    std::string fontError;
    if (!dashboard_.loadAssets(fontError))
    {
        std::cerr << fontError << '\n';
    }
    dashboard_.setAccountRestoreFailed(accountRestoreFailed_);
    dashboard_.setSaveHandler([this](std::string& errorMessage) {
        return saveAccount(errorMessage);
    });
    dashboard_.setMarketUpdateHandler([this](std::string& errorMessage) {
        return startMarketUpdate(errorMessage);
    });
    dashboard_.refresh();
}

int Application::run()
{
    while (window_.isOpen())
    {
        processEvents();
        pollMarketUpdate();
        render();
    }

    // Normal exit: persist the account so the next launch resumes exactly here.
    std::string saveError;
    if (!saveAccount(saveError))
    {
        std::cerr << "Account not saved on exit: " << saveError << '\n';
    }
    return 0;
}

void Application::processEvents()
{
    while (const std::optional event = window_.pollEvent())
    {
        if (event->is<sf::Event::Closed>())
        {
            window_.close();
        }
        else if (const auto* resized = event->getIf<sf::Event::Resized>())
        {
            onResize(resized->size);
        }
        else if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>())
        {
            if (keyPressed->code == sf::Keyboard::Key::Escape && !dashboard_.isInteracting())
            {
                window_.close();
            }
        }

        if (window_.isOpen())
        {
            dashboard_.handleEvent(*event, window_.getSize());
        }
    }
}

void Application::render()
{
    window_.clear(ui::theme::background);
    dashboard_.render(window_, window_.getSize());
    window_.display();
}

void Application::onResize(const sf::Vector2u& size)
{
    const auto width = static_cast<float>(size.x);
    const auto height = static_cast<float>(size.y);

    window_.setView(sf::View(sf::FloatRect(sf::Vector2f(0.f, 0.f), sf::Vector2f(width, height))));
    // The window may have moved to a monitor with a different DPI.
    applyDisplayDensity();
}

float Application::detectMonitorScale() const
{
#if defined(_WIN32)
    if (const HWND handle = window_.getNativeHandle())
    {
        const UINT dpi = GetDpiForWindow(handle);
        if (dpi > 0)
        {
            return static_cast<float>(dpi) / 96.0f;
        }
    }
#endif
    return 1.0f;
}

void Application::applyDisplayDensity()
{
    dashboard_.setDisplayDensity(detectMonitorScale());
}

std::string Application::findMarketDataDirectory() const
{
    for (const char* candidate : marketDataCandidates)
    {
        const std::filesystem::path directory(candidate);
        if (std::filesystem::exists(directory / "instruments.csv") &&
            std::filesystem::exists(directory / "prices.csv"))
        {
            return directory.string();
        }
    }
    return {};
}

void Application::loadMarketData()
{
    const std::string directory = findMarketDataDirectory();
    if (directory.empty())
    {
        std::cerr << "Market data not found (looked for data/market/instruments.csv).\n"
                  << "Run: python scripts/download_market_data.py\n";
        return;
    }

    if (!marketService_.load(directory))
    {
        std::cerr << "Market data could not be loaded: " << marketService_.loadError() << '\n';
        return;
    }

    marketDataDirectory_ = directory;

    std::cout << "Market data: " << marketService_.instruments().size() << " instruments, "
              << marketService_.priceRecordCount() << " price records (from " << directory << ")\n";
    std::cout << "Indexes: " << marketService_.tickerIndex().size() << " tickers in hash table, "
              << marketService_.stocksByPrice().size() << " tradable instruments in price BST, "
              << marketService_.sectorGraph().vertexCount() << " sector-graph vertices / "
              << marketService_.sectorGraph().edgeCount() << " edges\n";

    for (const std::string& warning : marketService_.warnings())
    {
        std::cerr << "  warning: " << warning << '\n';
    }
}

std::string Application::resolveProjectRoot() const
{
    // Prefer the folder that contains the loaded market snapshot (…/data/market
    // -> project root); fall back to walking up from the working directory.
    if (!marketDataDirectory_.empty())
    {
        const std::string root = findProjectRootForMarketDirectory(marketDataDirectory_);
        if (!root.empty())
        {
            return root;
        }
    }

    std::error_code error;
    const std::filesystem::path workingDirectory = std::filesystem::current_path(error);
    if (error)
    {
        return {};
    }
    return findProjectRoot(workingDirectory.string());
}

bool Application::startMarketUpdate(std::string& errorMessage)
{
    errorMessage.clear();
    if (marketUpdater_.isRunning())
    {
        errorMessage = "A market data update is already running.";
        return false;
    }
    if (projectRoot_.empty())
    {
        errorMessage =
            "scripts/download_market_data.py was not found. Start MarketLab from the project folder.";
        return false;
    }

    std::error_code error;
    const std::filesystem::path root = std::filesystem::u8path(projectRoot_);
    std::filesystem::path marketDirectory =
        marketDataDirectory_.empty() ? (root / "data" / "market")
                                     : std::filesystem::u8path(marketDataDirectory_);
    marketDirectory = std::filesystem::weakly_canonical(marketDirectory, error);
    if (error)
    {
        error.clear();
        marketDirectory = std::filesystem::absolute(marketDirectory, error);
    }
    if (error)
    {
        errorMessage = "Could not resolve the market data folder.";
        return false;
    }

    const std::filesystem::path staging =
        std::filesystem::temp_directory_path(error) / "marketlab_market_update";
    if (error)
    {
        errorMessage = "Could not find a temporary folder for the update.";
        return false;
    }

    if (!prepareMarketUpdateStaging(marketDirectory.string(), staging.string(), errorMessage))
    {
        return false;
    }
    if (!marketUpdater_.start(projectRoot_, staging.string(), errorMessage))
    {
        return false;
    }

    stagingDirectory_ = staging.string();
    updateMarketDirectory_ = marketDirectory.string();
    std::cout << "Market data update started: scripts/download_market_data.py -> "
              << stagingDirectory_ << '\n';
    return true;
}

void Application::pollMarketUpdate()
{
    MarketUpdateResult result;
    if (!marketUpdater_.takeResult(result))
    {
        return;
    }

    if (!result.success)
    {
        std::cerr << "Market data update failed: " << result.headline << " - " << result.detail
                  << '\n';
        dashboard_.notifyMarketUpdateFinished(false, result.headline, result.detail);
        return;
    }

    // Validate the staged snapshot before touching the live market files.
    MarketService candidate;
    if (!candidate.load(stagingDirectory_))
    {
        const std::string detail = candidate.loadError();
        std::cerr << "Downloaded market data could not be validated: " << detail << '\n';
        dashboard_.notifyMarketUpdateFinished(false, "Downloaded data is invalid", detail);
        return;
    }

    std::string publishError;
    if (!publishStagedMarketUpdate(stagingDirectory_, updateMarketDirectory_, publishError))
    {
        std::cerr << publishError << '\n';
        dashboard_.notifyMarketUpdateFinished(false, "Update could not be saved", publishError);
        return;
    }

    const bool wasLoaded = marketService_.isLoaded();
    if (!marketService_.load(updateMarketDirectory_))
    {
        const std::string detail = marketService_.loadError();
        std::cerr << "Updated market data could not be loaded: " << detail << '\n';
        dashboard_.notifyMarketUpdateFinished(false, "Updated data could not be loaded", detail);
        return;
    }
    marketDataDirectory_ = updateMarketDirectory_;

    std::cout << "Market data updated: " << marketService_.instruments().size() << " instruments, "
              << marketService_.priceRecordCount() << " price records (from " << marketDataDirectory_
              << ")\n";
    for (const std::string& warning : marketService_.warnings())
    {
        std::cerr << "  warning: " << warning << '\n';
    }

    // If the app started without any market data, the saved account could not be
    // validated yet. Try restoring it now that a snapshot is available.
    if (!wasLoaded)
    {
        userDataDirectory_ = resolveUserDataDirectory();
        accountRestoreFailed_ = false;
        loadAccount(userDataDirectory_);
        dashboard_.setAccountRestoreFailed(accountRestoreFailed_);
    }

    std::string asOfDate;
    for (const Instrument& instrument : marketService_.instruments())
    {
        if (!instrument.history.empty() && instrument.history.back().date > asOfDate)
        {
            asOfDate = instrument.history.back().date;
        }
    }

    std::string detail = groupDigits(marketService_.instruments().size()) + " instruments, " +
                         groupDigits(marketService_.priceRecordCount()) + " daily closes";
    if (!asOfDate.empty())
    {
        detail += " - latest session " + ui::formatDateLong(asOfDate);
    }
    dashboard_.notifyMarketUpdateFinished(true, "Market data updated", detail);
}

std::string Application::resolveUserDataDirectory() const
{
    // The account is kept beside the market snapshot: data/market -> data/user.
    if (!marketDataDirectory_.empty())
    {
        const std::filesystem::path marketDirectory(marketDataDirectory_);
        return (marketDirectory.parent_path() / "user").string();
    }
    return (std::filesystem::path("data") / "user").string();
}

bool Application::isTradableSymbol(const std::string& symbol) const
{
    const Instrument* instrument = marketService_.findInstrument(symbol);
    return instrument != nullptr && instrument->tradable;
}

void Application::loadAccount(const std::string& userDataDirectory)
{
    AccountState state;
    std::string error;

    const AccountLoadResult result = AccountRepository::load(
        userDataDirectory, state, error,
        [this](const std::string& symbol) { return isTradableSymbol(symbol); });

    if (result == AccountLoadResult::NoAccount)
    {
        std::cout << "No saved account in " << userDataDirectory << "; starting with USD "
                  << std::fixed << std::setprecision(2) << kStartingCash
                  << " virtual cash.\n";
        return;
    }

    if (result == AccountLoadResult::Failed)
    {
        // Never reset or overwrite a damaged account: report it and keep the
        // saved files exactly as they are.
        accountRestoreFailed_ = true;
        std::cerr << "Saved account could not be loaded: " << error << '\n'
                  << "Starting a fresh session without overwriting the saved files.\n";
        return;
    }

    if (!tradingService_.applyState(state, error))
    {
        accountRestoreFailed_ = true;
        std::cerr << "Saved account is inconsistent: " << error << '\n'
                  << "Starting a fresh session without overwriting the saved files.\n";
        return;
    }

    std::cout << "Account restored from " << userDataDirectory << ": cash USD "
              << std::fixed << std::setprecision(2) << tradingService_.getCash() << ", "
              << tradingService_.holdings().size() << " position(s), "
              << tradingService_.getTradeHistory().size() << " transaction(s).\n";
}

bool Application::saveAccount(std::string& errorMessage) const
{
    errorMessage.clear();
    if (accountRestoreFailed_)
    {
        errorMessage = "The previous save failed to load, so those files were left untouched.";
        std::cerr << "Account not saved: " << errorMessage << '\n';
        return false;
    }

    if (!AccountRepository::save(tradingService_.exportState(), userDataDirectory_, errorMessage))
    {
        std::cerr << "Account could not be saved: " << errorMessage << '\n';
        return false;
    }

    std::cout << "Account saved to " << userDataDirectory_ << ".\n";
    return true;
}

} // namespace marketlab

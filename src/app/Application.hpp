#pragma once

#include <string>

#include <SFML/Graphics.hpp>

#include "services/MarketDataUpdater.hpp"
#include "services/MarketService.hpp"
#include "services/TradingService.hpp"
#include "ui/screens/DashboardScreen.hpp"

namespace marketlab
{

class Application
{
public:
    Application();

    int run();

private:
    void processEvents();
    void render();
    void onResize(const sf::Vector2u& size);

    /// Physical pixels per design unit for the current monitor (1.0 at 96 DPI,
    /// 1.25 at 120 DPI). The layout turns this into a full UI density.
    float detectMonitorScale() const;
    void applyDisplayDensity();

    /// Locate and load the market snapshot once at startup. A missing or broken
    /// dataset is reported on the console instead of crashing the application.
    void loadMarketData();
    std::string findMarketDataDirectory() const;

    /// Locate the project root that contains scripts/download_market_data.py.
    std::string resolveProjectRoot() const;

    /// Start the on-demand download on a background thread. Returns false and
    /// fills `errorMessage` when the script or staging folder is unavailable.
    bool startMarketUpdate(std::string& errorMessage);

    /// Poll once per frame. When the worker finished, validate and publish the
    /// staged snapshot, reload MarketService and notify the dashboard.
    void pollMarketUpdate();

    /// The account lives beside the market data as `data/user/`.
    std::string resolveUserDataDirectory() const;

    /// Restore the saved account, or start a fresh one for a first-time user.
    void loadAccount(const std::string& userDataDirectory);

    /// Persist the account. Returns false and fills `errorMessage` when the
    /// write failed, or when startup could not read existing files so a corrupt
    /// account is never overwritten.
    bool saveAccount(std::string& errorMessage) const;

    bool isTradableSymbol(const std::string& symbol) const;

    sf::RenderWindow window_;
    MarketService marketService_;
    std::string marketDataDirectory_;
    TradingService tradingService_;
    std::string userDataDirectory_;
    bool accountRestoreFailed_ = false;
    MarketDataUpdater marketUpdater_;
    std::string projectRoot_;
    std::string stagingDirectory_;
    std::string updateMarketDirectory_;
    ui::screens::DashboardScreen dashboard_;
};

} // namespace marketlab

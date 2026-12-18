#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include <SFML/Graphics.hpp>
#include <SFML/System/Clock.hpp>
#include <SFML/Window/Event.hpp>

#include "services/MarketService.hpp"
#include "services/TradingService.hpp"
#include "ui/DashboardModel.hpp"
#include "ui/Layout.hpp"
#include "ui/Toast.hpp"
#include "ui/UiFonts.hpp"
#include "ui/UiState.hpp"

namespace marketlab
{
namespace ui
{
namespace screens
{

/// Owns the application shell: fonts, interaction state and the data snapshot
/// that the reusable components draw. Application only forwards events and
/// render calls, so no layout or trading calculation lives in the window class.
///
/// Every page shares the same sidebar/top bar and the same `AppUiState`, so the
/// selected instrument, search text and account stay consistent while moving
/// between Dashboard, Markets, Portfolio, Trade History and Settings.
class DashboardScreen
{
public:
    /// Persist the live account. Returns false and fills `errorMessage` when the
    /// save failed; the screen then reports the failure in the ticket instead of
    /// pretending the trade survived a restart.
    using SaveHandler = std::function<bool(std::string& errorMessage)>;

    /// Start the on-demand market-data download. Returns false and fills
    /// `errorMessage` when the background job could not be started (for example
    /// because the script is missing). Completion arrives asynchronously through
    /// notifyMarketUpdateFinished().
    using MarketUpdateHandler = std::function<bool(std::string& errorMessage)>;

    DashboardScreen(const MarketService& market, TradingService& trading);

    /// Load the bundled font family (with a system fallback). Returns false and
    /// fills `errorMessage` only when no usable font exists.
    bool loadAssets(std::string& errorMessage);

    /// Preferred density from the monitor DPI. The layout caps it against the
    /// window size so the minimum window still gets a full-size UI.
    void setDisplayDensity(float density) { displayDensity_ = density; }

    /// Rebuild the view model from the current market snapshot and account.
    void refresh();

    /// Install the persistence callback used after every successful trade.
    void setSaveHandler(SaveHandler handler) { saveHandler_ = std::move(handler); }

    /// Install the callback that starts the background market-data update.
    void setMarketUpdateHandler(MarketUpdateHandler handler)
    {
        marketUpdateHandler_ = std::move(handler);
    }

    /// Called by Application once the background download and snapshot reload
    /// have finished. Refreshes every page and shows the result on Settings and
    /// in the toast.
    void notifyMarketUpdateFinished(bool success, const std::string& headline,
                                    const std::string& detail);

    /// Update hover/selection state and handle clicks, typing and scrolling.
    void handleEvent(const sf::Event& event, const sf::Vector2u& windowSize);

    /// Recompute the responsive layout and draw the current page.
    void render(sf::RenderTarget& target, const sf::Vector2u& windowSize);

    NavItem selectedNav() const { return state_.selectedNav; }

    /// True while text entry or an order confirmation is active, so the window
    /// does not close on Escape in the middle of a ticket.
    bool isInteracting() const
    {
        return state_.searchFocused || state_.quantityFocused || state_.confirming;
    }

    /// Set when the saved account could not be loaded; the top bar then shows a
    /// warning instead of the normal historical-data status.
    void setAccountRestoreFailed(bool failed) { accountRestoreFailed_ = failed; }

private:
    const MarketService& market_;
    TradingService& trading_;

    UiFonts fonts_;
    AppUiState state_;
    DashboardModel model_;
    AppLayout layout_;
    SaveHandler saveHandler_;
    MarketUpdateHandler marketUpdateHandler_;
    bool accountRestoreFailed_ = false;
    float displayDensity_ = 1.0f;

    Toast toast_;
    sf::Clock frameClock_;

    /// Reject an order: the ticket keeps the precise reason, while the toast
    /// shows a short, readable headline with that reason underneath.
    void notifyRejected(const std::string& reason);

    std::vector<MarketRowModel> filteredRows() const;

    void updateLayout(float width, float height);
    void updateHover(float x, float y);
    void clampScrolls();
    void selectPage(NavItem page);
    void selectSymbol(const std::string& symbol);
    void clearFeedback();
    void notify(const std::string& message, const std::string& detail, bool error);

    void handleClick(float x, float y);
    void handleKeyPressed(const sf::Event::KeyPressed& key);
    void handleTextEntered(char32_t character);
    void handleWheel(float delta, float x, float y);

    void handleMarketsClick(float x, float y);
    void handleSectorGraphClick(float x, float y);
    void requestMarketUpdate();
    void changeQuantity(int delta);
    void requestTrade(TradeAction action);
    void confirmPendingTrade();
    void cancelPendingTrade();

    void drawPage(sf::RenderTarget& target);
    void drawToast(sf::RenderTarget& target, const sf::Vector2u& windowSize);
};

} // namespace screens
} // namespace ui
} // namespace marketlab

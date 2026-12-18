#pragma once

#include <string>

#include "domain/Trade.hpp"

namespace marketlab
{

class MarketService;
class TradingService;

namespace ui
{

/// The two directions a paper order can take.
enum class TradeAction
{
    Buy,
    Sell
};

/// Result of checking a ticket against the live account and the snapshot.
///
/// The struct contains no SFML types and never executes anything, so the
/// headless suite can verify every rejection message the UI shows.
struct TradePreview
{
    bool valid = false;
    std::string problem;      ///< Empty when `valid`; otherwise a user-facing reason.
    std::string symbol;
    TradeAction action = TradeAction::Buy;
    int quantity = 0;
    int heldQuantity = 0;     ///< Units currently owned, before the order.
    double price = 0.0;       ///< Latest historical close, rounded to cents.
    double total = 0.0;       ///< Whole-unit transaction value.
    double cash = 0.0;        ///< Available cash before the order.
    bool commodity = false;   ///< Gold/silver/oil trade in units, not shares.
};

/// Outcome of an executed order. `message` is suitable for the ticket status.
struct TradeExecution
{
    bool success = false;
    std::string message;
    bool hasTrade = false;
    Trade trade;
};

/// Parse a signed whole number from the ticket's text field.
///
/// Empty text, fractions and non-numeric characters are rejected. Negative
/// values are parsed (so validation can explain the problem) but never clamped.
bool parseQuantity(const std::string& text, int& quantity);

/// Validate an order without changing the account. This wraps the same checks
/// TradingService performs, but also produces the specific message the UI needs.
TradePreview previewTrade(const MarketService& market, const TradingService& trading,
                          const std::string& symbol, TradeAction action, int quantity);

/// Re-validate through `previewTrade`, then execute through the existing
/// TradingService. Trading rules stay in the backend; this function only maps
/// the request to a message. Unknown symbols, indices, zero/negative
/// quantities, insufficient cash and overselling are all rejected.
TradeExecution executeTrade(TradingService& trading, const MarketService& market,
                            const std::string& symbol, TradeAction action, int quantity);

} // namespace ui
} // namespace marketlab

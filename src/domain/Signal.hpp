#pragma once

#include <string>
#include <vector>

namespace marketlab
{

/// The three outcomes the rule-based trend model can produce.
enum class SignalType
{
    Buy,
    Hold,
    Sell
};

/// Human-readable name for a signal; used by the UI and by test messages.
inline const char* toString(SignalType type)
{
    switch (type)
    {
    case SignalType::Buy:
        return "BUY";
    case SignalType::Sell:
        return "SELL";
    case SignalType::Hold:
        return "HOLD";
    }
    return "HOLD";
}

/// Result of evaluating the decision tree.
///
/// `explanation` always describes the rule path that was taken, so the UI can
/// show *why* a recommendation appeared. This is an educational trend
/// indicator, not a prediction of future returns.
///
/// When fewer than 20 observations exist the result is HOLD and `sma20` is 0,
/// because a 20-day average cannot be computed from that history.
struct Signal
{
    SignalType type = SignalType::Hold;
    std::string explanation;
    double sma5 = 0.0;
    double sma20 = 0.0;
    /// Ordered rule checks taken from the root to the leaf, e.g.
    /// "SMA5 349.42 > SMA20 351.80 -> false", ending with "Leaf -> SELL".
    /// The guard short-circuit (fewer than 20 observations) contributes one step.
    std::vector<std::string> steps;
};

} // namespace marketlab

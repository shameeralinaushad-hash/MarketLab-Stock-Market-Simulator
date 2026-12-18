#pragma once

#include <string>

namespace marketlab
{

/// Direction of a paper-trading transaction.
enum class TradeSide
{
    Buy,
    Sell
};

/// Text form used in CSVs and the UI.
inline const char* toString(TradeSide side)
{
    return side == TradeSide::Buy ? "BUY" : "SELL";
}

/// One executed transaction.
///
/// `total` is stored rather than recomputed so the trade log preserves exactly
/// what the trading engine charged at execution time.
struct Trade
{
    long long id = 0;    ///< Unique, increasing transaction id.
    std::string dateTime; ///< Local time, "YYYY-MM-DD HH:MM:SS".
    std::string symbol;
    TradeSide side = TradeSide::Buy;
    int quantity = 0;
    double price = 0.0; ///< Execution price per share.
    double total = 0.0; ///< quantity * price.
};

} // namespace marketlab

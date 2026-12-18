#pragma once

#include <string>

namespace marketlab
{

/// One open position in the virtual portfolio.
///
/// `totalCost` is the remaining cost basis (quantity * average cost). It is
/// stored rather than recomputed so the persisted account and the trading
/// engine agree to the cent.
struct Holding
{
    std::string symbol;
    int quantity = 0;
    double avgCost = 0.0;   // weighted average purchase price per share
    double totalCost = 0.0; // remaining cost basis = quantity * avgCost
};

} // namespace marketlab

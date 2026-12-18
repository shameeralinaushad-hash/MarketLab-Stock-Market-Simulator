#pragma once

#include <vector>

#include "domain/Holding.hpp"
#include "domain/Trade.hpp"

namespace marketlab
{

/// Every account starts with this much virtual cash. Kept in one place so the
/// trading engine and the persistence layer cannot drift apart.
constexpr double kStartingCash = 100000.0;

/// Complete, serialisable snapshot of a paper-trading account.
///
/// This is a plain value type shared by the trading engine (which exports and
/// applies it) and the repository (which reads and writes it). It deliberately
/// contains no file handling and no trading rules, so neither layer has to know
/// about the other's responsibilities.
///
/// `holdings` is in ticker order and `trades` is in chronological order
/// (oldest first), matching `TradeLinkedList::toVector()`.
struct AccountState
{
    double cash = kStartingCash;
    double realizedPnL = 0.0;
    long long nextTradeId = 1;
    std::vector<Holding> holdings;
    std::vector<Trade> trades;
};

} // namespace marketlab

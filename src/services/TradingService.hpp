#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "domain/AccountState.hpp"
#include "domain/Holding.hpp"
#include "domain/Trade.hpp"
#include "services/MarketService.hpp"
#include "services/PriceProvider.hpp"
#include "structures/TradeLinkedList.hpp"

namespace marketlab
{

/// Paper-trading account: whole-unit buy/sell, weighted-average cost and P/L.
///
/// The execution price comes from an IPriceProvider. The production constructor
/// wraps a MarketService (latest historical close); a second constructor accepts
/// any provider so tests can choose the simulated price deterministically.
class TradingService {
public:
    /// Production constructor: reads prices from MarketService.
    explicit TradingService(MarketService& marketService);

    /// Injection constructor: reads prices from the supplied provider.
    explicit TradingService(IPriceProvider& priceProvider);

    bool buy(const std::string& symbol, int quantity);
    bool sell(const std::string& symbol, int quantity);

    double getCash() const;
    double getEquity() const;        // cash + market value of holdings
    double getRealizedPnL() const;
    double getUnrealizedPnL() const;
    double getTotalPnL() const;
    std::vector<Trade> getTradeHistory() const;

    /// Current holdings keyed by ticker (used by the portfolio screen and tests).
    const std::map<std::string, Holding>& holdings() const;

    /// Snapshot of cash, holdings and history in a form the repository can save.
    AccountState exportState() const;

    /// Replace this account with a previously saved snapshot.
    ///
    /// The snapshot is checked defensively (finite money, positive quantities,
    /// tradable symbols, increasing transaction ids). On any failure the method
    /// returns false, fills `errorMessage`, and leaves the live account exactly
    /// as it was: nothing is committed until every check has passed.
    bool applyState(const AccountState& state, std::string& errorMessage);

private:
    std::unique_ptr<MarketPriceProvider> ownedProvider_; // set by production ctor
    IPriceProvider* provider_;                           // always valid

    double cash_;
    std::map<std::string, Holding> holdings_;
    TradeLinkedList tradeHistory_;
    long long nextId_;
    double realizedPnL_;

    bool canBuy(const std::string& symbol, int quantity) const;
    bool canSell(const std::string& symbol, int quantity) const;
    bool executeBuy(const std::string& symbol, int quantity);
    bool executeSell(const std::string& symbol, int quantity);
    void updateHolding(const std::string& symbol, int quantity, double price);
    void removeHoldingIfEmpty(const std::string& symbol);
    Trade makeTrade(const std::string& symbol, TradeSide side, int quantity, double price);
    void recordTrade(const Trade& trade);
};

} // namespace marketlab
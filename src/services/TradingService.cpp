#include "TradingService.hpp"

#include <chrono>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <sstream>

#include "domain/Trade.hpp"
#include "services/PriceProvider.hpp"
#include "structures/TradeLinkedList.hpp"

namespace marketlab
{

namespace
{

/// Round to two decimal places (cents) to avoid floating-point drift.
double roundToCents(double value)
{
    return std::round(value * 100.0) / 100.0;
}

} // namespace

TradingService::TradingService(MarketService& marketService)
    : ownedProvider_(new MarketPriceProvider(marketService)),
      provider_(ownedProvider_.get()),
      cash_(kStartingCash),
      nextId_(1),
      realizedPnL_(0.0)
{
}

TradingService::TradingService(IPriceProvider& priceProvider)
    : ownedProvider_(nullptr),
      provider_(&priceProvider),
      cash_(kStartingCash),
      nextId_(1),
      realizedPnL_(0.0)
{
}

bool TradingService::buy(const std::string& symbol, int quantity)
{
    return executeBuy(symbol, quantity);
}

bool TradingService::sell(const std::string& symbol, int quantity)
{
    return executeSell(symbol, quantity);
}

bool TradingService::canBuy(const std::string& symbol, int quantity) const
{
    if (!provider_->isTradable(symbol)) return false;
    if (quantity <= 0) return false;
    double price = 0.0;
    if (!provider_->latestPrice(symbol, price)) return false;
    if (cash_ < static_cast<double>(quantity) * price) return false;
    return true;
}

bool TradingService::canSell(const std::string& symbol, int quantity) const
{
    const auto it = holdings_.find(symbol);
    if (it == holdings_.end()) return false;
    if (quantity <= 0) return false;
    if (quantity > it->second.quantity) return false;
    return true;
}

bool TradingService::executeBuy(const std::string& symbol, int quantity)
{
    if (!canBuy(symbol, quantity)) return false;

    double price = 0.0;
    if (!provider_->latestPrice(symbol, price)) return false;

    // Account in cents: use the same rounded price that is stored on the trade
    // so replaying the saved history reproduces the account exactly.
    price = roundToCents(price);

    cash_ = roundToCents(cash_ - static_cast<double>(quantity) * price);
    updateHolding(symbol, quantity, price);

    recordTrade(makeTrade(symbol, TradeSide::Buy, quantity, price));
    return true;
}

bool TradingService::executeSell(const std::string& symbol, int quantity)
{
    if (!canSell(symbol, quantity)) return false;

    double price = 0.0;
    if (!provider_->latestPrice(symbol, price)) return false;

    price = roundToCents(price);

    cash_ = roundToCents(cash_ + static_cast<double>(quantity) * price);

    auto it = holdings_.find(symbol);
    if (it != holdings_.end()) {
        // Cost basis of the units sold uses the current average cost.
        double costBasis = roundToCents(static_cast<double>(quantity) * it->second.avgCost);
        double proceeds = roundToCents(static_cast<double>(quantity) * price);
        realizedPnL_ = roundToCents(realizedPnL_ + proceeds - costBasis);

        // Reduce quantity and basis proportionally; the average cost is unchanged.
        it->second.quantity -= quantity;
        it->second.totalCost =
            roundToCents(static_cast<double>(it->second.quantity) * it->second.avgCost);
        removeHoldingIfEmpty(symbol);
    }

    recordTrade(makeTrade(symbol, TradeSide::Sell, quantity, price));
    return true;
}

void TradingService::recordTrade(const Trade& trade)
{
    tradeHistory_.append(trade);
}

Trade TradingService::makeTrade(const std::string& symbol, TradeSide side, int quantity, double price)
{
    Trade trade;
    trade.id = nextId_++;
    auto now = std::chrono::system_clock::now();
    std::time_t tt = std::chrono::system_clock::to_time_t(now);
    std::tm tm;
#ifdef _WIN32
    localtime_s(&tm, &tt);
#else
    localtime_r(&tt, &tm);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    trade.dateTime = oss.str();
    trade.symbol = symbol;
    trade.side = side;
    trade.quantity = quantity;
    trade.price = roundToCents(price);
    trade.total = roundToCents(static_cast<double>(quantity) * price);
    return trade;
}

void TradingService::updateHolding(const std::string& symbol, int quantity, double price)
{
    auto it = holdings_.find(symbol);
    if (it == holdings_.end()) {
        Holding holding;
        holding.symbol = symbol;
        holding.quantity = quantity;
        holding.avgCost = roundToCents(price);
        holding.totalCost = roundToCents(static_cast<double>(quantity) * price);
        holdings_[symbol] = holding;
    } else {
        double oldQuantity = static_cast<double>(it->second.quantity);
        double oldAvgCost = it->second.avgCost;
        double newQuantity = static_cast<double>(quantity);
        double newAvgCost =
            (oldQuantity * oldAvgCost + newQuantity * price) / (oldQuantity + newQuantity);
        it->second.quantity += quantity;
        it->second.avgCost = roundToCents(newAvgCost);
        it->second.totalCost =
            roundToCents(static_cast<double>(it->second.quantity) * it->second.avgCost);
    }
}

void TradingService::removeHoldingIfEmpty(const std::string& symbol)
{
    const auto it = holdings_.find(symbol);
    if (it != holdings_.end() && it->second.quantity <= 0) {
        holdings_.erase(it);
    }
}

std::vector<Trade> TradingService::getTradeHistory() const
{
    return tradeHistory_.toVector();
}

const std::map<std::string, Holding>& TradingService::holdings() const
{
    return holdings_;
}

AccountState TradingService::exportState() const
{
    AccountState state;
    state.cash = cash_;
    state.realizedPnL = realizedPnL_;
    state.nextTradeId = nextId_;

    state.holdings.reserve(holdings_.size());
    for (const auto& entry : holdings_) {
        state.holdings.push_back(entry.second);
    }
    state.trades = tradeHistory_.toVector();
    return state;
}

bool TradingService::applyState(const AccountState& state, std::string& errorMessage)
{
    // Validate everything into local containers first. The live account is only
    // touched after every check has passed, so a bad snapshot can never leave a
    // half-restored portfolio behind.
    if (!std::isfinite(state.cash) || state.cash < 0.0) {
        errorMessage = "cash balance is not a non-negative amount";
        return false;
    }
    if (!std::isfinite(state.realizedPnL)) {
        errorMessage = "realized profit/loss is not a finite number";
        return false;
    }
    if (state.nextTradeId < 1) {
        errorMessage = "next transaction id must be at least 1";
        return false;
    }

    std::map<std::string, Holding> restoredHoldings;
    for (const Holding& holding : state.holdings) {
        if (!provider_->isTradable(holding.symbol)) {
            errorMessage = "holding '" + holding.symbol + "' is not a tradable stock";
            return false;
        }
        if (holding.quantity <= 0) {
            errorMessage = "holding '" + holding.symbol + "' has a non-positive quantity";
            return false;
        }
        if (!std::isfinite(holding.avgCost) || holding.avgCost <= 0.0 ||
            !std::isfinite(holding.totalCost) || holding.totalCost < 0.0) {
            errorMessage = "holding '" + holding.symbol + "' has invalid cost figures";
            return false;
        }
        restoredHoldings[holding.symbol] = holding;
    }

    long long highestId = 0;
    for (const Trade& trade : state.trades) {
        if (trade.id <= highestId) {
            errorMessage = "transactions are not in strictly increasing id order";
            return false;
        }
        if (!provider_->isTradable(trade.symbol)) {
            errorMessage = "transaction '" + std::to_string(trade.id) + "' references a non-tradable symbol";
            return false;
        }
        if (trade.quantity <= 0) {
            errorMessage = "transaction '" + std::to_string(trade.id) + "' has a non-positive quantity";
            return false;
        }
        if (!std::isfinite(trade.price) || trade.price <= 0.0 ||
            !std::isfinite(trade.total) || trade.total < 0.0) {
            errorMessage = "transaction '" + std::to_string(trade.id) + "' has invalid price figures";
            return false;
        }
        highestId = trade.id;
    }
    if (state.nextTradeId <= highestId) {
        errorMessage = "next transaction id would reuse an existing id";
        return false;
    }

    // Commit: all checks passed.
    cash_ = state.cash;
    realizedPnL_ = state.realizedPnL;
    nextId_ = state.nextTradeId;
    holdings_.swap(restoredHoldings);

    tradeHistory_.clear();
    for (const Trade& trade : state.trades) {
        tradeHistory_.append(trade);
    }
    return true;
}

double TradingService::getCash() const
{
    return cash_;
}

double TradingService::getEquity() const
{
    double marketValue = 0.0;
    for (const auto& entry : holdings_) {
        double price = 0.0;
        if (provider_->latestPrice(entry.first, price)) {
            marketValue += static_cast<double>(entry.second.quantity) * price;
        }
    }
    return roundToCents(cash_ + marketValue);
}

double TradingService::getRealizedPnL() const
{
    return realizedPnL_;
}

double TradingService::getUnrealizedPnL() const
{
    double unrealized = 0.0;
    for (const auto& entry : holdings_) {
        double price = 0.0;
        if (provider_->latestPrice(entry.first, price)) {
            unrealized += static_cast<double>(entry.second.quantity) * price - entry.second.totalCost;
        }
    }
    return roundToCents(unrealized);
}

double TradingService::getTotalPnL() const
{
    return roundToCents(getRealizedPnL() + getUnrealizedPnL());
}

} // namespace marketlab
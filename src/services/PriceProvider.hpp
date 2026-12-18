#pragma once

#include <string>

#include "services/MarketService.hpp"

namespace marketlab
{

/// Minimal price source used by TradingService to execute simulated trades.
///
/// Production uses MarketPriceProvider, which reads the latest historical close
/// from MarketService. Tests supply a tiny in-memory implementation so they can
/// choose the simulated execution price exactly, without touching the market
/// data pipeline and without a mocking framework.
class IPriceProvider
{
public:
    virtual ~IPriceProvider() = default;

    /// True when the symbol exists and is tradable (indices are not tradable).
    virtual bool isTradable(const std::string& symbol) const = 0;

    /// Latest simulated execution price, or false when unavailable.
    virtual bool latestPrice(const std::string& symbol, double& outPrice) const = 0;
};

/// Adapts a MarketService into an IPriceProvider: the execution price is the
/// latest historical close, and tradability comes from the instrument record.
class MarketPriceProvider : public IPriceProvider
{
public:
    explicit MarketPriceProvider(const MarketService& market) : market_(market) {}

    bool isTradable(const std::string& symbol) const override
    {
        const Instrument* instrument = market_.findInstrument(symbol);
        return instrument != nullptr && instrument->tradable;
    }

    bool latestPrice(const std::string& symbol, double& outPrice) const override
    {
        PricePoint point;
        if (!market_.latestPrice(symbol, point)) return false;
        outPrice = point.close;
        return true;
    }

private:
    const MarketService& market_;
};

} // namespace marketlab
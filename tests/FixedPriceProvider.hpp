#pragma once

#include <map>
#include <string>

#include "services/PriceProvider.hpp"

namespace marketlab
{
namespace test
{

/// Controllable in-memory price source for deterministic trading tests.
///
/// A ticker is tradable once a price has been set for it, unless it is marked
/// non-tradable (used to model the display-only indices). Tests call `setPrice`
/// between trades to emulate a changing market without any mocking framework.
class FixedPriceProvider : public IPriceProvider
{
public:
    void setPrice(const std::string& symbol, double price)
    {
        prices_[symbol] = price;
        tradable_[symbol] = true;
    }

    void setNonTradable(const std::string& symbol)
    {
        tradable_[symbol] = false;
    }

    bool isTradable(const std::string& symbol) const override
    {
        const auto it = tradable_.find(symbol);
        return it != tradable_.end() && it->second;
    }

    bool latestPrice(const std::string& symbol, double& outPrice) const override
    {
        const auto it = prices_.find(symbol);
        if (it == prices_.end()) return false;
        outPrice = it->second;
        return true;
    }

private:
    std::map<std::string, double> prices_;
    std::map<std::string, bool> tradable_;
};

} // namespace test
} // namespace marketlab

#include "ui/TradeTicket.hpp"

#include <cmath>
#include <limits>
#include <string>

#include "services/MarketService.hpp"
#include "services/TradingService.hpp"
#include "ui/Formatting.hpp"
#include "util/TextUtils.hpp"

namespace marketlab
{
namespace ui
{

namespace
{

double roundToCents(double value)
{
    return std::round(value * 100.0) / 100.0;
}

std::string unitWord(int quantity, bool commodity)
{
    const std::string noun = commodity ? "unit" : "share";
    return quantity == 1 ? noun : noun + "s";
}

} // namespace

bool parseQuantity(const std::string& text, int& quantity)
{
    const std::string trimmed = trim(text);
    if (trimmed.empty())
    {
        return false;
    }

    std::size_t index = 0;
    if (trimmed[index] == '+' || trimmed[index] == '-')
    {
        ++index;
    }
    if (index == trimmed.size())
    {
        return false;
    }
    for (std::size_t i = index; i < trimmed.size(); ++i)
    {
        if (trimmed[i] < '0' || trimmed[i] > '9')
        {
            return false;
        }
    }

    try
    {
        const long long value = std::stoll(trimmed);
        if (value < std::numeric_limits<int>::min() ||
            value > std::numeric_limits<int>::max())
        {
            return false;
        }
        quantity = static_cast<int>(value);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

TradePreview previewTrade(const MarketService& market, const TradingService& trading,
                          const std::string& symbol, TradeAction action, int quantity)
{
    TradePreview preview;
    preview.symbol = symbol;
    preview.action = action;
    preview.quantity = quantity;
    preview.cash = trading.getCash();

    const auto holding = trading.holdings().find(symbol);
    if (holding != trading.holdings().end())
    {
        preview.heldQuantity = holding->second.quantity;
    }

    const Instrument* instrument = market.findInstrument(symbol);
    if (instrument == nullptr)
    {
        preview.problem = "Unknown ticker '" + symbol + "'.";
        return preview;
    }
    preview.commodity = instrument->instrumentType == InstrumentType::Commodity;

    // Fill in the historical close before any rejection so the ticket can show
    // the real price even for a display-only index.
    PricePoint latest;
    const bool hasPrice = market.latestPrice(symbol, latest);
    if (hasPrice)
    {
        preview.price = roundToCents(latest.close);
        preview.total = roundToCents(static_cast<double>(quantity) * preview.price);
    }

    if (!instrument->tradable)
    {
        preview.problem = "Indices are display-only and cannot be traded.";
        return preview;
    }
    if (quantity <= 0)
    {
        preview.problem = preview.commodity ? "Enter a positive whole number of units."
                                            : "Enter a positive whole number of shares.";
        return preview;
    }
    if (!hasPrice)
    {
        preview.problem = "No historical close is available for " + symbol + ".";
        return preview;
    }


    if (action == TradeAction::Buy)
    {
        if (preview.total > preview.cash + 0.000001)
        {
            preview.problem = "Not enough cash: " + formatMoney(preview.total) +
                              " exceeds available " + formatMoney(preview.cash) + ".";
            return preview;
        }
    }
    else
    {
        if (preview.heldQuantity <= 0)
        {
            preview.problem = "You do not own any " + symbol + " " +
                              unitWord(2, preview.commodity) + ".";
            return preview;
        }
        if (quantity > preview.heldQuantity)
        {
            preview.problem = "You can sell at most " + std::to_string(preview.heldQuantity) +
                              " " + unitWord(preview.heldQuantity, preview.commodity) +
                              " of " + symbol + ".";
            return preview;
        }
    }

    preview.valid = true;
    return preview;
}

TradeExecution executeTrade(TradingService& trading, const MarketService& market,
                            const std::string& symbol, TradeAction action, int quantity)
{
    const TradePreview preview = previewTrade(market, trading, symbol, action, quantity);
    if (!preview.valid)
    {
        return {false, preview.problem, false, {}};
    }

    const bool executed = action == TradeAction::Buy ? trading.buy(symbol, quantity)
                                                     : trading.sell(symbol, quantity);
    if (!executed)
    {
        return {false, "The paper trade could not be executed by the trading service.", false, {}};
    }

    TradeExecution result;
    result.success = true;
    result.hasTrade = true;

    const std::vector<Trade> history = trading.getTradeHistory();
    if (!history.empty())
    {
        result.trade = history.back();
    }

    const std::string verb = action == TradeAction::Buy ? "Bought " : "Sold ";
    result.message = verb + std::to_string(quantity) + " " +
                     unitWord(quantity, preview.commodity) + " of " + symbol + " at " +
                     formatPrice(result.trade.price) + " for " +
                     formatMoney(result.trade.total) + ".";
    return result;
}

} // namespace ui
} // namespace marketlab

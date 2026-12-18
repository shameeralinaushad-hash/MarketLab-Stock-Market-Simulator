// Unit tests for TradeLinkedList: append order, id search, display order,
// removal and clearing.

#include <string>
#include <vector>

#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "structures/TradeLinkedList.hpp"

namespace marketlab
{
namespace test
{
namespace
{

Trade makeTrade(long long id, const std::string& symbol, TradeSide side, int quantity,
                double price, const std::string& dateTime)
{
    Trade trade;
    trade.id = id;
    trade.symbol = symbol;
    trade.side = side;
    trade.quantity = quantity;
    trade.price = price;
    trade.total = static_cast<double>(quantity) * price;
    trade.dateTime = dateTime;
    return trade;
}

} // namespace

void runTradeLinkedListTests()
{
    std::cout << "\n[Suite] TradeLinkedList\n";

    TradeLinkedList list;
    check(list.empty(), "a new list is empty");
    checkEqual(list.size(), 0, "a new list has size zero");
    check(list.findById(1) == nullptr, "search on an empty list returns nullptr");
    check(list.toVector().empty(), "empty list converts to an empty vector");
    check(list.toDisplayVector().empty(), "empty list has no display rows");
    check(!list.removeById(1), "removing from an empty list fails");

    list.clear();
    check(list.empty(), "clearing an empty list is safe");

    list.append(makeTrade(1, "AAPL", TradeSide::Buy, 10, 200.0, "2026-12-08 09:30:00"));
    checkEqual(list.size(), 1, "size after one append");
    check(!list.empty(), "list is no longer empty");

    const Trade* first = list.findById(1);
    check(first != nullptr, "searching by id finds the appended trade");
    if (first != nullptr)
    {
        check(first->symbol == "AAPL", "stored symbol is correct");
        check(first->side == TradeSide::Buy, "stored side is correct");
        check(first->quantity == 10, "stored quantity is correct");
        check(first->price == 200.0, "stored price is correct");
        check(first->total == 2000.0, "stored total is quantity * price");
    }

    list.append(makeTrade(2, "MSFT", TradeSide::Sell, 5, 450.0, "2026-12-08 10:15:00"));
    list.append(makeTrade(3, "NVDA", TradeSide::Buy, 2, 130.0, "2026-12-08 11:45:00"));
    checkEqual(list.size(), 3, "size after three appends");

    const std::vector<Trade> chronological = list.toVector();
    checkEqual(chronological.size(), 3, "toVector returns every trade");
    check(chronological[0].id == 1 && chronological[1].id == 2 && chronological[2].id == 3,
          "toVector preserves insertion (chronological) order");

    const std::vector<Trade> display = list.toDisplayVector();
    checkEqual(display.size(), 3, "toDisplayVector returns every trade");
    check(display[0].id == 3 && display[1].id == 2 && display[2].id == 1,
          "toDisplayVector is newest-first");

    check(list.findById(2) != nullptr && list.findById(2)->symbol == "MSFT",
          "search finds a middle trade");
    check(list.findById(99) == nullptr, "searching an unknown id returns nullptr");

    check(list.removeById(2), "removing a middle trade succeeds");
    checkEqual(list.size(), 2, "size after removing the middle trade");
    check(list.findById(2) == nullptr, "the removed trade is gone");
    check(list.toVector()[0].id == 1 && list.toVector()[1].id == 3,
          "the remaining trades keep their order");

    check(list.removeById(1), "removing the head trade succeeds");
    checkEqual(list.size(), 1, "size after removing the head");
    check(list.toVector().front().id == 3, "the tail remains after head removal");

    check(list.removeById(3), "removing the tail trade succeeds");
    check(list.empty(), "the list is empty after removing everything");
    check(!list.removeById(3), "removing the same trade twice fails");

    // Removing the tail then appending again must update the tail pointer.
    TradeLinkedList reused;
    reused.append(makeTrade(10, "XOM", TradeSide::Buy, 1, 100.0, "2026-12-08 12:00:00"));
    reused.append(makeTrade(11, "JNJ", TradeSide::Buy, 1, 150.0, "2026-12-08 12:01:00"));
    reused.removeById(11);
    reused.append(makeTrade(12, "WMT", TradeSide::Sell, 1, 120.0, "2026-12-08 12:02:00"));
    checkEqual(reused.size(), 2, "append after tail removal keeps the size right");
    check(reused.toVector()[1].id == 12, "append after tail removal links correctly");

    reused.clear();
    check(reused.empty(), "clear removes every trade");
    check(reused.findById(10) == nullptr, "clear also removes earlier ids");
    checkEqual(reused.size(), 0, "size is zero after clear");

    check(std::string(toString(TradeSide::Buy)) == "BUY", "BUY text form");
    check(std::string(toString(TradeSide::Sell)) == "SELL", "SELL text form");
}

} // namespace test
} // namespace marketlab

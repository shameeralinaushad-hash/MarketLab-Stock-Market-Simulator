// Unit tests for StockHashTable: insertion, lookup, collisions, duplicates,
// updates, removal and case normalisation.

#include <string>

#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "structures/StockHashTable.hpp"

namespace marketlab
{
namespace test
{

void runHashTableTests()
{
    std::cout << "\n[Suite] StockHashTable\n";

    StockHashTable table(17);
    check(table.empty(), "a new table is empty");
    checkEqual(table.size(), 0, "a new table has size zero");
    checkEqual(table.longestChain(), 0, "an empty table has no chains");
    check(table.find("AAPL") == nullptr, "unknown key lookup returns nullptr");
    check(!table.remove("AAPL"), "removing from an empty table fails");

    check(table.insert("AAPL", 0), "inserting AAPL reports a new key");
    check(table.insert("MSFT", 1), "inserting MSFT reports a new key");
    check(table.insert("NVDA", 2), "inserting NVDA reports a new key");
    checkEqual(table.size(), 3, "size after three inserts");

    const std::size_t* apple = table.find("AAPL");
    check(apple != nullptr && *apple == 0, "find returns the value stored for AAPL");

    const std::size_t* lower = table.find("aapl");
    check(lower != nullptr && *lower == 0, "lookup normalises to uppercase (aapl)");
    check(table.contains("msft"), "contains is case-insensitive");
    check(table.find("ZZZZ") == nullptr, "unknown ticker returns nullptr");
    check(!table.contains("ZZZZ"), "unknown ticker is not contained");

    // Documented duplicate policy: last write wins, the key is not duplicated.
    check(!table.insert("AAPL", 7), "duplicate insert reports an update");
    checkEqual(table.size(), 3, "duplicate insert does not increase size");
    const std::size_t* updatedApple = table.find("AAPL");
    check(updatedApple != nullptr && *updatedApple == 7, "duplicate insert keeps the new value");

    check(table.update("MSFT", 11), "update of an existing key succeeds");
    check(!table.update("ZZZZ", 99), "update of an unknown key fails");
    checkEqual(table.size(), 3, "update does not change size");

    check(table.loadFactor() > 0.0 && table.loadFactor() < 1.0,
          "load factor stays below one with 3 keys in 17 buckets");

    check(table.remove("MSFT"), "removing an existing key succeeds");
    check(!table.remove("MSFT"), "removing the same key twice fails");
    check(table.find("MSFT") == nullptr, "a removed key is gone");
    checkEqual(table.size(), 2, "size after removal");

    // Force collisions: one bucket means every key shares a single chain.
    StockHashTable colliding(1);
    colliding.insert("AAPL", 0);
    colliding.insert("MSFT", 1);
    colliding.insert("NVDA", 2);

    checkEqual(colliding.bucketCount(), 1, "the collision table has one bucket");
    checkEqual(colliding.longestChain(), 3, "all three keys share one chain");
    check(colliding.find("AAPL") != nullptr && *colliding.find("AAPL") == 0,
          "chained lookup finds AAPL");
    check(colliding.find("MSFT") != nullptr && *colliding.find("MSFT") == 1,
          "chained lookup finds MSFT");
    check(colliding.find("NVDA") != nullptr && *colliding.find("NVDA") == 2,
          "chained lookup finds NVDA");

    check(colliding.remove("MSFT"), "removing a middle node of a chain succeeds");
    checkEqual(colliding.size(), 2, "collision table size after removal");
    check(colliding.find("NVDA") != nullptr && *colliding.find("NVDA") == 2,
          "the chain stays intact after removing the middle node");
    check(colliding.find("AAPL") != nullptr && *colliding.find("AAPL") == 0,
          "the chain stays intact for the head node");

    table.clear();
    check(table.empty(), "clear leaves an empty table");
    check(table.find("AAPL") == nullptr, "clear removes stored keys");

    // Removing the current head of a chain must relink the bucket correctly.
    StockHashTable headRemoval(1);
    headRemoval.insert("A", 1);
    headRemoval.insert("B", 2);
    headRemoval.insert("C", 3);
    check(headRemoval.remove("C"), "removing the most recently inserted chain head succeeds");
    check(headRemoval.find("A") != nullptr && headRemoval.find("B") != nullptr,
          "the rest of the chain remains reachable");
}

} // namespace test
} // namespace marketlab

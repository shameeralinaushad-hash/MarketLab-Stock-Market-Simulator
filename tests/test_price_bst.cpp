// Unit tests for PriceBST: ordering, duplicate prices, search, every removal
// case, range queries and empty-tree behaviour.

#include <string>
#include <vector>

#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "structures/PriceBST.hpp"

namespace marketlab
{
namespace test
{
namespace
{

/// Same composite ordering as the tree: price first, ticker as tie-breaker.
bool sortedBefore(const PriceEntry& left, const PriceEntry& right)
{
    if (left.price != right.price)
    {
        return left.price < right.price;
    }
    return left.symbol < right.symbol;
}

bool isAscending(const std::vector<PriceEntry>& entries)
{
    for (std::size_t i = 1; i < entries.size(); ++i)
    {
        if (!sortedBefore(entries[i - 1], entries[i]))
        {
            return false;
        }
    }
    return true;
}

bool containsSymbol(const std::vector<PriceEntry>& entries, const std::string& symbol)
{
    for (const PriceEntry& entry : entries)
    {
        if (entry.symbol == symbol)
        {
            return true;
        }
    }
    return false;
}

} // namespace

void runPriceBstTests()
{
    std::cout << "\n[Suite] PriceBST\n";

    PriceBST tree;
    check(tree.empty(), "a new tree is empty");
    checkEqual(tree.size(), 0, "a new tree has size zero");
    check(tree.minimum() == nullptr, "an empty tree has no minimum");
    check(tree.maximum() == nullptr, "an empty tree has no maximum");
    check(tree.inOrder().empty(), "empty in-order traversal returns nothing");
    check(tree.reverseInOrder().empty(), "empty reverse traversal returns nothing");
    check(tree.rangeQuery(0.0, 1000.0).empty(), "range query on an empty tree returns nothing");
    check(!tree.contains(100.0, "AAPL"), "search on an empty tree fails");
    check(!tree.remove(100.0, "AAPL"), "removal on an empty tree fails");

    // Insert deliberately out of order so the tree has to do the sorting.
    tree.insert(150.0, "MSFT");
    tree.insert(120.0, "AAPL");
    tree.insert(300.0, "NVDA");
    tree.insert(120.0, "AMZN"); // same price as AAPL, different ticker
    tree.insert(90.0, "XOM");
    checkEqual(tree.size(), 5, "five entries inserted");

    const std::vector<PriceEntry> ascending = tree.inOrder();
    checkEqual(ascending.size(), 5, "in-order traversal returns every entry");
    check(isAscending(ascending), "in-order traversal is ascending by (price, ticker)");
    check(ascending.front().symbol == "XOM", "the cheapest stock comes first");
    check(ascending.back().symbol == "NVDA", "the most expensive stock comes last");
    check(ascending[1].symbol == "AAPL" && ascending[2].symbol == "AMZN",
          "equal prices are ordered alphabetically by ticker");

    const std::vector<PriceEntry> descending = tree.reverseInOrder();
    checkEqual(descending.size(), 5, "reverse traversal returns every entry");
    check(descending.front().symbol == "NVDA", "reverse traversal starts with the most expensive");
    check(descending.back().symbol == "XOM", "reverse traversal ends with the cheapest");
    bool reverseSorted = true;
    for (std::size_t i = 1; i < descending.size(); ++i)
    {
        if (!sortedBefore(descending[i], descending[i - 1]))
        {
            reverseSorted = false;
        }
    }
    check(reverseSorted, "reverse traversal is strictly descending");

    check(tree.contains(120.0, "AAPL"), "search finds an existing pair");
    check(!tree.contains(120.0, "TSLA"), "search misses a different ticker at the same price");
    check(!tree.contains(999.0, "AAPL"), "search misses an unknown price");
    check(!tree.insert(120.0, "AAPL"), "an exact duplicate pair is rejected");
    checkEqual(tree.size(), 5, "rejected duplicate does not change size");

    const std::vector<PriceEntry> range = tree.rangeQuery(120.0, 150.0);
    checkEqual(range.size(), 3, "range query includes both boundary values");
    check(isAscending(range), "range query results are ascending");
    check(range.front().symbol == "AAPL" && range.back().symbol == "MSFT",
          "range query starts at the lower bound and ends at the upper bound");
    check(!containsSymbol(range, "XOM") && !containsSymbol(range, "NVDA"),
          "range query excludes stocks outside the bounds");
    check(tree.rangeQuery(200.0, 100.0).empty(), "an inverted range returns nothing");
    check(tree.rangeQuery(500.0, 600.0).empty(), "a range with no matches returns nothing");

    // Case 1: remove a leaf (XOM has no children).
    check(tree.remove(90.0, "XOM"), "removing a leaf succeeds");
    check(!tree.contains(90.0, "XOM"), "the removed leaf is gone");
    checkEqual(tree.size(), 4, "size after removing a leaf");

    // Case 2: remove a node with one child (AAPL 120 has only AMZN 120 to its right).
    check(tree.remove(120.0, "AAPL"), "removing a one-child node succeeds");
    check(tree.contains(120.0, "AMZN"), "the child moves into the removed node's place");
    checkEqual(tree.size(), 3, "size after removing a one-child node");

    // Case 3: remove a node with two children (root MSFT 150).
    check(tree.remove(150.0, "MSFT"), "removing a two-child node succeeds");
    checkEqual(tree.size(), 2, "size after removing a two-child node");
    check(tree.contains(120.0, "AMZN") && tree.contains(300.0, "NVDA"),
          "both surviving entries are still found");
    check(tree.inOrder().size() == 2 && isAscending(tree.inOrder()),
          "the tree keeps its order after the two-child removal");
    check(tree.minimum() != nullptr && tree.minimum()->symbol == "AMZN",
          "minimum is updated after removals");
    check(tree.maximum() != nullptr && tree.maximum()->symbol == "NVDA",
          "maximum is updated after removals");

    check(!tree.remove(150.0, "MSFT"), "removing an already-deleted entry fails");
    checkEqual(tree.size(), 2, "a failed removal leaves the size unchanged");

    check(tree.remove(300.0, "NVDA"), "removing the remaining one-child root succeeds");
    check(tree.remove(120.0, "AMZN"), "removing the final leaf succeeds");
    check(tree.empty(), "the tree is empty after removing everything");
    check(tree.inOrder().empty(), "traversal of the emptied tree returns nothing");

    // Rebuild support: clear + insert represents a market snapshot refresh.
    tree.insert(10.0, "AAA");
    tree.insert(20.0, "BBB");
    tree.clear();
    check(tree.empty(), "clear empties a populated tree");

    tree.insert(55.0, "AAA");
    tree.insert(44.0, "BBB");
    const std::vector<PriceEntry> rebuilt = tree.inOrder();
    checkEqual(rebuilt.size(), 2, "the tree can be rebuilt after clear()");
    check(rebuilt.front().symbol == "BBB" && rebuilt.back().symbol == "AAA",
          "the rebuilt tree is ordered by the new prices");
}

} // namespace test
} // namespace marketlab

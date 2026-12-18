#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace marketlab
{

/// One node value of the price tree: a stock's latest close plus its ticker.
struct PriceEntry
{
    double price = 0.0;
    std::string symbol;
};

/// Binary search tree ordered by the composite key (price, ticker).
///
/// Using both fields as the key means two stocks that happen to close at the
/// same price are both stored: AAPL at 120.00 sorts before AMZN at 120.00
/// because the tickers break the tie alphabetically. In-order traversal
/// therefore returns stocks in ascending price order, and reverse in-order
/// returns descending order.
///
/// The tree is rebuilt (clear + insert) whenever the market snapshot is
/// reloaded; prices are static during a session.
///
/// Average complexity is O(log n) for insert/search/remove on a balanced
/// shape; the worst case is O(n) because a naive BST can degenerate into a
/// chain when values arrive in sorted order.
class PriceBST
{
public:
    PriceBST() = default;
    ~PriceBST();

    PriceBST(const PriceBST&) = delete;
    PriceBST& operator=(const PriceBST&) = delete;

    /// Insert a stock. Returns false when the exact (price, ticker) pair is
    /// already present, which keeps duplicates out of the tree.
    bool insert(double price, const std::string& symbol);

    bool contains(double price, const std::string& symbol) const;

    /// Remove one entry (leaf, one child, or two children). Returns false when
    /// the pair is not in the tree.
    bool remove(double price, const std::string& symbol);

    /// Ascending order by (price, ticker).
    std::vector<PriceEntry> inOrder() const;

    /// Descending order by (price, ticker).
    std::vector<PriceEntry> reverseInOrder() const;

    /// All entries with minPrice <= price <= maxPrice, ascending. The
    /// boundaries are inclusive; an inverted range returns an empty result.
    std::vector<PriceEntry> rangeQuery(double minPrice, double maxPrice) const;

    /// Cheapest / most expensive entry, or nullptr for an empty tree.
    const PriceEntry* minimum() const;
    const PriceEntry* maximum() const;

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

    /// Release every node; the tree can then be rebuilt with new prices.
    void clear();

private:
    struct Node
    {
        PriceEntry entry;
        Node* left = nullptr;
        Node* right = nullptr;
    };

    /// Composite comparison: price first, ticker as the tie-breaker.
    static bool comesBefore(const PriceEntry& left, const PriceEntry& right);

    static Node* insertNode(Node* node, const PriceEntry& entry, bool& inserted);
    static Node* removeNode(Node* node, const PriceEntry& entry, bool& removed);
    static void collectInOrder(const Node* node, std::vector<PriceEntry>& out);
    static void collectReverse(const Node* node, std::vector<PriceEntry>& out);
    static void collectRange(const Node* node, double minPrice, double maxPrice,
                             std::vector<PriceEntry>& out);
    static void destroy(Node* node);

    Node* root_ = nullptr;
    std::size_t size_ = 0;
};

} // namespace marketlab

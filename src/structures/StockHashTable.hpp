#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace marketlab
{

/// Ticker-symbol lookup table built with separate chaining.
///
/// Each bucket is the head of a small singly linked list, so two different
/// symbols that hash to the same bucket are still both reachable: the lookup
/// walks the chain comparing keys. The stored value is the instrument's index
/// in MarketService's vector, which keeps the table small and avoids copying
/// price histories.
///
/// Keys are normalised to uppercase, so `find("aapl")` and `find("AAPL")`
/// address the same entry. The hash is a simple polynomial over the
/// characters, reduced modulo the bucket count. Average lookup is O(1) with a
/// sensible load factor; the worst case is O(n) when every key collides.
class StockHashTable
{
public:
    /// `bucketCount` defaults to a small prime; tests pass 1 to force
    /// collisions deliberately.
    explicit StockHashTable(std::size_t bucketCount = 17);
    ~StockHashTable();

    // Bucket nodes are owned by the table; copying would duplicate the raw
    // pointers and double-free them, so copying is disabled.
    StockHashTable(const StockHashTable&) = delete;
    StockHashTable& operator=(const StockHashTable&) = delete;

    /// Insert a key. Returns true when the key was new, false when an
    /// existing key was updated in place (documented last-write-wins policy).
    bool insert(const std::string& symbol, std::size_t value);

    /// Update an existing key. Returns false when the key is not present.
    bool update(const std::string& symbol, std::size_t value);

    /// Pointer to the stored value, or nullptr when the key is unknown.
    /// The pointer stays valid until that entry is removed or `clear()` runs.
    const std::size_t* find(const std::string& symbol) const;

    bool contains(const std::string& symbol) const;

    /// Unlink and delete the entry. Returns false when the key is absent.
    bool remove(const std::string& symbol);

    /// Delete every bucket node and reset the size to zero.
    void clear();

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    std::size_t bucketCount() const { return buckets_.size(); }

    /// entries / buckets. Values above ~0.75 mean longer chains.
    double loadFactor() const;

    /// Length of the longest chain, used by the collision tests to prove that
    /// chained lookup really works.
    std::size_t longestChain() const;

private:
    struct Node
    {
        std::string key;
        std::size_t value = 0;
        Node* next = nullptr;
    };

    /// Polynomial hash reduced to a bucket index: h = h * 31 + character.
    std::size_t bucketIndex(const std::string& symbol) const;

    /// Find a node by key inside its bucket chain, or nullptr.
    Node* findNode(const std::string& symbol) const;

    std::vector<Node*> buckets_;
    std::size_t size_ = 0;
};

} // namespace marketlab

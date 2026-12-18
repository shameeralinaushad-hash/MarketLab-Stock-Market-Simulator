#pragma once

#include <cstddef>
#include <vector>

#include "domain/Trade.hpp"

namespace marketlab
{

/// Transaction history stored in a singly linked list.
///
/// New trades are appended at the tail, so the natural traversal order is
/// oldest-to-newest (chronological). `toDisplayVector()` reverses that to the
/// newest-first convention used by the trade-history screen.
///
/// Append is O(1) because the list keeps a tail pointer. Lookup by id is O(n)
/// because ids are not ordered in the list; ten or a hundred trades do not
/// justify an index. `clear()` and the destructor delete every node.
class TradeLinkedList
{
public:
    TradeLinkedList() = default;
    ~TradeLinkedList();

    // The list owns its nodes; copying would share raw pointers.
    TradeLinkedList(const TradeLinkedList&) = delete;
    TradeLinkedList& operator=(const TradeLinkedList&) = delete;

    /// Append one transaction at the end, preserving insertion order.
    void append(const Trade& trade);

    /// Find a transaction by id, or nullptr when it is not recorded.
    const Trade* findById(long long id) const;

    /// Remove the transaction with this id. Returns false when it is absent.
    bool removeById(long long id);

    /// Delete every node; the list becomes empty.
    void clear();

    /// Chronological copy (oldest first).
    std::vector<Trade> toVector() const;

    /// Display copy (newest first), as required by the trade-history screen.
    std::vector<Trade> toDisplayVector() const;

    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }

private:
    struct Node
    {
        Trade trade;
        Node* next = nullptr;
    };

    Node* head_ = nullptr;
    Node* tail_ = nullptr;
    std::size_t size_ = 0;
};

} // namespace marketlab

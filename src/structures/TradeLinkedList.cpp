#include "structures/TradeLinkedList.hpp"

#include <algorithm>

namespace marketlab
{

TradeLinkedList::~TradeLinkedList()
{
    clear();
}

void TradeLinkedList::append(const Trade& trade)
{
    Node* node = new Node;
    node->trade = trade;
    node->next = nullptr;

    if (tail_ == nullptr)
    {
        head_ = node;
        tail_ = node;
    }
    else
    {
        tail_->next = node;
        tail_ = node;
    }

    ++size_;
}

const Trade* TradeLinkedList::findById(long long id) const
{
    // Linear scan: the list is ordered by time, not by id, so there is no
    // cheaper way to search without an extra index.
    for (const Node* node = head_; node != nullptr; node = node->next)
    {
        if (node->trade.id == id)
        {
            return &node->trade;
        }
    }
    return nullptr;
}

bool TradeLinkedList::removeById(long long id)
{
    Node* previous = nullptr;
    Node* node = head_;

    while (node != nullptr && node->trade.id != id)
    {
        previous = node;
        node = node->next;
    }

    if (node == nullptr)
    {
        return false;
    }

    if (previous == nullptr)
    {
        head_ = node->next;
    }
    else
    {
        previous->next = node->next;
    }

    // Removing the last node must also move the tail back.
    if (tail_ == node)
    {
        tail_ = previous;
    }

    delete node;
    --size_;
    return true;
}

void TradeLinkedList::clear()
{
    Node* node = head_;
    while (node != nullptr)
    {
        Node* next = node->next;
        delete node;
        node = next;
    }

    head_ = nullptr;
    tail_ = nullptr;
    size_ = 0;
}

std::vector<Trade> TradeLinkedList::toVector() const
{
    std::vector<Trade> trades;
    trades.reserve(size_);

    for (const Node* node = head_; node != nullptr; node = node->next)
    {
        trades.push_back(node->trade);
    }
    return trades;
}

std::vector<Trade> TradeLinkedList::toDisplayVector() const
{
    std::vector<Trade> trades = toVector();
    std::reverse(trades.begin(), trades.end());
    return trades;
}

} // namespace marketlab

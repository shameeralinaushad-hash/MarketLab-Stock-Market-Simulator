#include "structures/StockHashTable.hpp"

#include "util/TextUtils.hpp"

namespace marketlab
{

StockHashTable::StockHashTable(std::size_t bucketCount)
    : buckets_(bucketCount == 0 ? 1 : bucketCount, nullptr)
{
}

StockHashTable::~StockHashTable()
{
    clear();
}

std::size_t StockHashTable::bucketIndex(const std::string& symbol) const
{
    // Multiplying by 31 and adding the character is a classic string hash: it
    // is cheap, and small changes in a ticker (MSFT vs MSFTA) produce different
    // values. The modulo maps the hash onto the fixed bucket array.
    std::size_t hash = 0;
    for (const char character : toUpper(symbol))
    {
        hash = hash * 31 + static_cast<unsigned char>(character);
    }
    return hash % buckets_.size();
}

StockHashTable::Node* StockHashTable::findNode(const std::string& symbol) const
{
    const std::string key = toUpper(symbol);
    Node* node = buckets_[bucketIndex(key)];

    // Walk the chain; a null node means the bucket (or the chain) ended.
    while (node != nullptr)
    {
        if (node->key == key)
        {
            return node;
        }
        node = node->next;
    }
    return nullptr;
}

bool StockHashTable::insert(const std::string& symbol, std::size_t value)
{
    const std::string key = toUpper(symbol);

    if (Node* existing = findNode(key); existing != nullptr)
    {
        existing->value = value;
        return false;
    }

    const std::size_t index = bucketIndex(key);

    // Push at the front of the bucket: O(1) insertion, O(chain) lookup.
    Node* node = new Node;
    node->key = key;
    node->value = value;
    node->next = buckets_[index];
    buckets_[index] = node;

    ++size_;
    return true;
}

bool StockHashTable::update(const std::string& symbol, std::size_t value)
{
    Node* existing = findNode(symbol);
    if (existing == nullptr)
    {
        return false;
    }

    existing->value = value;
    return true;
}

const std::size_t* StockHashTable::find(const std::string& symbol) const
{
    const Node* node = findNode(symbol);
    return node != nullptr ? &node->value : nullptr;
}

bool StockHashTable::contains(const std::string& symbol) const
{
    return findNode(symbol) != nullptr;
}

bool StockHashTable::remove(const std::string& symbol)
{
    const std::string key = toUpper(symbol);
    Node* previous = nullptr;
    Node* node = buckets_[bucketIndex(key)];

    // Keep the predecessor so the node can be unlinked from the chain.
    while (node != nullptr && node->key != key)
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
        buckets_[bucketIndex(key)] = node->next;
    }
    else
    {
        previous->next = node->next;
    }

    delete node;
    --size_;
    return true;
}

void StockHashTable::clear()
{
    for (Node*& bucket : buckets_)
    {
        while (bucket != nullptr)
        {
            Node* next = bucket->next;
            delete bucket;
            bucket = next;
        }
    }
    size_ = 0;
}

double StockHashTable::loadFactor() const
{
    return static_cast<double>(size_) / static_cast<double>(buckets_.size());
}

std::size_t StockHashTable::longestChain() const
{
    std::size_t longest = 0;
    for (const Node* bucket : buckets_)
    {
        std::size_t length = 0;
        for (const Node* node = bucket; node != nullptr; node = node->next)
        {
            ++length;
        }
        if (length > longest)
        {
            longest = length;
        }
    }
    return longest;
}

} // namespace marketlab

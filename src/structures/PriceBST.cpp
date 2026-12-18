#include "structures/PriceBST.hpp"

namespace marketlab
{

PriceBST::~PriceBST()
{
    destroy(root_);
}

bool PriceBST::comesBefore(const PriceEntry& left, const PriceEntry& right)
{
    if (left.price != right.price)
    {
        return left.price < right.price;
    }
    return left.symbol < right.symbol;
}

bool PriceBST::insert(double price, const std::string& symbol)
{
    PriceEntry entry{price, symbol};
    bool inserted = false;
    root_ = insertNode(root_, entry, inserted);
    if (inserted)
    {
        ++size_;
    }
    return inserted;
}

PriceBST::Node* PriceBST::insertNode(Node* node, const PriceEntry& entry, bool& inserted)
{
    if (node == nullptr)
    {
        Node* created = new Node;
        created->entry = entry;
        inserted = true;
        return created;
    }

    if (comesBefore(entry, node->entry))
    {
        node->left = insertNode(node->left, entry, inserted);
    }
    else if (comesBefore(node->entry, entry))
    {
        node->right = insertNode(node->right, entry, inserted);
    }
    // Equal composite key: leave the existing node untouched.

    return node;
}

bool PriceBST::contains(double price, const std::string& symbol) const
{
    const PriceEntry wanted{price, symbol};
    const Node* node = root_;

    while (node != nullptr)
    {
        if (comesBefore(wanted, node->entry))
        {
            node = node->left;
        }
        else if (comesBefore(node->entry, wanted))
        {
            node = node->right;
        }
        else
        {
            return true;
        }
    }
    return false;
}

bool PriceBST::remove(double price, const std::string& symbol)
{
    bool removed = false;
    root_ = removeNode(root_, PriceEntry{price, symbol}, removed);
    if (removed)
    {
        --size_;
    }
    return removed;
}

PriceBST::Node* PriceBST::removeNode(Node* node, const PriceEntry& entry, bool& removed)
{
    if (node == nullptr)
    {
        return nullptr;
    }

    if (comesBefore(entry, node->entry))
    {
        node->left = removeNode(node->left, entry, removed);
        return node;
    }
    if (comesBefore(node->entry, entry))
    {
        node->right = removeNode(node->right, entry, removed);
        return node;
    }

    // Found the node to delete.
    removed = true;

    // Case 1: leaf.
    if (node->left == nullptr && node->right == nullptr)
    {
        delete node;
        return nullptr;
    }

    // Case 2: exactly one child - the child takes the node's place.
    if (node->left == nullptr)
    {
        Node* right = node->right;
        delete node;
        return right;
    }
    if (node->right == nullptr)
    {
        Node* left = node->left;
        delete node;
        return left;
    }

    // Case 3: two children - copy the smallest entry of the right subtree
    // (the in-order successor) into this node, then delete that successor.
    Node* successor = node->right;
    while (successor->left != nullptr)
    {
        successor = successor->left;
    }
    node->entry = successor->entry;
    node->right = removeNode(node->right, successor->entry, removed);
    return node;
}

std::vector<PriceEntry> PriceBST::inOrder() const
{
    std::vector<PriceEntry> out;
    out.reserve(size_);
    collectInOrder(root_, out);
    return out;
}

void PriceBST::collectInOrder(const Node* node, std::vector<PriceEntry>& out)
{
    if (node == nullptr)
    {
        return;
    }
    collectInOrder(node->left, out);
    out.push_back(node->entry);
    collectInOrder(node->right, out);
}

std::vector<PriceEntry> PriceBST::reverseInOrder() const
{
    std::vector<PriceEntry> out;
    out.reserve(size_);
    collectReverse(root_, out);
    return out;
}

void PriceBST::collectReverse(const Node* node, std::vector<PriceEntry>& out)
{
    if (node == nullptr)
    {
        return;
    }
    collectReverse(node->right, out);
    out.push_back(node->entry);
    collectReverse(node->left, out);
}

std::vector<PriceEntry> PriceBST::rangeQuery(double minPrice, double maxPrice) const
{
    std::vector<PriceEntry> out;
    if (minPrice > maxPrice)
    {
        return out;
    }
    collectRange(root_, minPrice, maxPrice, out);
    return out;
}

void PriceBST::collectRange(const Node* node, double minPrice, double maxPrice,
                            std::vector<PriceEntry>& out)
{
    if (node == nullptr)
    {
        return;
    }

    // Standard in-order walk with pruning: skip a subtree when its whole
    // key range lies outside the requested interval.
    if (node->entry.price >= minPrice)
    {
        collectRange(node->left, minPrice, maxPrice, out);
    }
    if (node->entry.price >= minPrice && node->entry.price <= maxPrice)
    {
        out.push_back(node->entry);
    }
    if (node->entry.price <= maxPrice)
    {
        collectRange(node->right, minPrice, maxPrice, out);
    }
}

const PriceEntry* PriceBST::minimum() const
{
    if (root_ == nullptr)
    {
        return nullptr;
    }
    const Node* node = root_;
    while (node->left != nullptr)
    {
        node = node->left;
    }
    return &node->entry;
}

const PriceEntry* PriceBST::maximum() const
{
    if (root_ == nullptr)
    {
        return nullptr;
    }
    const Node* node = root_;
    while (node->right != nullptr)
    {
        node = node->right;
    }
    return &node->entry;
}

void PriceBST::clear()
{
    destroy(root_);
    root_ = nullptr;
    size_ = 0;
}

void PriceBST::destroy(Node* node)
{
    if (node == nullptr)
    {
        return;
    }
    destroy(node->left);
    destroy(node->right);
    delete node;
}

} // namespace marketlab

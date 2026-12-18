#include "structures/SectorGraph.hpp"

#include <queue>

#include "util/TextUtils.hpp"

namespace marketlab
{

std::size_t SectorGraph::addVertex(const std::string& symbol)
{
    const std::string key = toUpper(trim(symbol));

    const int existing = indexOf(key);
    if (existing >= 0)
    {
        return static_cast<std::size_t>(existing);
    }

    Vertex vertex;
    vertex.symbol = key;
    vertices_.push_back(vertex);
    return vertices_.size() - 1;
}

bool SectorGraph::hasVertex(const std::string& symbol) const
{
    return indexOf(symbol) >= 0;
}

int SectorGraph::indexOf(const std::string& symbol) const
{
    const std::string key = toUpper(trim(symbol));
    for (std::size_t i = 0; i < vertices_.size(); ++i)
    {
        if (vertices_[i].symbol == key)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool SectorGraph::addEdge(const std::string& first, const std::string& second)
{
    const int firstIndex = indexOf(first);
    const int secondIndex = indexOf(second);

    if (firstIndex < 0 || secondIndex < 0 || firstIndex == secondIndex)
    {
        return false;
    }

    if (hasEdge(first, second))
    {
        return false;
    }

    vertices_[static_cast<std::size_t>(firstIndex)].neighbors.push_back(
        static_cast<std::size_t>(secondIndex));
    vertices_[static_cast<std::size_t>(secondIndex)].neighbors.push_back(
        static_cast<std::size_t>(firstIndex));
    ++edgeCount_;
    return true;
}

bool SectorGraph::hasEdge(const std::string& first, const std::string& second) const
{
    const int firstIndex = indexOf(first);
    const int secondIndex = indexOf(second);
    if (firstIndex < 0 || secondIndex < 0)
    {
        return false;
    }

    const std::vector<std::size_t>& neighbors =
        vertices_[static_cast<std::size_t>(firstIndex)].neighbors;
    for (const std::size_t neighbor : neighbors)
    {
        if (neighbor == static_cast<std::size_t>(secondIndex))
        {
            return true;
        }
    }
    return false;
}

std::vector<std::string> SectorGraph::neighbors(const std::string& symbol) const
{
    std::vector<std::string> result;

    const int index = indexOf(symbol);
    if (index < 0)
    {
        return result;
    }

    for (const std::size_t neighbor : vertices_[static_cast<std::size_t>(index)].neighbors)
    {
        result.push_back(vertices_[neighbor].symbol);
    }
    return result;
}

std::vector<std::string> SectorGraph::breadthFirst(const std::string& start) const
{
    std::vector<std::string> order;

    const int startIndex = indexOf(start);
    if (startIndex < 0)
    {
        return order;
    }

    std::vector<bool> visited(vertices_.size(), false);
    std::queue<std::size_t> frontier;

    visited[static_cast<std::size_t>(startIndex)] = true;
    frontier.push(static_cast<std::size_t>(startIndex));

    while (!frontier.empty())
    {
        const std::size_t current = frontier.front();
        frontier.pop();
        order.push_back(vertices_[current].symbol);

        // Neighbours are visited in the order the edges were added.
        for (const std::size_t neighbor : vertices_[current].neighbors)
        {
            if (!visited[neighbor])
            {
                visited[neighbor] = true;
                frontier.push(neighbor);
            }
        }
    }

    return order;
}

std::vector<std::string> SectorGraph::depthFirst(const std::string& start) const
{
    std::vector<std::string> order;

    const int startIndex = indexOf(start);
    if (startIndex < 0)
    {
        return order;
    }

    std::vector<bool> visited(vertices_.size(), false);
    depthFirstVisit(static_cast<std::size_t>(startIndex), visited, order);
    return order;
}

void SectorGraph::depthFirstVisit(std::size_t index, std::vector<bool>& visited,
                                  std::vector<std::string>& order) const
{
    visited[index] = true;
    order.push_back(vertices_[index].symbol);

    for (const std::size_t neighbor : vertices_[index].neighbors)
    {
        if (!visited[neighbor])
        {
            depthFirstVisit(neighbor, visited, order);
        }
    }
}

void SectorGraph::clear()
{
    vertices_.clear();
    edgeCount_ = 0;
}

} // namespace marketlab

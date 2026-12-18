#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace marketlab
{

/// Undirected sector graph using adjacency lists.
///
/// Each tradable stock is a vertex. Two vertices get an edge when their
/// sector field matches, so selecting AAPL reveals MSFT (both Technology) and
/// selecting AMZN reveals TSLA (both Consumer Discretionary). Stocks in a
/// singleton sector (JPM, XOM, JNJ, WMT, NVDA) stay isolated; indices are not
/// added at all because they are not tradable.
///
/// Neighbours are stored as indices into a vector of vertices, which keeps
/// adjacency compact and lets BFS/DFS mark visited vertices with a parallel
/// vector<bool>. Edges are undirected: addEdge(a, b) records b in a's list and
/// a in b's list, but the pair is counted once and duplicates are rejected.
class SectorGraph
{
public:
    /// Add a vertex. Returns its index; adding an existing symbol returns the
    /// index it already has instead of creating a duplicate vertex.
    std::size_t addVertex(const std::string& symbol);

    bool hasVertex(const std::string& symbol) const;

    /// Connect two existing, distinct vertices. Returns false when a symbol is
    /// unknown, both symbols are the same, or the edge already exists.
    bool addEdge(const std::string& first, const std::string& second);

    bool hasEdge(const std::string& first, const std::string& second) const;

    /// Adjacent symbols of a vertex, or an empty vector for an unknown symbol.
    std::vector<std::string> neighbors(const std::string& symbol) const;

    /// Breadth-first traversal from `start`, including the start symbol.
    /// Returns an empty vector when the start symbol is not in the graph.
    std::vector<std::string> breadthFirst(const std::string& start) const;

    /// Depth-first traversal (recursive, adjacency order), including `start`.
    std::vector<std::string> depthFirst(const std::string& start) const;

    std::size_t vertexCount() const { return vertices_.size(); }
    std::size_t edgeCount() const { return edgeCount_; }
    bool empty() const { return vertices_.empty(); }

    void clear();

private:
    struct Vertex
    {
        std::string symbol;
        std::vector<std::size_t> neighbors;
    };

    /// Index of a symbol, or -1 when it is not a vertex.
    int indexOf(const std::string& symbol) const;

    void depthFirstVisit(std::size_t index, std::vector<bool>& visited,
                         std::vector<std::string>& order) const;

    std::vector<Vertex> vertices_;
    std::size_t edgeCount_ = 0;
};

} // namespace marketlab

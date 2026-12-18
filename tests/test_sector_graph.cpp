// Unit tests for SectorGraph: vertices, undirected edges, duplicate rejection,
// adjacency and BFS/DFS traversal.

#include <algorithm>
#include <string>
#include <vector>

#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "structures/SectorGraph.hpp"

namespace marketlab
{
namespace test
{
namespace
{

bool contains(const std::vector<std::string>& values, const std::string& wanted)
{
    return std::find(values.begin(), values.end(), wanted) != values.end();
}

} // namespace

void runSectorGraphTests()
{
    std::cout << "\n[Suite] SectorGraph\n";

    SectorGraph graph;
    check(graph.empty(), "a new graph is empty");
    checkEqual(graph.vertexCount(), 0, "a new graph has no vertices");
    checkEqual(graph.edgeCount(), 0, "a new graph has no edges");
    check(!graph.hasVertex("AAPL"), "unknown vertex is not present");
    check(graph.neighbors("AAPL").empty(), "neighbors of an unknown vertex are empty");
    check(graph.breadthFirst("AAPL").empty(), "BFS from an unknown vertex is empty");
    check(graph.depthFirst("AAPL").empty(), "DFS from an unknown vertex is empty");
    check(!graph.addEdge("AAPL", "MSFT"), "adding an edge between unknown vertices fails");

    const std::size_t appleIndex = graph.addVertex("AAPL");
    const std::size_t microsoftIndex = graph.addVertex("msft"); // case-normalised
    const std::size_t nvidiaIndex = graph.addVertex("NVDA");
    const std::size_t amazonIndex = graph.addVertex("AMZN");
    const std::size_t teslaIndex = graph.addVertex("TSLA");
    graph.addVertex("JPM");

    checkEqual(appleIndex, 0, "the first vertex gets index 0");
    checkEqual(microsoftIndex, 1, "the second vertex gets index 1");
    checkEqual(nvidiaIndex, 2, "the third vertex gets index 2");
    checkEqual(amazonIndex, 3, "the fourth vertex gets index 3");
    checkEqual(teslaIndex, 4, "the fifth vertex gets index 4");
    checkEqual(graph.vertexCount(), 6, "six vertices were added");
    check(graph.hasVertex("MSFT"), "vertices are stored in uppercase");

    const std::size_t duplicate = graph.addVertex("aapl");
    checkEqual(duplicate, 0, "adding an existing symbol returns its index");
    checkEqual(graph.vertexCount(), 6, "adding an existing symbol does not create a duplicate");

    // Technology peers and Consumer Discretionary peers.
    check(graph.addEdge("AAPL", "MSFT"), "adding a same-sector edge succeeds");
    check(graph.addEdge("MSFT", "NVDA"), "adding a second edge succeeds");
    check(graph.addEdge("AMZN", "TSLA"), "adding an edge in another sector succeeds");
    checkEqual(graph.edgeCount(), 3, "three undirected edges are counted once each");

    check(graph.hasEdge("AAPL", "MSFT"), "edge is visible from the first endpoint");
    check(graph.hasEdge("MSFT", "AAPL"), "edges are undirected");
    check(graph.hasEdge("msft", "nvda"), "edge lookup normalises case");
    check(!graph.hasEdge("AAPL", "NVDA"), "there is no direct AAPL-NVDA edge");

    check(!graph.addEdge("AAPL", "MSFT"), "duplicate edge is rejected");
    check(!graph.addEdge("AAPL", "AAPL"), "self edge is rejected");
    check(!graph.addEdge("AAPL", "ZZZZ"), "edge to an unknown vertex is rejected");
    checkEqual(graph.edgeCount(), 3, "rejected edges do not change the edge count");

    const std::vector<std::string> microsoftPeers = graph.neighbors("MSFT");
    checkEqual(microsoftPeers.size(), 2, "MSFT has two neighbours");
    check(contains(microsoftPeers, "AAPL") && contains(microsoftPeers, "NVDA"),
          "MSFT neighbours are AAPL and NVDA");
    check(graph.neighbors("JPM").empty(), "an isolated vertex has no neighbours");
    check(graph.neighbors("ZZZZ").empty(), "unknown vertex has no neighbours");

    const std::vector<std::string> breadthFirst = graph.breadthFirst("AAPL");
    checkEqual(breadthFirst.size(), 3, "BFS reaches the whole Technology component");
    check(breadthFirst.front() == "AAPL", "BFS starts at the requested vertex");
    check(contains(breadthFirst, "MSFT") && contains(breadthFirst, "NVDA"),
          "BFS reaches MSFT and NVDA");
    check(!contains(breadthFirst, "AMZN"), "BFS does not cross into another sector");

    const std::vector<std::string> depthFirst = graph.depthFirst("AAPL");
    checkEqual(depthFirst.size(), 3, "DFS reaches the whole Technology component");
    check(depthFirst.front() == "AAPL", "DFS starts at the requested vertex");
    check(contains(depthFirst, "MSFT") && contains(depthFirst, "NVDA"), "DFS reaches MSFT and NVDA");

    const std::vector<std::string> isolatedBfs = graph.breadthFirst("JPM");
    checkEqual(isolatedBfs.size(), 1, "BFS from an isolated vertex returns only itself");
    check(isolatedBfs.front() == "JPM", "the isolated vertex is the start symbol");

    check(graph.breadthFirst("ZZZZ").empty(), "BFS from an unknown vertex is empty after building");
    check(graph.depthFirst("ZZZZ").empty(), "DFS from an unknown vertex is empty after building");

    graph.clear();
    check(graph.empty(), "clear empties the graph");
    checkEqual(graph.edgeCount(), 0, "clear resets the edge count");
    check(graph.breadthFirst("AAPL").empty(), "clear removes the vertices too");

    // Build a second graph to prove vertex order can differ.
    SectorGraph second;
    second.addVertex("WMT");
    second.addVertex("JNJ");
    second.addVertex("XOM");
    checkEqual(second.vertexCount(), 3, "a fresh graph can be built independently");
    check(second.neighbors("WMT").empty(), "singleton sector vertices stay isolated");
}

} // namespace test
} // namespace marketlab

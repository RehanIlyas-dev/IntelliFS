#include <cassert>
#include <iostream>

#include "../src/core/graph.h"

int main()
{
    // Test basic directed graph functionality.
    Graph directed(true);

    assert(directed.getVertexCount() == 0);

    for (int i = 0; i < 5; i++)
    {
        assert(directed.addVertex() == i);
    }

    assert(directed.getVertexCount() == 5);

    assert(directed.addEdge(0, 1));
    assert(directed.addEdge(1, 2));
    assert(directed.addEdge(2, 3));
    assert(directed.addEdge(3, 4));

    assert(directed.hasEdge(0, 1));
    assert(!directed.hasEdge(1, 0));

    assert(directed.hasPathDFS(0, 4));
    assert(directed.hasPathDFS(1, 3));
    assert(!directed.hasPathDFS(4, 0));

    // A directed acyclic graph must have no cycle.
    assert(!directed.hasCycleDFS());

    // Adding 4 -> 1 would create a cycle.
    assert(directed.wouldCreateCycle(4, 1));
    assert(!directed.addEdgeIfAcyclic(4, 1));

    assert(!directed.hasEdge(4, 1));
    assert(!directed.hasCycleDFS());

    // Adding a non-cyclic edge must work.
    assert(directed.addEdgeIfAcyclic(0, 4));
    assert(directed.hasEdge(0, 4));

    assert(!directed.wouldCreateCycle(0, 4));
    assert(!directed.addEdgeIfAcyclic(0, 4));

    // Add an actual cycle.
    assert(directed.addEdge(4, 1));
    assert(directed.hasCycleDFS());

    // Remove the edge that closes the cycle.
    assert(directed.removeEdge(4, 1));
    assert(!directed.hasCycleDFS());

    // Test a self-loop.
    Graph selfLoopGraph(true);

    int selfVertex = selfLoopGraph.addVertex();

    assert(selfLoopGraph.wouldCreateCycle(
        selfVertex,
        selfVertex));

    assert(!selfLoopGraph.addEdgeIfAcyclic(
        selfVertex,
        selfVertex));

    assert(!selfLoopGraph.hasCycleDFS());

    assert(selfLoopGraph.addEdge(
        selfVertex,
        selfVertex));

    assert(selfLoopGraph.hasCycleDFS());

    // Test disconnected directed components.
    Graph disconnected(true);

    for (int i = 0; i < 6; i++)
    {
        disconnected.addVertex();
    }

    assert(disconnected.addEdge(0, 1));
    assert(disconnected.addEdge(1, 2));

    assert(disconnected.addEdge(3, 4));
    assert(disconnected.addEdge(4, 5));

    assert(!disconnected.hasCycleDFS());

    // Cycle in the second component.
    assert(disconnected.addEdge(5, 3));

    assert(disconnected.hasCycleDFS());

    // Test undirected graph.
    Graph undirected(false);

    for (int i = 0; i < 4; i++)
    {
        undirected.addVertex();
    }

    assert(undirected.addEdge(0, 1));
    assert(undirected.addEdge(1, 2));

    assert(undirected.hasEdge(0, 1));
    assert(undirected.hasEdge(1, 0));

    // A chain is not a cycle.
    assert(!undirected.hasCycleDFS());

    // Closing the triangle would create a cycle.
    assert(undirected.wouldCreateCycle(2, 0));

    assert(!undirected.addEdgeIfAcyclic(2, 0));

    assert(!undirected.hasCycleDFS());

    // Add the edge directly and verify detection.
    assert(undirected.addEdge(2, 0));

    assert(undirected.hasCycleDFS());

    // Remove the cycle edge.
    assert(undirected.removeEdge(2, 0));

    assert(!undirected.hasCycleDFS());

    // Test undirected self-loop.
    assert(undirected.addEdge(3, 3));

    assert(undirected.hasCycleDFS());

    assert(undirected.removeEdge(3, 3));

    assert(!undirected.hasCycleDFS());

    // Test invalid vertices.
    assert(!directed.hasPathDFS(10, 0));
    assert(!directed.hasPathDFS(0, 10));

    assert(!directed.addEdgeIfAcyclic(10, 0));
    assert(!directed.addEdgeIfAcyclic(0, 10));

    assert(!directed.wouldCreateCycle(10, 0));

    assert(directed.getDegree(10) == -1);

    assert(!directed.removeEdge(10, 0));

    std::cout << "All Graph tests passed successfully.\n";

    return 0;
}
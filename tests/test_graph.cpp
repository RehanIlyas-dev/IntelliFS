#include <cassert>
#include <iostream>

#include "../src/core/graph.h"

int main()
{
    Graph directed(true);

    assert(directed.getVertexCount() == 0);

    for (int i = 0; i < 4; i++)
    {
        assert(directed.addVertex() == i);
    }

    assert(directed.getVertexCount() == 4);

    assert(directed.addEdge(0, 1));
    assert(directed.addEdge(0, 2));
    assert(directed.addEdge(1, 3));
    assert(directed.addEdge(2, 3));

    assert(directed.hasEdge(0, 1));
    assert(!directed.hasEdge(1, 0));

    assert(!directed.addEdge(0, 1));
    assert(!directed.addEdge(0, 10));
    assert(!directed.addEdge(10, 0));

    assert(directed.getDegree(0) == 2);
    assert(directed.getDegree(10) == -1);

    assert(directed.removeEdge(0, 1));
    assert(!directed.hasEdge(0, 1));
    assert(!directed.removeEdge(0, 1));

    Graph undirected(false);
    undirected.addVertex();
    undirected.addVertex();

    assert(undirected.addEdge(0, 1));
    assert(undirected.hasEdge(0, 1));
    assert(undirected.hasEdge(1, 0));

    assert(undirected.removeEdge(0, 1));
    assert(!undirected.hasEdge(0, 1));
    assert(!undirected.hasEdge(1, 0));

    std::cout << "All Graph tests passed successfully.\n";

    return 0;
}

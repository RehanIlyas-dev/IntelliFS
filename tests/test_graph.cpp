#include <iostream>
#include "../src/core/graph.h"

int main()
{
    Graph graph(true); // Directed graph

    std::cout << "Testing Graph..." << std::endl;

    // Add vertices
    for (int i = 0; i < 4; i++)
    {
        graph.addVertex();
    }

    if (graph.getVertexCount() != 4)
    {
        std::cout << "Vertex test failed!" << std::endl;
        return 1;
    }

    // Add edges
    graph.addEdge(0, 1);
    graph.addEdge(0, 2);
    graph.addEdge(1, 3);
    graph.addEdge(2, 3);

    // Test edge searching
    if (!graph.hasEdge(0, 1))
    {
        std::cout << "Edge search test failed!" << std::endl;
        return 1;
    }

    // Test duplicate edge prevention
    if (graph.addEdge(0, 1))
    {
        std::cout << "Duplicate edge test failed!" << std::endl;
        return 1;
    }

    // Test invalid vertices
    if (graph.addEdge(0, 10))
    {
        std::cout << "Invalid vertex test failed!" << std::endl;
        return 1;
    }

    // Test degree
    if (graph.getDegree(0) != 2)
    {
        std::cout << "Degree test failed!" << std::endl;
        return 1;
    }

    // Display graph
    graph.display();

    // Test BFS
    graph.BFS(0);

    // Test edge removal
    if (!graph.removeEdge(0, 1))
    {
        std::cout << "Edge removal test failed!" << std::endl;
        return 1;
    }

    if (graph.hasEdge(0, 1))
    {
        std::cout << "Edge removal verification failed!" << std::endl;
        return 1;
    }

    // Test invalid starting vertex
    graph.BFS(10);

    std::cout << "All Graph tests passed!" << std::endl;

    return 0;
}

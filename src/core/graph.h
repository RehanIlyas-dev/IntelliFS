#pragma once

#include <iostream>
#include <stdexcept>

#include "array.h"
#include "linked_list.h"
#include "queue.h"

class Graph
{
private:
    // Each vertex has a list of connected vertices.
    Array<LinkedList<int>> adjacencyList;

    int vertexCount;
    bool directed;

    // Check whether a vertex ID is valid.
    bool isValidVertex(int vertex) const
    {
        return vertex >= 0 && vertex < vertexCount;
    }

    // Recursive DFS to check whether a path exists.
    bool hasPathDFSRecursive(int current, int destination, Array<bool> &visited) const
    {
        if (current == destination)
        {
            return true;
        }

        visited.get(current) = true;

        const LinkedList<int> &neighbours = adjacencyList.get(current);

        bool found = false;

        neighbours.forEach(
            [&](int next)
            {
                if (!found && !visited.get(next))
                {
                    if (hasPathDFSRecursive(next, destination, visited))
                    {
                        found = true;
                    }
                }
            });

        return found;
    }

    // DFS cycle detection for directed graphs.
    bool hasDirectedCycleDFS(int current, Array<int> &state) const
    {
        state.get(current) = 1;

        const LinkedList<int> &neighbours = adjacencyList.get(current);

        bool foundCycle = false;

        neighbours.forEach(
            [&](int next)
            {
                if (foundCycle)
                {
                    return;
                }

                if (state.get(next) == 1)
                {
                    foundCycle = true;
                    return;
                }

                // Explore vertices that have not been visited.
                if (state.get(next) == 0)
                {
                    if (hasDirectedCycleDFS(next, state))
                    {
                        foundCycle = true;
                    }
                }
            });

        if (foundCycle)
        {
            return true;
        }

        state.get(current) = 2;

        return false;
    }

    // DFS cycle detection for undirected graphs.
    bool hasUndirectedCycleDFS(int current, int parent, Array<bool> &visited) const
    {
        visited.get(current) = true;

        const LinkedList<int> &neighbours = adjacencyList.get(current);

        bool foundCycle = false;

        neighbours.forEach(
            [&](int next)
            {
                if (foundCycle)
                {
                    return;
                }

                if (!visited.get(next))
                {
                    if (hasUndirectedCycleDFS(next, current, visited))
                    {
                        foundCycle = true;
                    }
                }
                else if (next != parent)
                {
                    foundCycle = true;
                }
            });

        return foundCycle;
    }

public:
    // Constructor.
    Graph(bool isDirected = true)
    {
        vertexCount = 0;
        directed = isDirected;
    }

    // Prevent shallow copying.
    Graph(const Graph &) = delete;

    Graph &operator=(const Graph &) = delete;

    // Add a new vertex.
    int addVertex()
    {
        adjacencyList.insert(LinkedList<int>());

        vertexCount++;

        return vertexCount - 1;
    }

    // Add an edge between two vertices.
    bool addEdge(int source, int destination)
    {
        if (!isValidVertex(source) || !isValidVertex(destination))
        {
            return false;
        }

        // Prevent duplicate edges.
        if (hasEdge(source, destination))
        {
            return false;
        }

        adjacencyList.get(source).append(destination);

        // Add reverse connection for undirected graphs.
        if (!directed && source != destination)
        {
            adjacencyList.get(destination).append(source);
        }

        return true;
    }

    // Add an edge only if it does not create a cycle.
    bool addEdgeIfAcyclic(int source, int destination)
    {
        if (wouldCreateCycle(source, destination))
        {
            return false;
        }

        return addEdge(source, destination);
    }

    // Check whether an edge exists.
    bool hasEdge(int source, int destination) const
    {
        if (!isValidVertex(source) || !isValidVertex(destination))
        {
            return false;
        }

        const LinkedList<int> &neighbours = adjacencyList.get(source);

        return neighbours.findIf(
                   [destination](int value)
                   {
                       return value == destination;
                   }) != nullptr;
    }

    // Remove an edge.
    bool removeEdge(int source, int destination)
    {
        if (!isValidVertex(source) || !isValidVertex(destination))
        {
            return false;
        }

        LinkedList<int> &neighbours = adjacencyList.get(source);

        bool removed = neighbours.removeIf(
            [destination](int value)
            {
                return value == destination;
            });

        if (!removed)
        {
            return false;
        }

        // Remove reverse connection in undirected graphs.
        if (!directed && source != destination)
        {
            LinkedList<int> &reverse = adjacencyList.get(destination);

            reverse.removeIf(
                [source](int value)
                {
                    return value == source;
                });
        }

        return true;
    }

    // Return number of vertices.
    int getVertexCount() const
    {
        return vertexCount;
    }

    // Return number of outgoing edges.
    int getDegree(int vertex) const
    {
        if (!isValidVertex(vertex))
        {
            return -1;
        }

        return adjacencyList.get(vertex).size();
    }

    // Check reachability using DFS.
    bool hasPathDFS(int source, int destination) const
    {
        if (!isValidVertex(source) || !isValidVertex(destination))
        {
            return false;
        }

        Array<bool> visited(vertexCount);

        for (int i = 0; i < vertexCount; i++)
        {
            visited.insert(false);
        }

        return hasPathDFSRecursive(source, destination, visited);
    }

    // Check whether adding an edge would create a cycle.
    bool wouldCreateCycle(int source, int destination) const
    {
        if (!isValidVertex(source) || !isValidVertex(destination))
        {
            return false;
        }

        if (source == destination)
        {
            return true;
        }

        // An existing edge cannot be added again.
        if (hasEdge(source, destination))
        {
            return false;
        }

        // Adding source -> destination creates a cycle
        // if destination can already reach source.
        return hasPathDFS(destination, source);
    }

    // Detect whether the graph contains any cycle.
    bool hasCycleDFS() const
    {
        if (directed)
        {
            // 0 = unvisited, 1 = active, 2 = completed.
            Array<int> state(vertexCount);

            for (int i = 0; i < vertexCount; i++)
            {
                state.insert(0);
            }

            // Check every disconnected component.
            for (int i = 0; i < vertexCount; i++)
            {
                if (state.get(i) == 0)
                {
                    if (hasDirectedCycleDFS(i, state))
                    {
                        return true;
                    }
                }
            }

            return false;
        }

        // Undirected graph cycle detection.
        Array<bool> visited(vertexCount);

        for (int i = 0; i < vertexCount; i++)
        {
            visited.insert(false);
        }

        // Check every disconnected component.
        for (int i = 0; i < vertexCount; i++)
        {
            if (!visited.get(i))
            {
                if (hasUndirectedCycleDFS(i, -1, visited))
                {
                    return true;
                }
            }
        }

        return false;
    }

    // Display adjacency list.
    void display() const
    {
        for (int i = 0; i < vertexCount; i++)
        {
            std::cout << i << " -> ";

            const LinkedList<int> &neighbours = adjacencyList.get(i);

            neighbours.forEach(
                [](int neighbour)
                {
                    std::cout << neighbour << " ";
                });

            std::cout << std::endl;
        }
    }

    // Breadth First Search.
    void BFS(int startVertex) const
    {
        if (!isValidVertex(startVertex))
        {
            std::cout << "Invalid starting vertex" << std::endl;
            return;
        }

        Array<bool> visited(vertexCount);

        for (int i = 0; i < vertexCount; i++)
        {
            visited.insert(false);
        }

        Queue<int> q;

        visited.get(startVertex) = true;
        q.enqueue(startVertex);

        std::cout << "BFS: ";

        while (!q.isEmpty())
        {
            int current = q.front();

            q.dequeue();

            std::cout << current << " ";

            const LinkedList<int> &neighbours = adjacencyList.get(current);

            neighbours.forEach(
                [&](int next)
                {
                    if (!visited.get(next))
                    {
                        visited.get(next) = true;
                        q.enqueue(next);
                    }
                });
        }

        std::cout << std::endl;
    }
};
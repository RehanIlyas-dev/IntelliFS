
#pragma once

#include <iostream>
#include <stdexcept>

#include "array.h"
#include "linked_list.h"
#include "queue.h"

class Graph
{
private:

    // Each vertex has a list of connected vertices
    Array<LinkedList<int>> adjacencyList;

    int vertexCount;
    bool directed;

    // Check whether a vertex ID is valid
    bool isValidVertex(int vertex) const
    {
        return vertex >= 0 && vertex < vertexCount;
    }

public:

    // Constructor
    Graph(bool isDirected = true)
    {
        vertexCount = 0;
        directed = isDirected;
    }

    // Prevent shallow copying
    Graph(const Graph&) = delete;

    Graph& operator=(const Graph&) = delete;

    // Add a new vertex
    int addVertex()
    {
        adjacencyList.insert(LinkedList<int>());

        vertexCount++;

        return vertexCount - 1;
    }

    // Add an edge between two vertices
    bool addEdge(int source, int destination)
    {
        if (!isValidVertex(source) ||
            !isValidVertex(destination))
        {
            return false;
        }

        // Prevent duplicate edges
        if (hasEdge(source, destination))
        {
            return false;
        }

        adjacencyList.get(source).append(destination);

        // Add reverse connection for undirected graph
        if (!directed && source != destination)
        {
            adjacencyList.get(destination).append(source);
        }

        return true;
    }

    // Check whether an edge exists
    bool hasEdge(int source, int destination) const
    {
        if (!isValidVertex(source) ||
            !isValidVertex(destination))
        {
            return false;
        }

        const LinkedList<int>& neighbours =
            adjacencyList.get(source);

        for (int i = 0; i < neighbours.size(); i++)
        {
            if (neighbours.get(i) == destination)
            {
                return true;
            }
        }

        return false;
    }

    // Remove an edge
    bool removeEdge(int source, int destination)
    {
        if (!isValidVertex(source) ||
            !isValidVertex(destination))
        {
            return false;
        }

        bool removed = false;

        LinkedList<int>& neighbours =
            adjacencyList.get(source);

        for (int i = 0; i < neighbours.size(); i++)
        {
            if (neighbours.get(i) == destination)
            {
                neighbours.remove(i);
                removed = true;
                break;
            }
        }

        if (!removed)
        {
            return false;
        }

        // Remove reverse connection in undirected graph
        if (!directed && source != destination)
        {
            LinkedList<int>& reverse =
                adjacencyList.get(destination);

            for (int i = 0; i < reverse.size(); i++)
            {
                if (reverse.get(i) == source)
                {
                    reverse.remove(i);
                    break;
                }
            }
        }

        return true;
    }

    // Return number of vertices
    int getVertexCount() const
    {
        return vertexCount;
    }

    // Return number of outgoing edges
    int getDegree(int vertex) const
    {
        if (!isValidVertex(vertex))
        {
            return -1;
        }

        return adjacencyList.get(vertex).size();
    }

    // Display adjacency list
    void display() const
    {
        for (int i = 0; i < vertexCount; i++)
        {
            std::cout << i << " -> ";

            const LinkedList<int>& neighbours =
                adjacencyList.get(i);

            for (int j = 0; j < neighbours.size(); j++)
            {
                std::cout << neighbours.get(j) << " ";
            }

            std::cout << std::endl;
        }
    }

    // Breadth First Search
    void BFS(int startVertex) const
    {
        if (!isValidVertex(startVertex))
        {
            std::cout << "Invalid starting vertex"
                      << std::endl;
            return;
        }

        Array<bool> visited;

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

            const LinkedList<int>& neighbours =
                adjacencyList.get(current);

            for (int i = 0; i < neighbours.size(); i++)
            {
                int next = neighbours.get(i);

                if (!visited.get(next))
                {
                    visited.get(next) = true;
                    q.enqueue(next);
                }
            }
        }

        std::cout << std::endl;
    }
};

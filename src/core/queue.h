#pragma once

#include <iostream>
#include <stdexcept>

template <typename T>
class Queue
{
private:
    struct Node
    {
        T data;
        Node *next;

        Node(const T &value)
        {
            data = value;
            next = nullptr;
        }
    };

    Node *frontNode;
    Node *rearNode;
    int count;

public:
    // Constructor
    Queue()
    {
        frontNode = nullptr;
        rearNode = nullptr;
        count = 0;
    }

    // Destructor
    ~Queue()
    {
        clear();
    }

    // Prevent shallow copying
    Queue(const Queue &) = delete;

    Queue &operator=(const Queue &) = delete;

    // Insert an element at the rear
    void enqueue(const T &value)
    {
        Node *newNode = new Node(value);

        if (frontNode == nullptr)
        {
            frontNode = newNode;
            rearNode = newNode;
        }
        else
        {
            rearNode->next = newNode;
            rearNode = newNode;
        }

        count++;
    }

    // Remove the front element
    bool dequeue()
    {
        if (frontNode == nullptr)
        {
            return false;
        }

        Node *temp = frontNode;

        frontNode = frontNode->next;

        if (frontNode == nullptr)
        {
            rearNode = nullptr;
        }

        delete temp;
        count--;

        return true;
    }

    // Return the front element
    T &front()
    {
        if (frontNode == nullptr)
        {
            throw std::out_of_range("Queue is empty");
        }

        return frontNode->data;
    }

    const T &front() const
    {
        if (frontNode == nullptr)
        {
            throw std::out_of_range("Queue is empty");
        }

        return frontNode->data;
    }

    // Return the rear element
    T &rear()
    {
        if (rearNode == nullptr)
        {
            throw std::out_of_range("Queue is empty");
        }

        return rearNode->data;
    }

    const T &rear() const
    {
        if (rearNode == nullptr)
        {
            throw std::out_of_range("Queue is empty");
        }

        return rearNode->data;
    }

    // Return number of elements
    int size() const
    {
        return count;
    }

    // Check whether Queue is empty
    bool isEmpty() const
    {
        return frontNode == nullptr;
    }

    // Remove all elements
    void clear()
    {
        while (frontNode != nullptr)
        {
            Node *temp = frontNode;
            frontNode = frontNode->next;
            delete temp;
        }

        rearNode = nullptr;
        count = 0;
    }

    // Display Queue
    void display() const
    {
        Node *current = frontNode;

        while (current != nullptr)
        {
            std::cout << current->data << " <- ";
            current = current->next;
        }

        std::cout << "NULL" << std::endl;
    }
};

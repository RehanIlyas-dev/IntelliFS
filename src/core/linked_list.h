#pragma once
#include <iostream>
#include <stdexcept>

template <typename T>
class LinkedList
{
private:
    struct Node
    {
        T data;
        Node *next;

        Node(const T &value) : data(value), next(nullptr)
        {
        }
    };

    Node *head;
    Node *tail;
    int count;

public:
    // Constructor
    LinkedList()
    {
        head = nullptr;
        tail = nullptr;
        count = 0;
    }

    // Destructor
    ~LinkedList()
    {
        clear();
    }

    // Copy constructor
    LinkedList(const LinkedList &other)
    {
        head = nullptr;
        tail = nullptr;
        count = 0;

        Node *current = other.head;

        while (current != nullptr)
        {
            append(current->data);
            current = current->next;
        }
    }

    // Assignment operator
    LinkedList &operator=(const LinkedList &other)
    {
        if (this != &other)
        {
            clear();

            Node *current = other.head;

            while (current != nullptr)
            {
                append(current->data);
                current = current->next;
            }
        }

        return *this;
    }

    // Move constructor
    LinkedList(LinkedList &&other) noexcept
        : head(other.head),
          tail(other.tail),
          count(other.count)
    {
        other.head = nullptr;
        other.tail = nullptr;
        other.count = 0;
    }

    // Move assignment
    LinkedList &operator=(LinkedList &&other) noexcept
    {
        if (this != &other)
        {
            clear();

            head = other.head;
            tail = other.tail;
            count = other.count;

            other.head = nullptr;
            other.tail = nullptr;
            other.count = 0;
        }

        return *this;
    }

    // Insert at the end
    void append(const T &value)
    {
        Node *newNode = new Node(value);

        if (head == nullptr)
        {
            head = newNode;
            tail = newNode;
        }
        else
        {
            tail->next = newNode;
            tail = newNode;
        }

        count++;
    }

    // Get element by index
    T &get(int index)
    {
        if (index < 0 || index >= count)
        {
            throw std::out_of_range("Invalid index");
        }

        Node *current = head;

        for (int i = 0; i < index; i++)
        {
            current = current->next;
        }

        return current->data;
    }

    const T &get(int index) const
    {
        if (index < 0 || index >= count)
        {
            throw std::out_of_range("Invalid index");
        }

        const Node *current = head;

        for (int i = 0; i < index; i++)
        {
            current = current->next;
        }

        return current->data;
    }

    // Remove element by index
    bool remove(int index)
    {
        if (index < 0 || index >= count)
        {
            return false;
        }

        Node *current = head;
        Node *previous = nullptr;

        for (int i = 0; i < index; i++)
        {
            previous = current;
            current = current->next;
        }

        if (previous == nullptr)
        {
            head = current->next;
        }
        else
        {
            previous->next = current->next;
        }

        if (current == tail)
        {
            tail = previous;
        }

        delete current;
        count--;

        return true;
    }

    // Get number of elements
    int size() const
    {
        return count;
    }

    // Check whether list is empty
    bool isEmpty() const
    {
        return head == nullptr;
    }

    // Delete all nodes
    void clear()
    {
        while (head != nullptr)
        {
            Node *temp = head;
            head = head->next;

            delete temp;
        }

        tail = nullptr;
        count = 0;
    }

    // Display list
    void display() const
    {
        Node *current = head;

        while (current != nullptr)
        {
            std::cout << current->data << " -> ";
            current = current->next;
        }

        std::cout << "NULL" << std::endl;
    }

    // Find an element using a condition
    template <typename Predicate>
    T *findIf(Predicate predicate)
    {
        Node *current = head;

        while (current != nullptr)
        {
            if (predicate(current->data))
            {
                return &current->data;
            }

            current = current->next;
        }

        return nullptr;
    }

    // Const version of findIf
    template <typename Predicate>
    const T *findIf(Predicate predicate) const
    {
        const Node *current = head;

        while (current != nullptr)
        {
            if (predicate(current->data))
            {
                return &current->data;
            }

            current = current->next;
        }

        return nullptr;
    }

    // Remove the first element matching a condition
    template <typename Predicate>
    bool removeIf(Predicate predicate)
    {
        Node *current = head;
        Node *previous = nullptr;

        while (current != nullptr)
        {
            if (predicate(current->data))
            {
                if (previous == nullptr)
                {
                    head = current->next;
                }
                else
                {
                    previous->next = current->next;
                }

                if (current == tail)
                {
                    tail = previous;
                }

                delete current;
                count--;

                return true;
            }

            previous = current;
            current = current->next;
        }

        return false;
    }

    // Traverse the list without using indexed access
    template <typename Function>
    void forEach(Function function)
    {
        Node *current = head;

        while (current != nullptr)
        {
            function(current->data);
            current = current->next;
        }
    }

    template <typename Function>
    void forEach(Function function) const
    {
        const Node *current = head;

        while (current != nullptr)
        {
            function(current->data);
            current = current->next;
        }
    }

    bool transferTo(LinkedList<T> &destination, int index)
    {
        if (this == &destination || index < 0 || index >= count)
        {
            return false;
        }

        Node *current = head;
        Node *previous = nullptr;

        for (int i = 0; i < index; i++)
        {
            previous = current;
            current = current->next;
        }

        // Detach the existing node from this list
        if (previous == nullptr)
        {
            head = current->next;
        }
        else
        {
            previous->next = current->next;
        }

        if (current == tail)
        {
            tail = previous;
        }

        count--;

        // Attach that same node to the destination list
        current->next = nullptr;

        if (destination.head == nullptr)
        {
            destination.head = current;
            destination.tail = current;
        }
        else
        {
            destination.tail->next = current;
            destination.tail = current;
        }

        destination.count++;

        return true;
    }
};
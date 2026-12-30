#pragma once
#include <iostream>
#include <stdexcept>

template <typename T>
class Array
{
private:
    T *data;
    int currentSize;
    int capacity;

    void resize()
    {
        int newCapacity = capacity * 2;

        T *newData = new T[newCapacity];

        for (int i = 0; i < currentSize; i++)
        {
            newData[i] = data[i];
        }

        delete[] data;

        data = newData;
        capacity = newCapacity;
    }

public:
    Array(int initialCapacity = 4)
    {
        if (initialCapacity < 1)
        {
            initialCapacity = 1;
        }

        capacity = initialCapacity;
        currentSize = 0;

        data = new T[capacity];
    }

    ~Array()
    {
        delete[] data;
    }

    // Copy constructor
    Array(const Array &other)
    {
        capacity = other.capacity;
        currentSize = other.currentSize;

        data = new T[capacity];

        for (int i = 0; i < currentSize; i++)
        {
            data[i] = other.data[i];
        }
    }

    // Copy assignment
    Array &operator=(const Array &other)
    {
        if (this != &other)
        {
            T *newData = new T[other.capacity];

            for (int i = 0; i < other.currentSize; i++)
            {
                newData[i] = other.data[i];
            }

            delete[] data;

            data = newData;
            capacity = other.capacity;
            currentSize = other.currentSize;
        }

        return *this;
    }

    // Move constructor
    Array(Array &&other) noexcept
        : data(other.data),
          currentSize(other.currentSize),
          capacity(other.capacity)
    {
        other.data = nullptr;
        other.currentSize = 0;
        other.capacity = 0;
    }

    // Move assignment
    Array &operator=(Array &&other) noexcept
    {
        if (this != &other)
        {
            delete[] data;

            data = other.data;
            currentSize = other.currentSize;
            capacity = other.capacity;

            other.data = nullptr;
            other.currentSize = 0;
            other.capacity = 0;
        }

        return *this;
    }

    void insert(const T &value)
    {
        if (currentSize == capacity)
        {
            resize();
        }

        data[currentSize] = value;
        currentSize++;
    }

    T &get(int index)
    {
        if (index < 0 || index >= currentSize)
        {
            throw std::out_of_range("Invalid array index");
        }

        return data[index];
    }

    const T &get(int index) const
    {
        if (index < 0 || index >= currentSize)
        {
            throw std::out_of_range("Invalid array index");
        }

        return data[index];
    }

    bool remove(int index)
    {
        if (index < 0 || index >= currentSize)
        {
            return false;
        }

        for (int i = index; i < currentSize - 1; i++)
        {
            data[i] = data[i + 1];
        }

        currentSize--;

        return true;
    }

    int size() const
    {
        return currentSize;
    }

    int getCapacity() const
    {
        return capacity;
    }

    void display() const
    {
        for (int i = 0; i < currentSize; i++)
        {
            std::cout << data[i] << " ";
        }

        std::cout << std::endl;
    }
};

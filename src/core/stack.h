#pragma once

#include "array.h"
#include <stdexcept>

template <typename T>
class Stack
{
private:
    Array<T> elements;

public:
    void push(const T &value)
    {
        elements.insert(value);
    }

    T pop()
    {
        if (isEmpty())
        {
            throw std::underflow_error("Cannot pop from an empty stack");
        }

        int lastIndex = elements.size() - 1;

        T value = elements.get(lastIndex);
        elements.remove(lastIndex);

        return value;
    }

    T &top()
    {
        if (isEmpty())
        {
            throw std::underflow_error("Cannot access top of an empty stack");
        }

        return elements.get(elements.size() - 1);
    }

    const T &top() const
    {
        if (isEmpty())
        {
            throw std::underflow_error("Cannot access top of an empty stack");
        }

        return elements.get(elements.size() - 1);
    }

    bool isEmpty() const
    {
        return elements.size() == 0;
    }

    int size() const
    {
        return elements.size();
    }

    void clear()
    {
        while (!isEmpty())
        {
            elements.remove(elements.size() - 1);
        }
    }
};

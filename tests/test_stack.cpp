#include <cassert>
#include <iostream>
#include <stdexcept>

#include "../src/core/stack.h"

int main()
{
    Stack<int> numbers;

    // Test initial state
    assert(numbers.isEmpty());
    assert(numbers.size() == 0);

    // Test underflow protection
    bool popThrew = false;

    try
    {
        numbers.pop();
    }
    catch (const std::underflow_error &)
    {
        popThrew = true;
    }

    assert(popThrew);

    bool topThrew = false;

    try
    {
        numbers.top();
    }
    catch (const std::underflow_error &)
    {
        topThrew = true;
    }

    assert(topThrew);

    // Test push
    numbers.push(10);
    numbers.push(20);
    numbers.push(30);

    assert(numbers.size() == 3);
    assert(numbers.top() == 30);

    // Test LIFO ordering
    assert(numbers.pop() == 30);
    assert(numbers.pop() == 20);
    assert(numbers.pop() == 10);

    assert(numbers.isEmpty());

    // Test resizing
    for (int i = 1; i <= 100; i++)
    {
        numbers.push(i);
    }

    assert(numbers.size() == 100);
    assert(numbers.top() == 100);

    for (int i = 100; i >= 1; i--)
    {
        assert(numbers.pop() == i);
    }

    assert(numbers.isEmpty());

    // Test clear
    numbers.push(50);
    numbers.push(60);
    numbers.clear();

    assert(numbers.isEmpty());
    assert(numbers.size() == 0);

    // Test copy constructor
    Stack<int> original;
    original.push(7);
    original.push(14);

    Stack<int> copied(original);

    assert(copied.pop() == 14);
    assert(original.top() == 14);

    // Test const top
    const Stack<int> &constStack = original;
    assert(constStack.top() == 14);

    std::cout << "All Stack tests passed successfully.\n";

    return 0;
}

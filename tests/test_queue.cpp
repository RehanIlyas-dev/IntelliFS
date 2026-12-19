#include <cassert>
#include <iostream>
#include <stdexcept>

#include "../src/core/queue.h"

int main()
{
    Queue<int> numbers;

    assert(numbers.isEmpty());
    assert(numbers.size() == 0);

    bool frontThrew = false;
    try
    {
        numbers.front();
    }
    catch (const std::out_of_range &)
    {
        frontThrew = true;
    }
    assert(frontThrew);

    bool rearThrew = false;
    try
    {
        numbers.rear();
    }
    catch (const std::out_of_range &)
    {
        rearThrew = true;
    }
    assert(rearThrew);

    numbers.enqueue(10);
    numbers.enqueue(20);
    numbers.enqueue(30);

    assert(numbers.size() == 3);
    assert(numbers.front() == 10);
    assert(numbers.rear() == 30);

    assert(numbers.dequeue());
    assert(numbers.front() == 20);
    assert(numbers.size() == 2);

    assert(numbers.dequeue());
    assert(numbers.dequeue());
    assert(numbers.isEmpty());
    assert(!numbers.dequeue());

    numbers.enqueue(40);
    numbers.enqueue(50);
    numbers.clear();

    assert(numbers.isEmpty());
    assert(numbers.size() == 0);

    std::cout << "All Queue tests passed successfully.\n";

    return 0;
}

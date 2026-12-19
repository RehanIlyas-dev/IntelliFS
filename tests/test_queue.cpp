
#include <iostream>
#include "../src/core/queue.h"

int main()
{
    Queue<int> q;

    std::cout << "Testing Queue..." << std::endl;

    // Test empty Queue
    if (!q.isEmpty())
    {
        std::cout << "Empty test failed!" << std::endl;
        return 1;
    }

    // Test enqueue
    q.enqueue(10);
    q.enqueue(20);
    q.enqueue(30);

    if (q.size() != 3)
    {
        std::cout << "Enqueue test failed!" << std::endl;
        return 1;
    }

    // Test front and rear
    if (q.front() != 10 || q.rear() != 30)
    {
        std::cout << "Front/Rear test failed!" << std::endl;
        return 1;
    }

    // Test dequeue
    q.dequeue();

    if (q.front() != 20 || q.size() != 2)
    {
        std::cout << "Dequeue test failed!" << std::endl;
        return 1;
    }

    // Test complete removal
    q.dequeue();
    q.dequeue();

    if (!q.isEmpty())
    {
        std::cout << "Empty after dequeue test failed!" << std::endl;
        return 1;
    }

    // Test dequeue on empty Queue
    if (q.dequeue())
    {
        std::cout << "Empty dequeue test failed!" << std::endl;
        return 1;
    }

    // Test clear
    q.enqueue(40);
    q.enqueue(50);
    q.clear();

    if (!q.isEmpty() || q.size() != 0)
    {
        std::cout << "Clear test failed!" << std::endl;
        return 1;
    }

    std::cout << "All Queue tests passed!" << std::endl;

    return 0;
}

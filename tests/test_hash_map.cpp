#include <cassert>
#include <cstddef>
#include <iostream>
#include <string>
#include <stdexcept>

#include "../src/core/hash_map.h"

struct ConstantHasher // Hasher that always returns the same hash value to force collisions
{
    std::size_t operator()(int) const
    {
        return 0;
    }
};

int main()
{
    // Test initialization
    HashMap<int, std::string, ConstantHasher> map(4);

    assert(map.isEmpty());
    assert(map.size() == 0);
    assert(map.bucketCount() == 4);
    assert(map.loadFactor() == 0.0);

    // Test collision handling
    assert(map.insert(10, "Ten"));
    assert(map.insert(20, "Twenty"));
    assert(map.insert(30, "Thirty"));

    assert(map.size() == 3);
    assert(map.loadFactor() == 0.75);

    assert(*map.find(10) == "Ten");
    assert(*map.find(20) == "Twenty");
    assert(*map.find(30) == "Thirty");

    // Test updating an existing key
    assert(!map.insert(20, "Updated Twenty"));

    assert(map.size() == 3);
    assert(*map.find(20) == "Updated Twenty");

    // Test missing keys
    assert(!map.contains(99));
    assert(map.find(99) == nullptr);

    // Test deletion from a collision chain
    assert(map.remove(20));
    assert(!map.contains(20));
    assert(map.contains(10));
    assert(map.contains(30));
    assert(map.size() == 2);

    // Test deletion from the beginning and end of a chain
    assert(map.remove(10));
    assert(map.remove(30));
    assert(map.isEmpty());

    assert(!map.remove(30));

    // Test automatic rehashing
    HashMap<int, int> growingMap(2);

    for (int i = 0; i < 100; i++)
    {
        assert(growingMap.insert(i, i * 10));
    }

    assert(growingMap.size() == 100);
    assert(growingMap.bucketCount() > 2);
    assert(growingMap.loadFactor() <= 0.75);

    for (int i = 0; i < 100; i++)
    {
        int* value = growingMap.find(i);

        assert(value != nullptr);
        assert(*value == i * 10);
    }

    // Test value modification through find()
    int* value = growingMap.find(5);

    assert(value != nullptr);

    *value = 999;
    assert(*growingMap.find(5) == 999);

    // Test const lookup
    const HashMap<int, int>& constMap = growingMap;

    const int* constValue = constMap.find(5);

    assert(constValue != nullptr);
    assert(*constValue == 999);

    // Test forEach
    int visitedCount = 0;

    growingMap.forEach(
        [&](const int& key, const int& storedValue)
        {
            assert(key >= 0 && key < 100);

            if (key != 5)
            {
                assert(storedValue == key * 10);
            }

            visitedCount++;
        }
    );

    assert(visitedCount == 100);

    // Test copy constructor
    HashMap<int, int> copiedMap(growingMap);

    assert(copiedMap.size() == growingMap.size());
    assert(*copiedMap.find(5) == 999);

    copiedMap.remove(5);

    assert(!copiedMap.contains(5));
    assert(growingMap.contains(5));

    // Test clear
    growingMap.clear();

    assert(growingMap.isEmpty());
    assert(growingMap.size() == 0);
    assert(growingMap.loadFactor() == 0.0);

    // Test string keys
    HashMap<std::string, int> fileIndex;

    assert(fileIndex.insert("report.txt", 101));
    assert(fileIndex.insert("notes.txt", 102));

    assert(*fileIndex.find("report.txt") == 101);
    assert(*fileIndex.find("notes.txt") == 102);

    std::cout << "All HashMap tests passed successfully.\n";

    return 0;
}
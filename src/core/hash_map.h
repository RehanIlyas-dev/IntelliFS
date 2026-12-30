#pragma once

#include "array.h"
#include "linked_list.h"

#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <stdexcept>
#include <utility>

template <typename Key, typename Value, typename Hasher = std::hash<Key>>
class HashMap
{
private:
    struct Entry
    {
        Key key;
        Value value;

        Entry(const Key &keyValue, const Value &storedValue) : key(keyValue), value(storedValue)
        {
        }
    };

    Array<LinkedList<Entry>> buckets; // Array of linked lists containing entries (key-value pairs)
    int entryCount;
    double maxLoadFactor;
    Hasher hasher;

    int bucketIndex(const Key &key, int bucketTotal) const
    {
        return static_cast<int>(hasher(key) % static_cast<std::size_t>(bucketTotal));
    }

    int bucketIndex(const Key &key) const
    {
        return bucketIndex(key, buckets.size());
    }

    void rehash(int newBucketCount)
    {
        Array<LinkedList<Entry>> newBuckets(newBucketCount);

        for (int i = 0; i < newBucketCount; i++)
        {
            newBuckets.insert(LinkedList<Entry>());
        }

        for (int i = 0; i < buckets.size(); i++)
        {
            buckets.get(i).forEach(
                [&](const Entry &entry)
                {
                    int index = bucketIndex(entry.key, newBucketCount);
                    newBuckets.get(index).append(entry);
                });
        }

        buckets = std::move(newBuckets);
    }

public:
    explicit HashMap(int initialBucketCount = 8, double loadFactorLimit = 0.75)
        : buckets(initialBucketCount > 0 ? initialBucketCount : 1),
          entryCount(0),
          maxLoadFactor(loadFactorLimit),
          hasher()
    {
        if (!std::isfinite(maxLoadFactor) || maxLoadFactor <= 0.0)
        {
            throw std::invalid_argument("Invalid maximum load factor");
        }

        int count = initialBucketCount > 0 ? initialBucketCount : 1;

        for (int i = 0; i < count; i++)
        {
            buckets.insert(LinkedList<Entry>());
        }
    }

    bool insert(const Key &key, const Value &value)
    {
        int index = bucketIndex(key);

        Entry *existing = buckets.get(index).findIf(
            [&](const Entry &entry)
            {
                return entry.key == key;
            });

        if (existing != nullptr)
        {
            existing->value = value;
            return false;
        }

        buckets.get(index).append(Entry(key, value));
        entryCount++;

        while (loadFactor() > maxLoadFactor)
        {
            if (bucketCount() > std::numeric_limits<int>::max() / 2)
            {
                throw std::length_error("HashMap cannot grow further");
            }

            rehash(bucketCount() * 2);
        }

        return true;
    }

    Value *find(const Key &key)
    {
        int index = bucketIndex(key);

        Entry *entry = buckets.get(index).findIf(
            [&](const Entry &item)
            {
                return item.key == key;
            });

        return entry == nullptr ? nullptr : &entry->value;
    }

    const Value *find(const Key &key) const
    {
        int index = bucketIndex(key);

        const Entry *entry = buckets.get(index).findIf(
            [&](const Entry &item)
            {
                return item.key == key;
            });

        return entry == nullptr ? nullptr : &entry->value;
    }

    bool contains(const Key &key) const
    {
        return find(key) != nullptr;
    }

    bool remove(const Key &key)
    {
        int index = bucketIndex(key);

        bool removed = buckets.get(index).removeIf(
            [&](const Entry &entry)
            {
                return entry.key == key;
            });

        if (removed)
        {
            entryCount--;
        }

        return removed;
    }

    int size() const
    {
        return entryCount;
    }

    bool isEmpty() const
    {
        return entryCount == 0;
    }

    int bucketCount() const
    {
        return buckets.size();
    } const

    double loadFactor() const
    {
        return static_cast<double>(entryCount) / bucketCount();
    }

    void clear()
    {
        for (int i = 0; i < buckets.size(); i++)
        {
            buckets.get(i).clear();
        }

        entryCount = 0;
    }

    template <typename Function>
    void forEach(Function function) const
    {
        for (int i = 0; i < buckets.size(); i++)
        {
            buckets.get(i).forEach(
                [&](const Entry &entry)
                {
                    function(entry.key, entry.value);
                });
        }
    }
};

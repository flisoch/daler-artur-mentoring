#pragma once

/**
 * Copyright 2017 HashMap Development Team
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 */

#include "HashNode.h"
#include "KeyHash.h"
#include <atomic>
#include <cstddef>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <vector>

// Hash map class template
template <typename K, typename V, typename F>
class HashMap
{
public:
    HashMap(size_t tableSize) :
        table(),
        hashFunc(),
        bucketMutexes(std::make_unique<std::shared_mutex[]>(tableSize))
    {
        table.reserve(tableSize);
    }

    ~HashMap()
    {
        // destroy all buckets one by one
        for (size_t i = 0; i < table.size(); ++i) {
            HashNode<K, V> *entry = table[i];

            while (entry != NULL) {
                HashNode<K, V> *prev = entry;
                entry = entry->getNext();
                delete prev;
            }

            table[i] = NULL;
        }
    }

    bool get(const K &key, V &value)
    {
        std::shared_lock<std::shared_mutex> globalLock(globalMutex);

        unsigned long index = hashFunc(key) % table.capacity();
        std::shared_lock<std::shared_mutex> lock(bucketMutexes[index]);

        HashNode<K, V> *entry = table[index];

        while (entry != NULL) {
            if (entry->getKey() == key) {
                value = entry->getValue();
                return true;
            }

            entry = entry->getNext();
        }

        return false;
    }

    void put(const K &key, const V &value)
    {
        std::shared_lock<std::shared_mutex> globalLock(globalMutex);

        if (size.load(std::memory_order::relaxed) > table.size() * maxLoadFactor)
        {
            globalLock.unlock();
            rehash();
        }

        unsigned long index = hashFunc(key) % table.capacity();
        std::unique_lock<std::shared_mutex> lock(bucketMutexes[index]);

        HashNode<K, V> *prev = NULL;
        HashNode<K, V> *entry = table[index];

        while (entry != NULL && entry->getKey() != key) {
            prev = entry;
            entry = entry->getNext();
        }

        if (entry == NULL) {
            entry = new HashNode<K, V>(key, value);

            if (prev == NULL) {
                // insert as first bucket
                table[index] = entry;
                size.fetch_add(1, std::memory_order_relaxed);

            } else {
                prev->setNext(entry);
            }

        } else {
            // just update the value
            entry->setValue(value);
        }
    }

    void remove(const K &key)
    {
        unsigned long hashValue = hashFunc(key);
        std::unique_lock<std::shared_mutex> lock(bucketMutexes[hashValue]);

        HashNode<K, V> *prev = NULL;
        HashNode<K, V> *entry = table[hashValue];

        while (entry != NULL && entry->getKey() != key) {
            prev = entry;
            entry = entry->getNext();
        }

        if (entry == NULL) {
            // key not found
            return;

        } else {
            if (prev == NULL) {
                // remove first bucket of the list
                table[hashValue] = entry->getNext();

            } else {
                prev->setNext(entry->getNext());
            }

            delete entry;
        }
    }

private:
    void rehash()
    {
        std::unique_lock<std::shared_mutex> globalLock(globalMutex);

        std::vector<HashNode<K, V>> newTable(table.capacity() * 2, nullptr);

        for (size_t i = 0; i < table.size(); ++i)
        {
            HashNode<K, V> *entry = table[i];

            while (entry != nullptr) {
                unsigned long index = hashFunc(entry->getKey()) % newTable.capacity();

                HashNode<K, V> *next = entry->getNext();
                newTable[index] = entry;
                entry->setNext(newTable[newIdx]);
                entry = next;
            }

            table[i] = NULL;
        }
    }

private:
    HashMap(const HashMap & other);
    const HashMap & operator=(const HashMap & other);
    // hash table
    std::vector<HashNode<K, V>*> table;
    // HashNode<K, V> *table[tableSize];
    F hashFunc;

    std::unique_ptr<std::shared_mutex[]> bucketMutexes;
    std::shared_mutex globalMutex;
    std::atomic<int> size = 0;
    static constexpr double maxLoadFactor = 0.75;
};

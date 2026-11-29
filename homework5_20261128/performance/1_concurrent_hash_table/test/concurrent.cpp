#include <array>
#include <atomic>
#include <iostream>
#include <thread>

#include "../hashmap/HashMap.h"

/*
cmake -S homework5_20261128/performance/1_concurrent_hash_table \
  -B build-tsan \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=thread"

cmake --build build-tsan --target concurrent
./build-tsan/test/concurrent
*/

int main()
{
    // 3 писателя, каждый свой ключ пишет, но все в один бакет
    // ещё один писатель в отдельный бакет пишет
    constexpr int iterations = 10'000;
    constexpr unsigned long bucket_count = 8;
    constexpr std::array keys{1, 9, 17, 2}; // Buckets 1, 1, 1, and 2.
    constexpr int removable_key = keys.front();
    const auto hash = [](const int& key)
    {
        return static_cast<unsigned long>(key) % bucket_count;
    };
    const auto initial_value = [](int key)
    {
        return key * (iterations + 1);
    };

    HashMap<int, int, bucket_count, decltype(hash)> map;
    for (int key : keys)
    {
        map.put(key, initial_value(key));
    }

    std::atomic<bool> failed{false};
    auto writer = [&](int key)
    {
        for (int i = 1; i <= iterations; ++i)
        {
            if (key == removable_key)
            {
                map.remove(key);
            }
            map.put(key, initial_value(key) + i);
        }
    };
    auto reader = [&]
    {
        for (int i = 0; i < iterations; ++i)
        {
            for (int key : keys)
            {
                int value = 0;
                if (map.get(key, value))
                {
                    if (value >= initial_value(key) &&
                        value <= initial_value(key) + iterations)
                    {
                        continue;
                    }
                } 
                else if (key == removable_key)
                {
                    continue;
                }

                std::cerr << "Unexpected read for key " << key << '\n';
                failed = true;
                return;
            }
        }
    };

    std::array<std::thread, keys.size()> writers;
    std::array<std::thread, 12> readers;
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        writers[i] = std::thread(writer, keys[i]);
    }
    for (auto& thread : readers)
    {
        thread = std::thread(reader);
    }

    for (auto& thread : writers)
    {
        thread.join();
    }
    for (auto& thread : readers)
    {
        thread.join();
    }

    for (int key : keys)
    {
        int value = 0;
        if (!map.get(key, value) || value != initial_value(key) + iterations)
        {
            std::cerr << "Unexpected final value for key " << key << '\n';
            return 1;
        }
    }
    return failed ? 1 : 0;
}

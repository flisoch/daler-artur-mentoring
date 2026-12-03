
#include <cstddef>
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <stdexcept>
#include <unordered_map>
#include <vector>
#include <iostream>
#include <thread>
#include <barrier>

#include "../../utils/benchmarks_utils.hpp"

template<typename THash = std::hash<int>>
class LRUCache {
public:
    LRUCache(size_t capacity) : capacity_{capacity} {
        
    }
    
    int get(int key) {
        if (auto it = map_.find(key); it != map_.end())
        {
            auto pairIt = it->second;
            values_.splice(values_.begin(), values_, pairIt);
            return pairIt->second;
        }

        return -1;
    }
    
    void put(int key, int value) {

        if (auto it = map_.find(key); it != map_.end())
        {
            auto pairIt = it->second;
            pairIt->second = value;
            values_.splice(values_.begin(), values_, pairIt);
            return;
        }

        
        values_.emplace_front(key, value);
        map_[key] = values_.begin();

        if (map_.size() > capacity_)
        {
            auto pair = values_.back();
            map_.erase(pair.first);
            values_.pop_back();
        }
    }
private:
    using TList = std::list<std::pair<int, int>>;
    TList values_; 
    std::unordered_map<int, typename TList::iterator, THash> map_;
    size_t capacity_{0};
};

/**
 * Your LRUCache object will be instantiated and called as such:
 * LRUCache* obj = new LRUCache(capacity);
 * int param_1 = obj->get(key);
 * obj->put(key,value);
 */

 /*
    1. Проверить, что при обновлении, это обновление видно другим
    Но ведь Get - это тоже своего рода обновление? но только на values
 */

template<int Capacity = 120, int BucketCount = 12, typename THash = std::hash<int>>
class ConcurrentLRUCache
{
    static_assert(Capacity != 0, "cache size cannot be zero");
    static_assert(BucketCount != 0, "bucket count cannot be zero");
    static_assert(Capacity >= BucketCount, "Total cache size cannot be less than bucket count");

public:   
    ConcurrentLRUCache()
        : mutexes_(BucketCount)
    {
        size_t cache_size = Capacity / BucketCount;

        for (size_t i = 0; i < BucketCount; ++i)
        {
            caches_.push_back(std::make_unique<LRUCache<THash>>(cache_size));
        }

    }

    int get(int key) {
        size_t index = THash{}(key) % BucketCount;
        std::scoped_lock<std::mutex> lock(mutexes_[index].mutex);

        return caches_[index]->get(key);;
    }

    void put(int key, int value) {
        size_t index = THash{}(key) % BucketCount;
        std::scoped_lock<std::mutex> lock(mutexes_[index].mutex);

        caches_[index]->put(key, value);
    }

private:

    std::vector<std::unique_ptr<LRUCache<THash>>> caches_;
    struct alignas(64) BucketMutex {
        std::mutex mutex;
    };
    std::vector<BucketMutex> mutexes_;
};


bool correctness_test()
{
    bool is_correct = true;

    static constexpr size_t SIZE = 2;
    ConcurrentLRUCache<SIZE, SIZE> cache;

    cache.put(1, 1); // cache is {{},{1=1}}
    cache.put(2, 2); // cache is {{2=2}, {1=1}}
    is_correct &= cache.get(1) == 1;    // return 1
    cache.put(4, 4); // LRU key for bucket=0 was 2, evicts key 2, cache is {{4=4}, {1=1}}
    is_correct &= cache.get(2) == -1;    // returns -1 (not found)
    cache.put(3, 3); // LRU key for bucket=1 was 1, evicts key 1, cache is {{4=4}, {3=3}}
    is_correct &= cache.get(1) == -1;    // return -1 (not found)
    is_correct &= cache.get(3) == 3;    // return 3
    is_correct &= cache.get(4) == 4;    // return 4

    return is_correct;
}

static constexpr size_t CACHE_ELEMENTS = 100000;
static constexpr size_t THREAD_COUNT = 16;
using TConcurrentLRUCache = ConcurrentLRUCache<CACHE_ELEMENTS, THREAD_COUNT * 4>;

void benchmark_LRUCache(size_t cache_elements)
{
    LRUCache cache(cache_elements);

    Timer timer;
    timer.start();

    // put
    for (size_t i = 0 ; i < cache_elements; ++i)
    {
        cache.put(static_cast<int>(i), static_cast<int>(i + 1));
    }
    // update
    for (size_t i = 0 ; i < cache_elements; ++i)
    {
        cache.put(static_cast<int>(i), static_cast<int>(i));
    }

    // put half more
    for (size_t i = cache_elements; i < cache_elements * 2 ; i += 2)
    {
        cache.put(static_cast<int>(i), static_cast<int>(i));
    }

    // get 2x, some may be -1
    int64_t sum = 0;

    for (size_t i = 0 ; i < cache_elements * 2; ++i)
    {
        sum += cache.get(static_cast<int>(i));
    }

    timer.end();
    std::cout << sum << "\n";
    std::cout << "Elapsed time: " << timer.elapsed_time() << "\n";
}

int worker_function(TConcurrentLRUCache& cache, size_t worker_index)
{
    // put
    for (size_t i = worker_index; i < CACHE_ELEMENTS; i += THREAD_COUNT)
    {
        cache.put(static_cast<int>(i), static_cast<int>(i+1));
    }
    // update
    for (size_t i = worker_index; i < CACHE_ELEMENTS; i += THREAD_COUNT)
    {
        cache.put(static_cast<int>(i), static_cast<int>(i));
    }

    // put half more
    for (size_t i = CACHE_ELEMENTS + 2 * worker_index; i < CACHE_ELEMENTS * 2 ; i += THREAD_COUNT * 2)
    {
        cache.put(static_cast<int>(i), static_cast<int>(i));
    }

    // get 2x, some may be -1
    int64_t sum = 0;

    for (size_t i = worker_index ; size_t(i) < CACHE_ELEMENTS * 2; i += THREAD_COUNT)
    {
        sum += cache.get(static_cast<int>(i));
    }

    return sum;
}

void benchmark_ConcurrentLRUCache()
{
    TConcurrentLRUCache cache;
    std::vector<std::thread> threads;

    Timer timer;
    timer.start();

    for (size_t i = 0; i < THREAD_COUNT; ++i)
    {
        threads.emplace_back(worker_function, std::ref(cache), i);
    }
    
    for (size_t i = 0; i < THREAD_COUNT; ++i)
    {
        threads[i].join();
    }

    timer.end();
    std::cout << "Elapsed time: " << timer.elapsed_time() << "\n";
}

int main()
{
    std::cout << "Correctness test: " << (correctness_test() ? "PASSED" : "FAILED") << "\n";

    benchmark_LRUCache(CACHE_ELEMENTS);
    benchmark_ConcurrentLRUCache();
}

/*
 daler-yuldashev@msk-ws-22  ~/daler-artur-mentoring/homework5_20261128/performance   master ±  ./a.out
Correctness test: PASSED
9 runs per configuration, 100000 elements, 32 concurrent buckets
Cache        Workers  Workload ms   Total ms   Workload speedup   Checksum
LRU                1       12.613     12.613             1.00x   101248425000
Concurrent         1       23.675     23.787             0.53x    89998650000
Concurrent         2       18.187     18.257             0.69x    87179573136
Concurrent         4       12.241     12.335             1.03x    74573134128
Concurrent         6       14.439     14.632             0.87x    89446610096
Concurrent         8        6.708      6.925             1.88x    82916972320
Concurrent        12       11.638     11.947             1.08x    75120200246
Concurrent        16        5.262      5.624             2.40x    63530539193


Without Alignas:

9 runs per configuration, 100000 elements, 32 concurrent buckets
Cache        Workers  Workload ms   Total ms   Workload speedup   Checksum
LRU                1       12.357     12.357             1.00x   101248425000
Concurrent         1       23.540     23.584             0.52x    89998650000
Concurrent         2       19.700     19.752             0.63x    87759751312
Concurrent         4       14.039     14.129             0.88x    87936674373
Concurrent         6       15.657     15.812             0.79x    89703350128
Concurrent         8        8.602      8.826             1.44x    81258862689
Concurrent        12       11.885     12.268             1.04x    80654011628
Concurrent        16        7.087      7.428             1.74x    66497760938
*/
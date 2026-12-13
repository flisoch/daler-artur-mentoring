/*
1. Seqlock - написать, погонять под Relacy корректность чтения под секлоком (возможно понадобятся дополнительные барьеры)
*/

#ifdef USE_RELACY
    #include <relacy/relacy_std.hpp>
#else
    #include <atomic>
    #include <chrono>
    #include <cstddef>
    #include <cstdint>
    #include <thread>
    #include <vector>
    #include <iostream>
#endif

template <typename T>
class Seqlock
{
public:
    void write(T new_state)
    {
        counter.fetch_add(1);
        curState.exchange(new_state);
        counter.fetch_add(1);
    }

    T read()
    {
        T value;
        int64_t seq_before;
        int64_t seq_after;

       do {
            seq_before = counter.load();

            if (seq_before & 1)
            {
                continue;
            }

            value = curState.load(std::memory_order_relaxed);

            seq_after = counter.load();

        } while (seq_before != seq_after);

        return value;
    }

private:
    std::atomic<T> curState;
    std::atomic_int64_t counter {0};
};

int main()
{
    Seqlock<int64_t> data;
    data.write(0);

    std::jthread writer = std::jthread([&data]()
        {
            for (size_t i = 0; i < 10'000; ++i)
            {
                data.write(static_cast<int64_t>(i));
                std::this_thread::sleep_for(std::chrono::microseconds(1));
            }
        });
        
    std::vector<std::jthread> readers;
    readers.reserve(5);

    for (size_t i = 0; i < 5; ++i)
    {
        readers.emplace_back([&data](){
            int64_t local_sum = 0;
            for (size_t i = 0; i < 100'000; ++i)
            {
                auto copy = data.read();
                local_sum += copy;
            }

            std::cout << local_sum << "\n";
        });
    }

    data.read();

    return 0;
}
/*
1. Почитать про std::bind, прокинуть функцию с 3 аргументами как компаратор в кучу

*/

#include <functional>
#include <iostream>
#include <queue>
#include <vector>

template<typename T>
bool comparator(const T& lhs, const T& rhs, bool is_max_heap)
{
    return is_max_heap ? lhs < rhs : rhs < lhs;
}

int main()
{
    auto greater = std::bind(comparator<int>, std::placeholders::_1, std::placeholders::_2, false);
    std::priority_queue<int, std::vector<int>, decltype(greater)> q(greater);
    
    q.push(7);
    q.push(2);
    q.push(10);
    q.push(1);

    while (!q.empty())
    {
        std::cout << q.top() << "\n";   // 1 2 7 10
        q.pop();
    }

    auto less = std::bind(comparator<int>, std::placeholders::_1, std::placeholders::_2, true);
    std::priority_queue<int, std::vector<int>, decltype(less)> q1(less);
    q1.push(7);
    q1.push(2);
    q1.push(10);
    q1.push(1);

    while (!q1.empty())
    {
        std::cout << q1.top() << "\n";   // 10 7 2 1
        q1.pop();
    }


    return 0;
}
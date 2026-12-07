/*
2. Почитать про overload idiom и std::visit, сделать визитор примерно такой:
overloaded { [](const Foo& foo) { ... }, [](const Bar& bar) { ... }, ...};
*/

// clang++ 2_overloaded_variant.cpp -std=c++23

#include <iostream>
#include <ostream>
#include <variant>

struct Foo
{
    friend std::ostream& operator<<(std::ostream& os, const Foo&)
    {
        os << "Foo";
        return os;
    }
};

struct Bar
{
    friend std::ostream& operator<<(std::ostream& os, const Bar&)
    {
        os << "Bar";
        return os;
    }
};

template<typename... Ts>
struct overloaded : Ts ...
{
    using Ts::operator()...;
};

int main()
{
    std::variant<Foo, Bar> value1 = Foo{};
    std::variant<Foo, Bar> value2 = Bar{};

    auto visitor = overloaded
        {
            [](const Foo& foo){ std::cout << foo << "\n";},
            [](const Bar& bar){ std::cout << bar << "\n";}
        };
        
    std::visit(visitor, value1);
    std::visit(visitor, value2);

    return 0;
}
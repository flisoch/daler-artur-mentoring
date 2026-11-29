#include <iostream>
#include <string>
#include <assert.h>
#include "../hashmap/HashMap.h"

using namespace std;

struct MyKeyHash {
    unsigned long operator()(const int& k) const
    {   
        const int remainder = k % 10;

        return static_cast<unsigned long>(remainder < 0 ? 10 + remainder : remainder);
    }
};

int main()
{
    HashMap<int, string, 10, MyKeyHash> hmap;
    hmap.put(1, "1");
    hmap.put(2, "2");
    hmap.put(3, "3");

    string value;
    bool result = hmap.get(2, value);
    assert(result);
    assert(value == "2");

    result = hmap.get(3, value);
    assert(result);
    assert(value == "3");

    hmap.remove(3);
    result = hmap.get(3, value);
    assert(!result);
}

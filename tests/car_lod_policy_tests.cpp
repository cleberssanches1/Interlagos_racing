#include <cassert>
#include "car_lod_policy.hpp"
int main()
{
    using CarLodPolicy::Select;
    assert(Select(20,20,290) == 1);
    assert(Select(20,22,290) == 1);
    assert(Select(20,23,290) == 2);
    assert(Select(20,26,290) == 2);
    assert(Select(20,27,290) == 3);
    assert(Select(2,289,290) == 2);
    assert(Select(2,286,290) == 2);
    assert(Select(2,285,290) == 3);
    assert(Select(2,-1,290) == 1);
    assert(Select(0,20,290) == 1);
    using CarLodPolicy::SelectRailOther;
    assert(SelectRailOther(20,20,290) == 2);
    assert(SelectRailOther(20,21,290) == 2);
    assert(SelectRailOther(20,19,290) == 2);
    assert(SelectRailOther(20,22,290) == 2);
    assert(SelectRailOther(20,24,290) == 2);
    assert(SelectRailOther(20,25,290) == 3);
    assert(SelectRailOther(290,1,290) == 2);
    assert(SelectRailOther(1,290,290) == 2);
    assert(SelectRailOther(2,288,290) == 2);
    assert(SelectRailOther(2,287,290) == 3);
    assert(SelectRailOther(20,-1,290) == 2);
}

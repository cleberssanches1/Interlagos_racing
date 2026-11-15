#include <cassert>
#include "car_lod_policy.hpp"

int main()
{
    using CarLodPolicy::SelectRailOther;
    constexpr int32_t lod2 = AUTO_LAP_CAR_LOD2_SEGMENTS;
    constexpr int32_t lod3 = AUTO_LAP_CAR_LOD3_SEGMENTS;
    static_assert(lod3 < 100);
    if (lod2 > 0) assert(SelectRailOther(100, 100 + lod2 - 1, 290) == 1);
    if (lod2 < lod3) assert(SelectRailOther(100, 100 + lod2, 290) == 2);
    if (lod3 > lod2) assert(SelectRailOther(100, 100 + lod3 - 1, 290) == 2);
    assert(SelectRailOther(100, 100 + lod3, 290) == 3);
    assert(SelectRailOther(290, 1, 290) == (lod3 <= 1 ? 3 : (lod2 <= 1 ? 2 : 1)));
    assert(SelectRailOther(100, -1, 290) == 2);
}

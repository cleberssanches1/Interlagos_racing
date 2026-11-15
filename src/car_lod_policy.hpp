#pragma once
#include <cstdint>
#ifndef AUTO_LAP_CAR_LOD2_SEGMENTS
#define AUTO_LAP_CAR_LOD2_SEGMENTS 0
#endif
#ifndef AUTO_LAP_CAR_LOD3_SEGMENTS
#define AUTO_LAP_CAR_LOD3_SEGMENTS 5
#endif
#if AUTO_LAP_CAR_LOD2_SEGMENTS < 0 || AUTO_LAP_CAR_LOD3_SEGMENTS < AUTO_LAP_CAR_LOD2_SEGMENTS
#error "Car LOD distances must satisfy 0 <= LOD2 <= LOD3"
#endif
namespace CarLodPolicy
{
inline int32_t SegmentGap(int32_t a, int32_t b, int32_t count)
{
    if (count <= 0 || a <= 0 || b <= 0 || a > count || b > count) return -1;
    int32_t gap = a > b ? a - b : b - a;
    return gap > count - gap ? count - gap : gap;
}
inline int32_t Select(int32_t focus, int32_t other, int32_t count)
{
    const int32_t gap = SegmentGap(focus, other, count);
    return gap >= 7 ? 3 : (gap >= 3 ? 2 : 1);
}
// Configurable thresholds apply to non-focused cars in rail mode only.
// Unknown segments conservatively use LOD2.
inline int32_t SelectRailOther(int32_t focus, int32_t other, int32_t count)
{
    const int32_t gap = SegmentGap(focus, other, count);
    if (gap < 0) return 2;
    return gap >= AUTO_LAP_CAR_LOD3_SEGMENTS ? 3 :
           (gap >= AUTO_LAP_CAR_LOD2_SEGMENTS ? 2 : 1);
}
}

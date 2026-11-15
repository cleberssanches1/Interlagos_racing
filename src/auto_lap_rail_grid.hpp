#pragma once
#include <cstddef>
#include <cstdint>
#include "auto_lap_rail_motion.hpp"

#ifndef AUTO_LAP_RAIL_NPC_COUNT
#define AUTO_LAP_RAIL_NPC_COUNT 19
#endif
#if AUTO_LAP_RAIL_NPC_COUNT < 0 || AUTO_LAP_RAIL_NPC_COUNT > 19
#error "AUTO_LAP_RAIL_NPC_COUNT must be between 0 and 19"
#endif

namespace AutoLapRailGrid
{
constexpr size_t kNpcCount = 19; // fixed storage/camera capacity
constexpr size_t kConfiguredNpcCount = AUTO_LAP_RAIL_NPC_COUNT;
constexpr int32_t Segment(size_t slot) { return 3 + static_cast<int32_t>(slot / 2u); }
constexpr int32_t GuideLine(size_t slot) { return (slot & 1u) ? 2 : 0; }

// Find an exact mapped segment or interpolate across a small forward gap.
// A PATH waypoint is not necessarily present in every track segment.
template <typename Route>
inline bool FindStart(const Route& route, int32_t target, int32_t segmentCount,
                      AutoLapRailMotion::State& state)
{
    const size_t n = route.centers.size();
    if (n < 2u || route.ids.size() != n || target < 1 || target > segmentCount) return false;
    for (size_t i = 0; i < n; ++i)
    {
        if (route.ids[i] == target)
        {
            state = {};
            state.index = static_cast<uint16_t>(i);
            return AutoLapRailMotion::SkipZeroLengthSegments(route, state);
        }
    }
    for (size_t i = 0; i < n; ++i)
    {
        const size_t j = (i + 1u) % n;
        const int32_t a = route.ids[i], b = route.ids[j];
        if (a < 1 || a > segmentCount || b < 1 || b > segmentCount) continue;
        const int32_t gap = (b - a + segmentCount) % segmentCount;
        const int32_t delta = (target - a + segmentCount) % segmentCount;
        if (gap < 2 || gap > 8 || delta <= 0 || delta >= gap) continue;
        const int32_t span = AutoLapRailMotion::SpanXZ(route, i, j);
        if (span <= 0) continue;
        state = {};
        state.index = static_cast<uint16_t>(i);
        state.distanceRaw = static_cast<int32_t>((static_cast<int64_t>(span) * delta) / gap);
        return true;
    }
    return false;
}
}

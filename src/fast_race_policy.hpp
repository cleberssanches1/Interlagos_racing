#pragma once

#include <cstddef>
#include <cstdint>

#include "auto_lap_rail_grid.hpp"
#include "time_attack_session.hpp"

// Host-testable rules for the fast race. The player stays on CarPhysics.
// NPCs stay on PATH rails and never enter that solver. Storage and the
// stepper live in the game loop; this header only decides where they start
// and when they are allowed to move.
namespace FastRacePolicy
{
constexpr size_t kNpcCount = 19u;

constexpr bool UsesPlayerPhysics() { return true; }
constexpr bool NpcUsesCarPhysics() { return false; }

// Pairs share a segment, one on each side guide. Slot 0 is the first row
// behind the start line. Segment ids are 1..segmentCount.
inline int32_t GridSegment(int32_t startSegment, int32_t segmentCount, size_t slot)
{
    if (segmentCount < 1 || startSegment < 1 || startSegment > segmentCount) return 0;
    const int32_t behind = 1 + static_cast<int32_t>(slot / 2u);
    int32_t id = startSegment - behind;
    while (id < 1) id += segmentCount;
    return id;
}

// Even slots on guide 0, odd slots on guide 2. One definition for both modes.
constexpr int32_t GuideLine(size_t slot) { return AutoLapRailGrid::GuideLine(slot); }

// Hold the field during the start lights and after the clock stops.
// The out lap is already moving traffic in the time-attack session.
inline bool NpcsMayAdvance(TimeAttack::Phase phase)
{
    return phase == TimeAttack::Phase::OutLap || phase == TimeAttack::Phase::Running;
}

// After the lights, cars ahead of a neighbor closer than this many segments
// run above the section table until that gap opens. The start grid itself
// stays the paired rows from GridSegment.
constexpr int32_t kMinSegmentGap = 6;
constexpr int16_t kSpreadKmh = 24;
constexpr int16_t kMaxKmh = 335;

inline int16_t ClampKmh(int32_t kmh)
{
    if (kmh < 0) return 0;
    if (kmh > kMaxKmh) return kMaxKmh;
    return static_cast<int16_t>(kmh);
}

// Distance from `from` forward to `to`, wrapping at segmentCount.
// Zero means the same segment. Invalid ids return 0.
inline int32_t ForwardGap(int32_t from, int32_t to, int32_t segmentCount)
{
    if (segmentCount < 1 || from < 1 || to < 1 || from > segmentCount || to > segmentCount)
        return 0;
    return (to - from + segmentCount) % segmentCount;
}

struct SpreadCar
{
    uint8_t slot = 0;
    int32_t segment = 0;
    int16_t desiredKmh = 0;
    bool active = false;
};

// Limits parallel to `cars`. Inactive cars keep their clamped section speed
// and stay out of the order. The tail is the active car with the largest
// gap back to its nearest neighbor; it keeps the section speed. Walking
// forward, a car closer than kMinSegmentGap gets max(section, car-behind +
// kSpreadKmh), capped at kMaxKmh. On one segment the lower slot is ahead.
inline void SpreadLimits(const SpreadCar* cars, size_t count, int32_t segmentCount,
                         int16_t* limits)
{
    if (cars == nullptr || limits == nullptr) return;
    for (size_t i = 0u; i < count; ++i)
        limits[i] = ClampKmh(cars[i].desiredKmh);
    if (segmentCount < 1 || count == 0u) return;

    size_t active[kNpcCount];
    size_t activeCount = 0u;
    for (size_t i = 0u; i < count && activeCount < kNpcCount; ++i)
    {
        if (!cars[i].active || cars[i].segment < 1 || cars[i].segment > segmentCount) continue;
        active[activeCount++] = i;
    }
    if (activeCount == 0u) return;

    auto behindGap = [&](size_t ahead, size_t other) -> int32_t {
        const SpreadCar& a = cars[ahead];
        const SpreadCar& b = cars[other];
        if (a.segment == b.segment) return b.slot > a.slot ? 0 : -1;
        const int32_t gap = ForwardGap(b.segment, a.segment, segmentCount);
        return gap > 0 ? gap : -1;
    };
    auto aheadGap = [&](size_t from, size_t to) -> int32_t {
        const SpreadCar& a = cars[from];
        const SpreadCar& b = cars[to];
        if (a.segment == b.segment) return b.slot < a.slot ? 0 : -1;
        const int32_t gap = ForwardGap(a.segment, b.segment, segmentCount);
        return gap > 0 ? gap : -1;
    };

    size_t tailPos = 0u;
    int32_t tailHole = -1;
    for (size_t k = 0u; k < activeCount; ++k)
    {
        int32_t nearest = segmentCount;
        int16_t nearestSlot = -1;
        bool any = false;
        for (size_t j = 0u; j < activeCount; ++j)
        {
            if (j == k) continue;
            const int32_t gap = behindGap(active[k], active[j]);
            if (gap < 0) continue;
            const int16_t slot = static_cast<int16_t>(cars[active[j]].slot);
            if (!any || gap < nearest || (gap == nearest && slot > nearestSlot))
            {
                any = true;
                nearest = gap;
                nearestSlot = slot;
            }
        }
        if (!any) nearest = segmentCount;
        const int16_t slot = static_cast<int16_t>(cars[active[k]].slot);
        if (nearest > tailHole ||
            (nearest == tailHole && slot > static_cast<int16_t>(cars[active[tailPos]].slot)))
        {
            tailHole = nearest;
            tailPos = k;
        }
    }

    bool used[kNpcCount] = {};
    size_t current = tailPos;
    used[current] = true;
    limits[active[current]] = ClampKmh(cars[active[current]].desiredKmh);
    for (size_t step = 1u; step < activeCount; ++step)
    {
        int32_t bestGap = segmentCount + 1;
        int16_t bestSlot = -1;
        size_t bestPos = activeCount;
        for (size_t j = 0u; j < activeCount; ++j)
        {
            if (used[j]) continue;
            const int32_t gap = aheadGap(active[current], active[j]);
            if (gap < 0) continue;
            const int16_t slot = static_cast<int16_t>(cars[active[j]].slot);
            if (bestPos == activeCount || gap < bestGap || (gap == bestGap && slot > bestSlot))
            {
                bestGap = gap;
                bestSlot = slot;
                bestPos = j;
            }
        }
        if (bestPos == activeCount) break;
        used[bestPos] = true;
        const int16_t desired = ClampKmh(cars[active[bestPos]].desiredKmh);
        if (bestGap >= kMinSegmentGap)
            limits[active[bestPos]] = desired;
        else
        {
            const int32_t pulled = static_cast<int32_t>(limits[active[current]]) + kSpreadKmh;
            limits[active[bestPos]] = ClampKmh(pulled > desired ? pulled : desired);
        }
        current = bestPos;
    }
}
} // namespace FastRacePolicy

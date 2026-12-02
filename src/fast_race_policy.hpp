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
} // namespace FastRacePolicy

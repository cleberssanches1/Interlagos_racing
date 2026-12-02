#include <cassert>

#include "auto_lap_rail_grid.hpp"
#include "fast_race_policy.hpp"

int main()
{
    using FastRacePolicy::GridSegment;
    using FastRacePolicy::GuideLine;
    using FastRacePolicy::NpcsMayAdvance;

    assert(FastRacePolicy::kNpcCount == 19u);
    assert(FastRacePolicy::kNpcCount == AutoLapRailGrid::kNpcCount);
    assert(FastRacePolicy::UsesPlayerPhysics());
    assert(!FastRacePolicy::NpcUsesCarPhysics());

    assert(GridSegment(13, 290, 0u) == 12);
    assert(GridSegment(13, 290, 1u) == 12);
    assert(GridSegment(13, 290, 2u) == 11);
    assert(GridSegment(13, 290, 3u) == 11);
    assert(GridSegment(13, 290, 18u) == 3);
    assert(GridSegment(2, 290, 2u) == 290);
    assert(GridSegment(1, 290, 0u) == 290);
    assert(GridSegment(1, 5, 18u) >= 1 && GridSegment(1, 5, 18u) <= 5);
    assert(GridSegment(0, 290, 0u) == 0);
    assert(GridSegment(13, 0, 0u) == 0);
    assert(GridSegment(300, 290, 0u) == 0);

    for (size_t slot = 0u; slot < FastRacePolicy::kNpcCount; ++slot)
    {
        assert(GuideLine(slot) == AutoLapRailGrid::GuideLine(slot));
        assert(GuideLine(slot) == 0 || GuideLine(slot) == 2);
        const int32_t segment = GridSegment(13, 290, slot);
        assert(segment >= 1 && segment < 13);
    }

    assert(!NpcsMayAdvance(TimeAttack::Phase::Countdown));
    assert(NpcsMayAdvance(TimeAttack::Phase::OutLap));
    assert(NpcsMayAdvance(TimeAttack::Phase::Running));
    assert(!NpcsMayAdvance(TimeAttack::Phase::Finished));
    return 0;
}

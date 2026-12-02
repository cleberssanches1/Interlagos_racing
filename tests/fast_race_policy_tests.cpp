#include <cassert>

#include "auto_lap_rail_grid.hpp"
#include "fast_race_npc_pose.hpp"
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

    assert(FastRaceNpcPose::kCount == FastRacePolicy::kNpcCount);
    assert(!FastRaceNpcPose::ShouldApply(0u, 0u));
    assert(FastRaceNpcPose::ShouldApply(0u, 1u));
    assert(!FastRaceNpcPose::ShouldApply(1u, 1u));
    assert(FastRaceNpcPose::ShouldApply(1u, 2u));
    assert(!FastRaceNpcPose::ShouldApply(2u, 0u));

    assert(FastRacePolicy::kMinSegmentGap == 6);
    assert(FastRacePolicy::kSpreadKmh == 24);
    assert(FastRacePolicy::ForwardGap(12, 12, 290) == 0);
    assert(FastRacePolicy::ForwardGap(289, 2, 290) == 3);
    assert(FastRacePolicy::ForwardGap(0, 2, 290) == 0);

    FastRacePolicy::SpreadCar grid[FastRacePolicy::kNpcCount]{};
    int16_t limits[FastRacePolicy::kNpcCount]{};
    for (size_t slot = 0u; slot < FastRacePolicy::kNpcCount; ++slot)
    {
        grid[slot].slot = static_cast<uint8_t>(slot);
        grid[slot].segment = GridSegment(13, 290, slot);
        grid[slot].desiredKmh = 80;
        grid[slot].active = true;
    }
    FastRacePolicy::SpreadLimits(grid, FastRacePolicy::kNpcCount, 290, limits);
    assert(limits[18] == 80);
    assert(limits[17] == 104);
    assert(limits[0] == 335);
    assert(limits[1] == 335);
    for (size_t slot = 0u; slot < FastRacePolicy::kNpcCount; ++slot)
        assert(limits[slot] <= 335);

    FastRacePolicy::SpreadCar chain[4]{};
    int16_t chainLimits[4]{};
    const int32_t chainSeg[4] = {12, 11, 11, 10};
    for (uint8_t slot = 0u; slot < 4u; ++slot)
    {
        chain[slot].slot = slot;
        chain[slot].segment = chainSeg[slot];
        chain[slot].desiredKmh = 100;
        chain[slot].active = true;
    }
    FastRacePolicy::SpreadLimits(chain, 4u, 290, chainLimits);
    assert(chainLimits[3] == 100);
    assert(chainLimits[2] == 124);
    assert(chainLimits[1] == 148);
    assert(chainLimits[0] == 172);
    assert(chainLimits[0] > chainLimits[1]);
    assert(chainLimits[1] > chainLimits[2]);
    assert(chainLimits[1] > chainLimits[3]);

    FastRacePolicy::SpreadCar spaced[2]{};
    int16_t spacedLimits[2]{};
    spaced[0] = {0u, 16, 110, true};
    spaced[1] = {1u, 10, 90, true};
    FastRacePolicy::SpreadLimits(spaced, 2u, 290, spacedLimits);
    assert(spacedLimits[0] == 110);
    assert(spacedLimits[1] == 90);
    spaced[0].segment = 20;
    FastRacePolicy::SpreadLimits(spaced, 2u, 290, spacedLimits);
    assert(spacedLimits[0] == 110);
    assert(spacedLimits[1] == 90);

    FastRacePolicy::SpreadCar middle[3]{};
    int16_t middleLimits[3]{};
    middle[0] = {0u, 12, 50, true};
    middle[1] = {1u, 6, 50, true};
    middle[2] = {2u, 1, 50, true};
    FastRacePolicy::SpreadLimits(middle, 3u, 290, middleLimits);
    assert(middleLimits[2] == 50);
    assert(middleLimits[1] == 74);
    assert(middleLimits[0] == 50);

    FastRacePolicy::SpreadCar wrapped[2]{};
    int16_t wrappedLimits[2]{};
    wrapped[0] = {0u, 2, 80, true};
    wrapped[1] = {9u, 289, 80, true};
    FastRacePolicy::SpreadLimits(wrapped, 2u, 290, wrappedLimits);
    assert(wrappedLimits[1] == 80);
    assert(wrappedLimits[0] == 104);

    FastRacePolicy::SpreadCar capped[15]{};
    int16_t cappedLimits[15]{};
    for (uint8_t slot = 0u; slot < 15u; ++slot)
    {
        capped[slot].slot = slot;
        capped[slot].segment = 15 - static_cast<int32_t>(slot);
        capped[slot].desiredKmh = 300;
        capped[slot].active = true;
    }
    FastRacePolicy::SpreadLimits(capped, 15u, 290, cappedLimits);
    assert(cappedLimits[14] == 300);
    assert(cappedLimits[0] == 335);
    for (uint8_t slot = 0u; slot < 15u; ++slot)
        assert(cappedLimits[slot] <= 335);

    return 0;
}

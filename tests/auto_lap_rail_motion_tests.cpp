#include <cassert>
#include <cmath>
#include <cstdint>
#include <vector>

#include "auto_lap_rail_motion.hpp"
#include "auto_lap_speed_policy.hpp"

struct Fixed
{
    int32_t value;
    int32_t RawValue() const { return value; }
};
struct Point { Fixed X, Y, Z; };
struct Route
{
    std::vector<Point> centers;
    std::vector<int16_t> yawDeg;
    std::vector<int16_t> ids;
};

static int32_t BearingToNext(const Route& route,
                             const AutoLapRailMotion::State& state,
                             const AutoLapRailMotion::Pose& pose)
{
    constexpr double pi = 3.14159265358979323846;
    const size_t next = (static_cast<size_t>(state.index) + 1u) % route.centers.size();
    const double dx = route.centers[next].X.RawValue() - pose.xRaw;
    const double dz = route.centers[next].Z.RawValue() - pose.zRaw;
    return AutoLapRailMotion::NormalizeYaw(static_cast<int32_t>(
        std::lround(std::atan2(dx, -dz) * 180.0 / pi)));
}

int main()
{
    constexpr int32_t unit = 1 << 16;
    // First-quadrant magnitude 45 degrees; all four signs and axes.
    assert(AutoLapRailMotion::BearingTurnFromMagnitude(0x2000, 1, -1) == 0x2000);
    assert(AutoLapRailMotion::BearingTurnFromMagnitude(0x2000, 1, 1) == 0x6000);
    assert(AutoLapRailMotion::BearingTurnFromMagnitude(0x2000, -1, 1) == 0xA000);
    assert(AutoLapRailMotion::BearingTurnFromMagnitude(0x2000, -1, -1) == 0xE000);
    assert(AutoLapRailMotion::BearingTurnFromMagnitude(0x4000, 1, 0) == 0x4000);
    assert(AutoLapRailMotion::BearingTurnFromMagnitude(0x4000, -1, 0) == 0xC000);
    assert(AutoLapRailMotion::BearingTurnFromMagnitude(0, 0, 1) == 0x8000);
    int headingCalls = 0;
    const auto heading = [&headingCalls](int32_t dx, int32_t dz, int32_t fallback) {
        ++headingCalls;
        if (dx == 0 && dz == 0) return fallback;
        constexpr double pi = 3.14159265358979323846;
        return AutoLapRailMotion::NormalizeYaw(static_cast<int32_t>(
            std::lround(std::atan2(static_cast<double>(dx),
                                   static_cast<double>(-dz)) * 180.0 / pi)));
    };
    const Route route{{{Fixed{0}, Fixed{0}, Fixed{0}},
                       {Fixed{100 * unit}, Fixed{20 * unit}, Fixed{0}},
                       {Fixed{100 * unit}, Fixed{20 * unit}, Fixed{1000 * unit}},
                       {Fixed{0}, Fixed{0}, Fixed{1000 * unit}}},
                      {90, 180, 270, 0}, {13, 14, 15, 16}};
    AutoLapRailMotion::State state{};
    AutoLapRailMotion::Pose pose{};

    // The car remains on the exact PATH span and faces its next vertex.
    state.distanceRaw = 50 * unit;
    assert(AutoLapRailMotion::Sample(route, state, -unit, pose));
    assert(pose.xRaw == 50 * unit && pose.yRaw == 9 * unit && pose.zRaw == 0);
    assert(pose.yawDeg == 90 && pose.segmentId == 13);
    assert(BearingToNext(route, state, pose) == pose.yawDeg);
    state.distanceRaw = 95 * unit;
    assert(AutoLapRailMotion::Sample(route, state, 0, pose));
    assert(BearingToNext(route, state, pose) == 90);

    // Crossing a vertex turns toward its new chord in bounded steps.
    state.speedKmh = 50;
    assert(AutoLapRailMotion::Step(route, state, 60, 0, pose, heading));
    assert(state.index == 1 && state.speedKmh == 54 && pose.segmentId == 14);
    assert(pose.yawDeg == 93 && pose.yawStepDeg == 3);
    assert(BearingToNext(route, state, pose) == 180);
    assert(pose.steering == 0);
    const int callsAtStartOfSpan = headingCalls;
    for (int frame = 0; frame < 30; ++frame)
    {
        assert(AutoLapRailMotion::Step(route, state, 60, 0, pose, heading));
        assert(state.index == 1);
        assert(pose.yawDeg == (frame < 29 ? 96 + frame * 3 : 180));
        assert(pose.yawStepDeg >= 0 && pose.yawStepDeg <= 3 && pose.steering == 0);
    }
    assert(headingCalls == callsAtStartOfSpan);

    // On the current chord the nose stays on the next vertex and the wheels
    // return to center instead of aiming at the vertex after it.
    state = {};
    state.distanceRaw = 70 * unit;
    state.speedKmh = 50;
    state.steering = 24;
    assert(AutoLapRailMotion::Step(route, state, 60, 0, pose, heading));
    assert(state.index == 0 && pose.yawDeg == 90 && pose.steering == 16);
    assert(BearingToNext(route, state, pose) == pose.yawDeg);
    const Route leftTurn{{route.centers[0], route.centers[1],
                          {Fixed{100 * unit}, Fixed{20 * unit}, Fixed{-1000 * unit}},
                          {Fixed{0}, Fixed{0}, Fixed{-1000 * unit}}},
                         {90, 0, 270, 180}, route.ids};
    state = {};
    state.distanceRaw = 95 * unit;
    state.speedKmh = 50;
    assert(AutoLapRailMotion::Step(leftTurn, state, 60, 0, pose, heading));
    assert(state.index == 1 && pose.yawDeg == 87 && pose.yawStepDeg == -3);
    assert(pose.steering == 0);
    assert(BearingToNext(leftTurn, state, pose) == 0);

    // Both sides of 0/360 and the last-to-first route transition.
    assert(AutoLapRailMotion::ApproachYaw(350, 10, 6) == 356);
    assert(AutoLapRailMotion::ApproachYaw(359, 1, 6) == 1);
    assert(AutoLapRailMotion::ApproachYaw(10, 350, 6) == 4);
    assert(AutoLapRailMotion::ApproachYaw(359, 1, 3) == 1);
    assert(AutoLapRailMotion::ApproachYaw(1, 359, 3) == 359);
    assert(AutoLapRailMotion::ApproachYaw(40, 50, 3) == 43);
    state = {};
    state.index = 3;
    state.distanceRaw = 995 * unit;
    state.speedKmh = 50;
    assert(AutoLapRailMotion::Step(route, state, 60, 0, pose, heading));
    assert(state.index == 0 && state.laps == 1);
    assert(pose.yawDeg == 3 && pose.yawStepDeg == 3);
    assert(BearingToNext(route, state, pose) == 90);

    const Route withDuplicate{
        {route.centers[0], route.centers[1], route.centers[1], route.centers[2]},
        {90, 90, 180, 315}, {13, 14, 14, 15}};
    state = {};
    state.index = 1;
    assert(!AutoLapRailMotion::Sample(withDuplicate, state, 0, pose));
    assert(AutoLapRailMotion::Step(withDuplicate, state, 0, 0, pose, heading));
    assert(state.index == 2 && pose.yawDeg == 180);
    AutoLapRailMotion::State independent{};
    assert(AutoLapRailMotion::Step(route, independent, 60, 0, pose, heading));
    assert(independent.index == 0 && state.index == 2);

    // A stale or damaged cached yaw cannot turn the body away from the
    // active chord. This also covers a 16.16 position next to the vertex.
    Route staleYaw = route;
    staleYaw.yawDeg[0] = 270;
    state = {};
    state.distanceRaw = 50 * unit;
    assert(AutoLapRailMotion::Step(staleYaw, state, 0, 0, pose, heading));
    assert(pose.yawDeg == 90 && pose.yawStepDeg == 0);
    state.distanceRaw = 100 * unit - 1;
    assert(AutoLapRailMotion::Step(staleYaw, state, 0, 0, pose, heading));
    assert(pose.yawDeg == 90 && BearingToNext(staleYaw, state, pose) == 90);

    Route speedRoute{};
    for (int i = 0; i < 20; ++i)
    {
        speedRoute.centers.push_back({Fixed{0}, Fixed{0}, Fixed{-i * 500 * unit}});
        speedRoute.yawDeg.push_back(0);
        speedRoute.ids.push_back(281);
    }
    speedRoute.yawDeg[8] = 90;
    const int16_t physicalCorner = AutoLapSpeedPolicy::RouteSpeed(
        speedRoute, 7, 0, -3500 * unit);
    const int16_t railCorner = AutoLapSpeedPolicy::RouteSpeed(
        speedRoute, 7, 0, -3500 * unit, nullptr, true);
    assert(railCorner < physicalCorner && railCorner >= 52);
    Route invalid = route;
    invalid.ids.clear();
    assert(!AutoLapRailMotion::Sample(invalid, state, 0, pose));
    return 0;
}

#include <cassert>
#include <vector>
#include "auto_lap_rail_grid.hpp"
struct Fixed { int32_t value; int32_t RawValue() const { return value; } };
struct Point { Fixed X, Y, Z; };
struct Route { std::vector<Point> centers; std::vector<int16_t> ids; };
struct MovementRoute { std::vector<Point> centers; std::vector<int16_t> ids, yawDeg; };
int main()
{
    using namespace AutoLapRailGrid;
    static_assert(kConfiguredNpcCount == AUTO_LAP_RAIL_NPC_COUNT);
    static_assert(kConfiguredNpcCount <= kNpcCount);
    for (size_t i = 0; i < kNpcCount; ++i)
    {
        assert(Segment(i) == 3 + static_cast<int32_t>(i / 2));
        assert(GuideLine(i) == ((i % 2) ? 2 : 0));
    }
    constexpr int32_t u = 1 << 16;
    Route route{{{{0},{0},{0}}, {{100*u},{0},{0}}, {{200*u},{0},{0}}}, {2,4,7}};
    AutoLapRailMotion::State s{};
    assert(FindStart(route, 4, 290, s) && s.index == 1 && s.distanceRaw == 0);
    assert(FindStart(route, 3, 290, s) && s.index == 0 && s.distanceRaw == 50*u);
    assert(FindStart(route, 5, 290, s) && s.index == 1 && s.distanceRaw == (100*u)/3);
    assert(!FindStart(route, 12, 290, s));
    Route wrap{{{{0},{0},{0}},{{100*u},{0},{0}},{{200*u},{0},{0}}},{289,2,10}};
    assert(FindStart(wrap, 1, 290, s) && s.index == 0 && s.distanceRaw == (200*u)/3);
    MovementRoute movement{{{{0},{0},{0}},{{1000*u},{0},{0}},{{2000*u},{0},{0}}},
                           {3,4,5}, {90,90,270}};
    AutoLapRailMotion::State first{}, second{};
    AutoLapRailMotion::Pose poseA{}, poseB{};
    assert(FindStart(movement, 3, 290, first));
    assert(FindStart(movement, 4, 290, second));
    const auto bearing = [](int32_t dx, int32_t, int32_t) { return dx > 0 ? 90 : 270; };
    for (int i = 0; i < 10; ++i)
    {
        assert(AutoLapRailMotion::Step(movement, first, 80, 0, poseA, bearing));
        assert(AutoLapRailMotion::Step(movement, second, 20, 0, poseB, bearing));
    }
    assert(first.speedKmh != second.speedKmh && poseA.xRaw < poseB.xRaw);
}

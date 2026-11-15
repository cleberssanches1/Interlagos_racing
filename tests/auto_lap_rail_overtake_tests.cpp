#include <cassert>
#include <vector>
#include "auto_lap_rail_overtake.hpp"

struct Fixed { int32_t value; int32_t RawValue() const { return value; } };
struct Point { Fixed X, Y, Z; };
struct Route { std::vector<Point> centers; };

int main()
{
    using namespace AutoLapRailOvertake;
    constexpr int32_t u = 1 << 16;
    Route a{{{{0}, {0}, {0}}, {{100*u}, {0}, {0}}}};
    Route b{{{{0}, {0}, {20*u}}, {{200*u}, {0}, {20*u}}}};
    AutoLapRailMotion::State source{}, target{};
    source.distanceRaw = 25*u;
    assert(Remap(a, b, source, target));
    assert(target.distanceRaw == 50*u && target.index == 0u);
    source.index = 1u; source.distanceRaw = 50*u;
    assert(Remap(a, b, source, target));
    assert(target.distanceRaw == 100*u && target.index == 1u);
    source.distanceRaw = -1;
    assert(!Remap(a, b, source, target));
    assert(Mix(10*u, 34*u, 0u) == 10*u);
    assert(Mix(10*u, 34*u, 12u) == 22*u);
    assert(Mix(10*u, 34*u, kFrames) == 34*u);
    AutoLapRailTraffic::Car area{}, other{};
    area.forwardZ = -u;
    other.z = -100*u;
    assert(Occupied(area, other));
    other.x = 56*u;
    assert(!Occupied(area, other));
    other.x = 0; other.z = 181*u;
    assert(!Occupied(area, other));
    other.z = 0; other.y = 33*u;
    assert(!Occupied(area, other));
}

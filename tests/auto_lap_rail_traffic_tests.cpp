#include <cassert>
#include "auto_lap_rail_traffic.hpp"
int main()
{
    constexpr int32_t u = 1 << 16;
    using namespace AutoLapRailTraffic;
    Car ego{}, other{};
    ego.forwardZ = -u;
    other.z = -100*u;
    other.speed = 60;
    assert(FollowLimit(ego, other, 120) == 50);
    other.z = 100*u;
    assert(FollowLimit(ego, other, 120) == 120);
    other.z = -100*u; other.x = 80*u;
    assert(FollowLimit(ego, other, 120) == 120);
    other.x = 0; other.y = 40*u;
    assert(FollowLimit(ego, other, 120) == 120);
    other.y = 0; other.speed = 120;
    assert(FollowLimit(ego, other, 120) == 120);
    other.speed = 60; other.z = -180*u;
    assert(FollowLimit(ego, other, 120) > 60);
}

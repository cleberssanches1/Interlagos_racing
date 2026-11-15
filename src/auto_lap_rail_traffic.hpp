#pragma once
#include <cstdint>
namespace AutoLapRailTraffic
{
struct Car
{
    int32_t x = 0, y = 0, z = 0;
    int32_t forwardX = 0, forwardZ = -(1 << 16);
    int16_t speed = 0;
};

// Conservative same-corridor following limit. Inputs are world 16.16.
// The caller may apply a validated lane change instead in a future stage.
inline int16_t FollowLimit(const Car& ego, const Car& other, int16_t desired)
{
    constexpr int64_t unit = 1LL << 16;
    const int64_t dx = static_cast<int64_t>(other.x) - ego.x;
    const int64_t dz = static_cast<int64_t>(other.z) - ego.z;
    const int64_t dy = static_cast<int64_t>(other.y) - ego.y;
    if (dx <= -300*unit || dx >= 300*unit || dz <= -300*unit || dz >= 300*unit ||
        dy <= -32*unit || dy >= 32*unit || other.speed + 5 >= desired) return desired;
    const int64_t ahead = (dx * ego.forwardX + dz * ego.forwardZ) >> 16;
    const int64_t side = (-dx * ego.forwardZ + dz * ego.forwardX) >> 16;
    if (ahead <= 0 || ahead >= 240*unit || side <= -60*unit || side >= 60*unit) return desired;
    int32_t limit = other.speed;
    if (ahead < 110*unit) limit -= 10;
    else limit += static_cast<int32_t>((ahead / unit - 110) / 4);
    if (limit < 0) limit = 0;
    return static_cast<int16_t>(limit < desired ? limit : desired);
}
}

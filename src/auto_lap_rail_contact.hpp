#pragma once
#include <cstdint>
#include "auto_lap_car_contact_policy.hpp"

namespace AutoLapRailContact
{
struct Vehicle
{
    int32_t offsetX = 0, offsetZ = 0;
    int32_t velocityX = 0, velocityZ = 0;
};
inline int32_t Clamp(int64_t v, int32_t limit)
{
    return static_cast<int32_t>(v < -static_cast<int64_t>(limit) ? -limit :
        (v > limit ? limit : v));
}
inline void Advance(Vehicle& v)
{
    constexpr int32_t limit = 96 << 16;
    v.offsetX = Clamp(static_cast<int64_t>(v.offsetX) + v.velocityX, limit);
    v.offsetZ = Clamp(static_cast<int64_t>(v.offsetZ) + v.velocityZ, limit);
    v.velocityX = static_cast<int32_t>((static_cast<int64_t>(v.velocityX) * 3) / 4);
    v.velocityZ = static_cast<int32_t>((static_cast<int64_t>(v.velocityZ) * 3) / 4);
    // Slowly recover the assigned line while preserving a visible push.
    v.offsetX = static_cast<int32_t>((static_cast<int64_t>(v.offsetX) * 31) / 32);
    v.offsetZ = static_cast<int32_t>((static_cast<int64_t>(v.offsetZ) * 31) / 32);
}
inline void Push(Vehicle& v, int32_t px, int32_t pz, int32_t kx, int32_t kz)
{
    constexpr int32_t limit = 96 << 16;
    constexpr int32_t maxVelocity = 6 << 16;
    v.offsetX = Clamp(static_cast<int64_t>(v.offsetX) + px, limit);
    v.offsetZ = Clamp(static_cast<int64_t>(v.offsetZ) + pz, limit);
    v.velocityX = Clamp(static_cast<int64_t>(v.velocityX) + kx, maxVelocity);
    v.velocityZ = Clamp(static_cast<int64_t>(v.velocityZ) + kz, maxVelocity);
}
}

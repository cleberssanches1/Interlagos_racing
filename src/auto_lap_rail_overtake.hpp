#pragma once
#include <cstdint>
#include "auto_lap_rail_motion.hpp"
#include "auto_lap_rail_traffic.hpp"

namespace AutoLapRailOvertake
{
constexpr uint8_t kFrames = 24u;
struct Lane
{
    uint8_t line = 0u;
    uint8_t progress = 0u;
    uint8_t cooldown = 0u;
    bool changing = false;
};

// Keep the fractional position along the corresponding PATH span.
template <typename Route>
inline bool Remap(const Route& from, const Route& to,
                  const AutoLapRailMotion::State& source,
                  AutoLapRailMotion::State& target)
{
    const size_t n = from.centers.size();
    if (n < 2u || n != to.centers.size() || source.index >= n) return false;
    const size_t next = (source.index + 1u) % n;
    const int32_t a = AutoLapRailMotion::SpanXZ(from, source.index, next);
    const int32_t b = AutoLapRailMotion::SpanXZ(to, source.index, next);
    if (a <= 0 || b <= 0 || source.distanceRaw < 0 || source.distanceRaw > a) return false;
    target = source;
    target.distanceRaw = static_cast<int32_t>(static_cast<int64_t>(source.distanceRaw) * b / a);
    return true;
}

inline int32_t Mix(int32_t a, int32_t b, uint8_t progress)
{
    return static_cast<int32_t>(static_cast<int64_t>(a) +
        (static_cast<int64_t>(b) - a) * progress / kFrames);
}

// Oriented clearance rectangle around the destination, including both ends.
inline bool Occupied(const AutoLapRailTraffic::Car& target,
                     const AutoLapRailTraffic::Car& other)
{
    const int64_t dx = static_cast<int64_t>(other.x) - target.x;
    const int64_t dy = static_cast<int64_t>(other.y) - target.y;
    const int64_t dz = static_cast<int64_t>(other.z) - target.z;
    constexpr int64_t u = 1LL << 16;
    if (dy <= -32*u || dy >= 32*u || dx <= -300*u || dx >= 300*u ||
        dz <= -300*u || dz >= 300*u) return false;
    const int64_t forward = (dx * target.forwardX + dz * target.forwardZ) >> 16;
    const int64_t side = (-dx * target.forwardZ + dz * target.forwardX) >> 16;
    return forward > -180*u && forward < 240*u && side > -55*u && side < 55*u;
}
}

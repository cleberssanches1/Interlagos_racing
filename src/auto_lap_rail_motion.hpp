#pragma once

#include <cstddef>
#include <cstdint>

// Fixed-point PATH motion. The route owns its points; each car owns only State.
// PATH coordinates and distanceRaw use 16.16 world units.
namespace AutoLapRailMotion
{
struct State
{
    uint16_t index = 0u;
    int32_t distanceRaw = 0;
    int16_t speedKmh = 0;
    uint16_t laps = 0u;
    uint16_t headingIndex = 0u;
    int16_t lastYawDeg = 0;
    int16_t targetYawDeg = 0;
    int16_t steering = 0;
    bool headingValid = false;
};

struct Pose
{
    int32_t xRaw = 0;
    int32_t yRaw = 0;
    int32_t zRaw = 0;
    int16_t yawDeg = 0;
    int16_t segmentId = -1;
    int16_t steering = 0;
    int16_t yawStepDeg = 0;
    int16_t turnDeg = 0;
    int32_t tangentXRaw = 0;
    int32_t tangentZRaw = 0;
};

inline int32_t Abs(int32_t v) { return v < 0 ? -v : v; }
inline int32_t Clamp(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}
inline int32_t NormalizeYaw(int32_t yaw)
{
    yaw %= 360;
    return yaw < 0 ? yaw + 360 : yaw;
}
// Convert a first-quadrant bearing to the game's 0=-Z, 90=+X convention.
// The magnitude angle is computed with nonnegative operands on the SH-2.
inline uint16_t BearingTurnFromMagnitude(uint16_t magnitude, int32_t dx, int32_t dz)
{
    const uint32_t half = 0x8000u;
    uint32_t result = magnitude;
    if (dz > 0) result = dx >= 0 ? half - magnitude : half + magnitude;
    else if (dx < 0) result = 0x10000u - magnitude;
    return static_cast<uint16_t>(result);
}
inline int32_t ShortestYawDelta(int32_t from, int32_t to)
{
    return ((to - from + 540) % 360) - 180;
}
// A new waypoint may change the target heading abruptly. Move toward that
// heading on the shortest arc, but never cross it within one frame.
inline int32_t ApproachYaw(int32_t current, int32_t target, int32_t maxStepDeg)
{
    const int32_t delta = ShortestYawDelta(current, target);
    return NormalizeYaw(current + Clamp(delta, -maxStepDeg, maxStepDeg));
}

template <typename Route>
inline int32_t SpanXZ(const Route& route, size_t from, size_t to)
{
    const int32_t dx = route.centers[to].X.RawValue() -
                       route.centers[from].X.RawValue();
    const int32_t dz = route.centers[to].Z.RawValue() -
                       route.centers[from].Z.RawValue();
    return Abs(dx) > Abs(dz) ? Abs(dx) : Abs(dz);
}

// A future PATH may contain repeated points. Advance the active segment
// before sampling it; a zero XZ vector has no forward direction.
template <typename Route>
inline bool SkipZeroLengthSegments(const Route& route, State& state)
{
    const size_t count = route.centers.size();
    if (count < 2u || count > 65535u) return false;
    for (uint8_t guard = 0u; guard <= 8u; ++guard)
    {
        const size_t current = static_cast<size_t>(state.index) % count;
        const size_t next = (current + 1u) % count;
        const int32_t dx = route.centers[next].X.RawValue() -
                           route.centers[current].X.RawValue();
        const int32_t dz = route.centers[next].Z.RawValue() -
                           route.centers[current].Z.RawValue();
        if (dx != 0 || dz != 0) return true;
        if (guard == 8u) return false;
        state.index = static_cast<uint16_t>(next);
        if (next == 0u && state.laps < 65535u) ++state.laps;
    }
    return false;
}

template <typename Route>
inline bool Sample(const Route& route, const State& state,
                   int32_t rideHeightRaw, Pose& out)
{
    const size_t count = route.centers.size();
    if (count < 2u || route.yawDeg.size() != count ||
        route.ids.size() != count) return false;
    const size_t current = static_cast<size_t>(state.index) % count;
    const size_t next = (current + 1u) % count;
    const auto& a = route.centers[current];
    const auto& b = route.centers[next];
    const int32_t dx = b.X.RawValue() - a.X.RawValue();
    const int32_t dy = b.Y.RawValue() - a.Y.RawValue();
    const int32_t dz = b.Z.RawValue() - a.Z.RawValue();
    const int32_t span = Abs(dx) > Abs(dz) ? Abs(dx) : Abs(dz);
    if (span == 0) return false;
    const int32_t distance = state.distanceRaw < 0 ? 0 :
        (state.distanceRaw > span ? span : state.distanceRaw);
    const int32_t tRaw = static_cast<int32_t>(
        (static_cast<int64_t>(distance) << 16) / span);
    out.xRaw = a.X.RawValue() + static_cast<int32_t>(
        (static_cast<int64_t>(dx) * tRaw) >> 16);
    out.yRaw = a.Y.RawValue() + static_cast<int32_t>(
        (static_cast<int64_t>(dy) * tRaw) >> 16) + rideHeightRaw;
    out.zRaw = a.Z.RawValue() + static_cast<int32_t>(
        (static_cast<int64_t>(dz) * tRaw) >> 16);
    // The next vertex is the only body heading target on this PATH span.
    // Rounding the corner early pointed the nose past that vertex.
    out.yawDeg = static_cast<int16_t>(NormalizeYaw(route.yawDeg[current]));
    out.tangentXRaw = dx;
    out.tangentZRaw = dz;
    out.turnDeg = 0;
    out.segmentId = route.ids[current];
    out.steering = 0;
    out.yawStepDeg = 0;
    return out.segmentId > 0;
}

template <typename Route, typename Bearing>
inline bool Step(const Route& route, State& state, int16_t targetKmh,
                 int32_t rideHeightRaw, Pose& out, Bearing bearing)
{
    const size_t count = route.centers.size();
    if (count < 2u || count > 65535u) return false;
    if (!SkipZeroLengthSegments(route, state)) return false;
    if (!state.headingValid)
    {
        Pose before{};
        if (!Sample(route, state, rideHeightRaw, before)) return false;
        state.lastYawDeg = static_cast<int16_t>(NormalizeYaw(
            bearing(before.tangentXRaw, before.tangentZRaw, before.yawDeg)));
        state.targetYawDeg = state.lastYawDeg;
        state.headingIndex = state.index;
        state.headingValid = true;
    }
    if (targetKmh < 0) targetKmh = 0;
    if (targetKmh > 335) targetKmh = 335;
    if (state.speedKmh < targetKmh)
        state.speedKmh = static_cast<int16_t>(
            state.speedKmh + (targetKmh - state.speedKmh > 4 ? 4 : targetKmh - state.speedKmh));
    else if (state.speedKmh > targetKmh)
        state.speedKmh = static_cast<int16_t>(
            state.speedKmh - (state.speedKmh - targetKmh > 10 ? 10 : state.speedKmh - targetKmh));

    // PATH scale: 5.452 km/h per world-unit/frame at 30 Hz (measure_path_nya.py).
    state.distanceRaw += static_cast<int32_t>(
        (static_cast<int64_t>(state.speedKmh) * 65536 * 1000) / 5452);
    for (uint8_t guard = 0u; guard < 8u; ++guard)
    {
        const size_t current = static_cast<size_t>(state.index) % count;
        const size_t next = (current + 1u) % count;
        const int32_t dx = route.centers[next].X.RawValue() -
                           route.centers[current].X.RawValue();
        const int32_t dz = route.centers[next].Z.RawValue() -
                           route.centers[current].Z.RawValue();
        const int32_t span = Abs(dx) > Abs(dz) ? Abs(dx) : Abs(dz);
        if (span > state.distanceRaw) break;
        if (span > 0) state.distanceRaw -= span;
        state.index = static_cast<uint16_t>(next);
        if (next == 0u && state.laps < 65535u) ++state.laps;
    }
    if (!SkipZeroLengthSegments(route, state)) return false;
    if (!Sample(route, state, rideHeightRaw, out)) return false;
    // Keep position, body, and camera on the same active PATH chord. The
    // cached route yaw is useful for speed planning, but is not the final
    // authority for the render pose: derive it from this chord's XZ vector.
    // Use the full chord rather than (next vertex - interpolated position):
    // near a vertex, 16.16 rounding can reverse a tiny residual vector.
    // The route is immutable after loading, so one bearing calculation per
    // vertex is sufficient even when many cars share the same PATH.
    if (state.headingIndex != state.index)
        state.targetYawDeg = static_cast<int16_t>(NormalizeYaw(
            bearing(out.tangentXRaw, out.tangentZRaw, out.yawDeg)));
    state.headingIndex = state.index;
    // Rotate toward this car's active chord without crossing its target.
    constexpr int32_t kMaxYawStepDeg = 3;
    out.yawDeg = static_cast<int16_t>(ApproachYaw(
        state.lastYawDeg, state.targetYawDeg, kMaxYawStepDeg));
    out.yawStepDeg = static_cast<int16_t>(
        ShortestYawDelta(state.lastYawDeg, out.yawDeg));
    out.turnDeg = 0;
    state.steering = static_cast<int16_t>(state.steering +
        Clamp(0 - state.steering, -8, 8));
    out.steering = state.steering;
    state.lastYawDeg = out.yawDeg;
    return true;
}
} // namespace AutoLapRailMotion

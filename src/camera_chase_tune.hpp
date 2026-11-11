#pragma once

#include <cstdint>

// Integer chase-camera framing. Y is down: a larger eye Y is closer to the ground.
// Behind distance is stored as negative local Z.
namespace ChaseTune
{
struct Eye
{
    int32_t x = 0;
    int32_t y = 0;
    int32_t z = 0;
};

inline int32_t Clamp(int32_t value, int32_t lo, int32_t hi)
{
    if (value < lo) return lo;
    if (value > hi) return hi;
    return value;
}

inline Eye Place(int32_t lateral, int32_t liftedEyeY, int32_t localZ, int32_t heightUnits)
{
    Eye eye{};
    eye.x = Clamp(lateral, -80, 80);
    eye.y = Clamp(liftedEyeY + heightUnits, -120, 40);
    int32_t behind = (localZ < 0) ? -localZ : localZ;
    behind = Clamp(behind, 48, 400);
    eye.z = -behind;
    return eye;
}

// Shortest absolute yaw, 0..180.
inline int32_t AbsYawDeg(int32_t yawDeg)
{
    int32_t yaw = yawDeg % 360;
    if (yaw < 0) yaw += 360;
    if (yaw > 180) yaw = 360 - yaw;
    return yaw;
}

// Cosine of degrees, scaled by 100. Enough to drop the grade lift when the
// eye orbits off the car's heading.
inline int32_t CosX100(int32_t yawDeg)
{
    int32_t yaw = yawDeg % 360;
    if (yaw < 0) yaw += 360;
    if (yaw > 180) yaw = 360 - yaw;
    const bool negative = yaw > 90;
    if (negative) yaw = 180 - yaw;
    constexpr int32_t kCos[10] = {100, 98, 94, 87, 77, 64, 50, 34, 17, 0};
    const int32_t bucket = yaw / 10;
    const int32_t frac = yaw % 10;
    const int32_t next = (bucket >= 9) ? 0 : kCos[bucket + 1];
    const int32_t value = kCos[bucket] + ((next - kCos[bucket]) * frac) / 10;
    return negative ? -value : value;
}

inline int32_t SinX100(int32_t yawDeg)
{
    return CosX100(yawDeg - 90);
}

// Positive when the eye is behind the car along its heading.
// Yaw matches ResolveLocalOffsetWorld: z' = z cos - x sin.
inline int32_t AlongBehindUnits(int32_t localX, int32_t localZ, int32_t orbitYawDeg)
{
    if (orbitYawDeg == 0) return -localZ;
    const int32_t cosine = CosX100(orbitYawDeg);
    const int32_t sine = SinX100(orbitYawDeg);
    const int32_t alongZ = (localZ * cosine - localX * sine) / 100;
    return -alongZ;
}

// Y-down shift that keeps the eye above the road behind it.
// gradeTanX100 is tan(theta) * 100. Positive grade is a decline (nose down):
// the road behind is higher, so the delta is negative. A climb returns the
// opposite sign. Declines use 2.5x because the axle grade under-reports the
// face behind the car. Climbs use 3/4 so the same gain cannot push the eye
// through the asphalt. Flat grades under about 2 degrees stay put.
inline int32_t GradeEyeDeltaY(int32_t gradeTanX100, int32_t alongBehindUnits)
{
    const int32_t tanX100 = Clamp(gradeTanX100, -100, 100);
    if (tanX100 > -4 && tanX100 < 4) return 0;
    const int32_t along = Clamp(alongBehindUnits, -560, 560);
    if (along == 0) return 0;
    int32_t delta = -((tanX100 * along) / 100);
    if (delta < 0) delta = (delta * 5) / 2;
    else delta = (delta * 3) / 4;
    return Clamp(delta, -160, 160);
}

// Smooths axle grade so a short bump does not kick the chase eye.
// A decline is allowed to engage sooner than a climb: the road behind a
// descent rises into the eye, while dropping early on a climb buries it.
struct GradeDamper
{
    int32_t tanX100 = 0;
    int32_t sign = 0;
    int32_t holdFrames = 0;
    int32_t sustained = 0;
};

inline GradeDamper StepGradeDamper(GradeDamper state, int32_t rawTanX100)
{
    int32_t sample = Clamp(rawTanX100, -100, 100);
    if (sample > -2 && sample < 2) sample = 0;
    const int32_t sign = (sample > 0) ? 1 : (sample < 0) ? -1 : 0;
    if (sign != 0 && sign == state.sign)
    {
        if (state.holdFrames < 60) ++state.holdFrames;
    }
    else
    {
        const int32_t wasSustained = state.sustained;
        state.sign = sign;
        state.holdFrames = (sign == 0) ? 0 : 1;
        // A real slope slews into the next one. A bump that never held is dropped.
        if (sign != 0 && wasSustained == 0) state.sustained = 0;
    }

    if (sign == 0 && state.sustained == 0)
    {
        state.tanX100 = 0;
        return state;
    }

    const int32_t sustainAt = (state.sign > 0) ? 6 : 12;
    if (state.sign != 0 && state.holdFrames >= sustainAt) state.sustained = 1;

    const int32_t cap = (state.holdFrames >= 18 || state.sustained != 0) ? 4 : 1;
    int32_t step = sample - state.tanX100;
    if (step > cap) step = cap;
    if (step < -cap) step = -cap;
    if (step == 0 && sample != state.tanX100)
        step = (sample > state.tanX100) ? 1 : -1;
    state.tanX100 += step;
    if (state.tanX100 > -2 && state.tanX100 < 2 && sample == 0)
    {
        state.tanX100 = 0;
        state.sustained = 0;
    }
    return state;
}

// Tan the eye is allowed to use. Short holds stay at 0. After the slope
// has held, the smoothed tan is returned, including its release back to flat.
inline int32_t CameraGradeTanX100(const GradeDamper& state)
{
    if (state.sustained != 0) return state.tanX100;
    if (state.sign == 0 || state.holdFrames < 4) return 0;
    const int32_t sustainAt = (state.sign > 0) ? 6 : 12;
    return (state.tanX100 * state.holdFrames) / sustainAt;
}

// Moves current toward target by at most maxStep. The slope still arrives
// at the same height; a one-frame spike cannot spend the whole correction.
inline int32_t SlewToward(int32_t current, int32_t target, int32_t maxStep)
{
    if (maxStep < 0) maxStep = -maxStep;
    const int32_t delta = target - current;
    if (delta > maxStep) return current + maxStep;
    if (delta < -maxStep) return current - maxStep;
    return target;
}
} // namespace ChaseTune

#pragma once

#include <cstdint>
#include "auto_lap_rail_grid.hpp"

// Camera ownership and track-belt ownership must make the same decision.
// Residency is only an entry condition, not a reason to drop an active focus:
// the focused car is precisely what moves the render window next.
namespace AutoLapCameraFocusPolicy
{
constexpr int32_t kOtherCarRenderSegmentLimit = 20;

// Bit 0 represents the player; the following bits represent rail NPCs.
inline uint8_t NextActiveRailFocus(uint8_t current, uint32_t activeMask)
{
    constexpr uint8_t count = static_cast<uint8_t>(AutoLapRailGrid::kNpcCount + 1u);
    static_assert(count <= 32u, "camera active mask must hold every car");
    for (uint8_t step = 1u; step <= count; ++step)
    {
        const uint8_t next = static_cast<uint8_t>((current + step) % count);
        if ((activeMask & (uint32_t{1} << next)) != 0u) return next;
    }
    return current;
}

struct Anchor
{
    bool npc = false;
    int32_t segmentId = -1;
};

inline bool MaySwitch(bool targetValid, bool targetResident)
{
    return targetValid && targetResident;
}

// Segment IDs are 1-based and wrap at the finish line. Missing ground support
// can make either ID unknown; in that case keep the car visible until the
// screen-space test can make a safe decision.
inline bool OtherCarWithinRenderSegments(int32_t focusSegmentId,
                                         int32_t otherSegmentId,
                                         int32_t segmentCount)
{
    if (segmentCount <= 0 || focusSegmentId <= 0 || otherSegmentId <= 0 ||
        focusSegmentId > segmentCount || otherSegmentId > segmentCount)
        return true;
    int32_t gap = focusSegmentId - otherSegmentId;
    if (gap < 0) gap = -gap;
    if (gap > segmentCount - gap) gap = segmentCount - gap;
    return gap <= kOtherCarRenderSegmentLimit;
}

inline bool ProjectedCarBoundsIntersectScreen(int32_t minXRaw,
                                              int32_t maxXRaw,
                                              int32_t minYRaw,
                                              int32_t maxYRaw,
                                              int32_t halfWidthRaw,
                                              int32_t halfHeightRaw)
{
    return maxXRaw >= -halfWidthRaw && minXRaw <= halfWidthRaw &&
           maxYRaw >= -halfHeightRaw && minYRaw <= halfHeightRaw;
}

// A partial projected box can only grow as more front corners are added.
// Once it intersects the screen (or straddles the camera plane), later
// corners cannot change the original full-box decision from visible to hidden.
struct ProjectedCarBounds
{
    int32_t minX = 0x7fffffff, maxX = -0x7fffffff;
    int32_t minY = 0x7fffffff, maxY = -0x7fffffff;
    bool front = false, behind = false;

    bool Add(bool inFront, int32_t x, int32_t y, int32_t halfWidth, int32_t halfHeight)
    {
        if (!inFront)
        {
            behind = true;
            return front;
        }
        front = true;
        if (x < minX) minX = x;
        if (x > maxX) maxX = x;
        if (y < minY) minY = y;
        if (y > maxY) maxY = y;
        return behind || ProjectedCarBoundsIntersectScreen(
            minX, maxX, minY, maxY, halfWidth, halfHeight);
    }
};

inline bool NeedsRecoveryHandoff(bool recoveryPublished, bool playerFocused,
                                bool transferPending, int32_t playerSegmentId,
                                bool playerResident)
{
    return recoveryPublished && playerFocused && !transferPending &&
           playerSegmentId > 0 && !playerResident;
}

inline Anchor Select(bool npcRequested, bool npcValid,
                     int32_t playerSegmentId, int32_t npcSegmentId)
{
    if (npcRequested && npcValid && npcSegmentId > 0)
        return {true, npcSegmentId};
    return {false, playerSegmentId};
}
}

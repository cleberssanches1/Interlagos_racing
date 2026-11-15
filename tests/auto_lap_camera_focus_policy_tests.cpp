#include <cassert>
#include "auto_lap_camera_focus_policy.hpp"

int main()
{
    using namespace AutoLapCameraFocusPolicy;
    assert(MaySwitch(true, true));
    assert(!MaySwitch(true, false));
    assert(!MaySwitch(false, true));
    assert(NextActiveRailFocus(0, 0x07ffu) == 1);
    assert(NextActiveRailFocus(9, 0x07ffu) == 10);
    assert(NextActiveRailFocus(10, 0x07ffu) == 0);
    assert(NextActiveRailFocus(14, 0x000fffffu) == 15);
    assert(NextActiveRailFocus(15, 0x000fffffu) == 16);
    assert(NextActiveRailFocus(18, 0x000fffffu) == 19);
    assert(NextActiveRailFocus(19, 0x000fffffu) == 0);
    assert(NextActiveRailFocus(0, (1u << 19) | 1u) == 19);
    assert(NextActiveRailFocus(0, (1u << 0) | (1u << 4)) == 4);
    assert(NextActiveRailFocus(4, (1u << 0) | (1u << 4)) == 0);
    assert(NextActiveRailFocus(0, 1) == 0);

    assert(OtherCarWithinRenderSegments(30, 50, 290));
    assert(!OtherCarWithinRenderSegments(30, 51, 290));
    assert(OtherCarWithinRenderSegments(290, 1, 290));
    assert(OtherCarWithinRenderSegments(1, 281, 290));
    assert(!OtherCarWithinRenderSegments(1, 270, 290));
    assert(OtherCarWithinRenderSegments(50, 50, 290));
    assert(OtherCarWithinRenderSegments(30, -1, 290));
    assert(OtherCarWithinRenderSegments(-1, 30, 290));
    assert(OtherCarWithinRenderSegments(30, 50, 0));
    assert(ProjectedCarBoundsIntersectScreen(-120, -100, -10, 10, 100, 80));
    assert(!ProjectedCarBoundsIntersectScreen(-121, -101, -10, 10, 100, 80));
    assert(ProjectedCarBoundsIntersectScreen(-10, 10, 80, 100, 100, 80));
    assert(!ProjectedCarBoundsIntersectScreen(-10, 10, 81, 100, 100, 80));

    // Compare the early exit to the original eight-corner rule, including
    // screen edges, off-screen boxes and boxes crossing the camera plane.
    uint32_t random = 17u;
    unsigned earlyProjections = 0u;
    for (unsigned trial = 0; trial < 50000u; ++trial)
    {
        bool anyFront = false, anyBehind = false, earlyVisible = false;
        int32_t minX = 0x7fffffff, maxX = -0x7fffffff;
        int32_t minY = 0x7fffffff, maxY = -0x7fffffff;
        ProjectedCarBounds partial{};
        for (unsigned i = 0; i < 8u; ++i)
        {
            random = random * 1664525u + 1013904223u;
            const bool front = (random & 0x100u) != 0u;
            const int32_t x = static_cast<int32_t>((random >> 16u) % 601u) - 300;
            random = random * 1664525u + 1013904223u;
            const int32_t y = static_cast<int32_t>((random >> 16u) % 481u) - 240;
            if (front)
            {
                anyFront = true;
                if (x < minX) minX = x;
                if (x > maxX) maxX = x;
                if (y < minY) minY = y;
                if (y > maxY) maxY = y;
            }
            else anyBehind = true;
            if (!earlyVisible)
            {
                ++earlyProjections;
                earlyVisible = partial.Add(front, x, y, 100, 80);
            }
        }
        const bool original = anyFront && (anyBehind ||
            ProjectedCarBoundsIntersectScreen(minX, maxX, minY, maxY, 100, 80));
        assert(earlyVisible == original);
    }
    assert(earlyProjections < 50000u * 8u);
    ProjectedCarBounds nearPlane{};
    assert(!nearPlane.Add(false, 0, 0, 100, 80));
    assert(nearPlane.Add(true, 500, 500, 100, 80));
    ProjectedCarBounds edge{};
    assert(edge.Add(true, 100, 80, 100, 80));
    ProjectedCarBounds offscreen{};
    for (int i = 0; i < 8; ++i) assert(!offscreen.Add(true, 101, 0, 100, 80));

    assert(NeedsRecoveryHandoff(true, true, false, 25, false));
    assert(!NeedsRecoveryHandoff(false, true, false, 25, false));
    assert(!NeedsRecoveryHandoff(true, false, false, 25, false));
    assert(!NeedsRecoveryHandoff(true, true, true, 25, false));
    assert(!NeedsRecoveryHandoff(true, true, false, -1, false));
    assert(!NeedsRecoveryHandoff(true, true, false, 25, true));

    const Anchor player = Select(false, true, 12, 18);
    assert(!player.npc && player.segmentId == 12);
    // Leaving the old render window must not revoke an already-selected NPC.
    const Anchor npc = Select(true, true, 12, 19);
    assert(npc.npc && npc.segmentId == 19);
    const Anchor lost = Select(true, false, 12, -1);
    assert(!lost.npc && lost.segmentId == 12);
    return 0;
}

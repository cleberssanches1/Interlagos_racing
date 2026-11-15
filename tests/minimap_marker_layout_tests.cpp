#include <cassert>
#include <cstdint>

#include "minimap_marker_layout.hpp"

static uint32_t TileSignature(const MinimapMarkerLayout::Pose* poses, uint8_t count,
                              uint8_t x, uint8_t y)
{
    uint32_t result = 0u;
    for (uint8_t i = 0; i < count; ++i)
        if (MinimapMarkerLayout::CoversTile(poses[i], x, y))
            result |= 1u << i;
    if (result & 1u) result |= static_cast<uint32_t>(poses[0].direction) << 24u;
    return result;
}

int main()
{
    using namespace MinimapMarkerLayout;

    Pose markers[3]{};
    markers[0] = {24u, 32u, 0u, true};
    markers[1] = {25u, 32u, 0u, true};
    assert(CoversTile(markers[0], 3u, 4u));
    assert(CoversTile(markers[1], 5u, 6u));
    assert(OwnerForTile(markers, 3u, 3u, 4u) == 0u);
    assert(OwnerForTile(markers, 3u, 5u, 6u) == 0u);

    // Hiding one marker must leave the other marker's shared cells owned.
    markers[0].visible = false;
    assert(OwnerForTile(markers, 3u, 3u, 4u) == 1u);
    markers[1].visible = false;
    assert(OwnerForTile(markers, 3u, 3u, 4u) == 0xffu);

    // At the far map edge, all nine reserved cells stay inside the art.
    markers[2] = {112u, 112u, 0u, true};
    assert(CellX(markers[2]) == 13u);
    assert(CellY(markers[2]) == 13u);
    assert(CoversTile(markers[2], 15u, 15u));
    assert(!CoversTile(markers[2], 12u, 15u));
    assert(!CoversTile(markers[2], 16u, 15u));
    Pose grid[11]{};
    grid[0] = {24u, 32u, 0u, true};
    grid[10] = {24u, 32u, 0u, true};
    assert(CoversTile(grid[10], 3u, 4u));
    assert(OwnerForTile(grid, 11u, 3u, 4u) == 0u);
    grid[0].visible = false;
    assert(OwnerForTile(grid, 11u, 3u, 4u) == 10u);
    Pose fullGrid[20]{};
    fullGrid[19] = {24u, 32u, 0u, true};
    assert(OwnerForTile(fullGrid, 20u, 3u, 4u) == 19u);

    DirtyTiles dirty{};
    Pose oldPose{24u, 32u, 0u, true};
    Pose newPose{40u, 32u, 0u, true};
    dirty.Mark(oldPose);
    dirty.Mark(newPose);
    assert(dirty.rows[3] == 0u);
    assert(dirty.rows[4] == static_cast<uint16_t>(0xf8u));
    assert(dirty.rows[6] == static_cast<uint16_t>(0xf8u));
    assert(dirty.rows[7] == 0u);
    dirty.Clear();
    oldPose.visible = false;
    dirty.Mark(oldPose);
    assert(dirty.rows[4] == 0u);
    dirty.Mark({112u, 112u, 0u, true});
    assert(dirty.rows[13] == 0xe000u && dirty.rows[15] == 0xe000u);

    // Partial recomposition of one local tile must not change the bank of
    // another tile still referenced by VDP2; both banks can coexist.
    uint16_t banks = 0u;
    assert(NextTileBank(banks, 0u) == 1u);
    assert(NextTileBank(banks, 1u) == 1u);
    assert(NextTileBank(banks, 0u) == 0u);
    assert((banks & 2u) != 0u);
    assert(NextTileBank(banks, 1u) == 0u);

    // The clipped NPC rasterization must match the former full 16x16 scan
    // for every pixel, including tile edges and both NPC palette variants.
    for (int16_t origin = -8; origin <= 16; ++origin)
        for (int16_t y = 0; y < 16; ++y)
        {
            int16_t first = 0, last = 0;
            const bool row = NpcDiamondSpan(y, first, last);
            for (int16_t x = 0; x < 8; ++x)
            {
                const int16_t sx = origin + x;
                const int16_t dx = sx > 7 ? sx - 7 : 7 - sx;
                const int16_t dy = y > 7 ? y - 7 : 7 - y;
                const bool original = sx >= 0 && sx < 16 && dx + dy <= 3;
                const bool clipped = row && sx >= first && sx <= last;
                assert(original == clipped);
                for (uint8_t marker = 1; marker <= 2; ++marker)
                {
                    const uint8_t oldColor = original ? (dx + dy <= 1 ? 14 : marker == 1 ? 3 : 1) : 0;
                    const uint8_t newColor = clipped ? (dx + dy <= 1 ? 14 : marker == 1 ? 3 : 1) : 0;
                    assert(oldColor == newColor);
                }
            }
        }

    // Compare incremental updates with a complete recomposition through
    // overlapping, moving, turning, appearing and disappearing markers.
    Pose cars[20]{};
    uint32_t map[16][16]{};
    uint32_t random = 12345u;
    for (unsigned frame = 0; frame < 1000u; ++frame)
    {
        DirtyTiles changes{};
        for (uint8_t update = 0; update < 3u; ++update)
        {
            random = random * 1664525u + 1013904223u;
            const uint8_t id = static_cast<uint8_t>((random >> 16u) % 20u);
            changes.Mark(cars[id]);
            random = random * 1664525u + 1013904223u;
            cars[id].pixelX = static_cast<uint8_t>((random >> 16u) % 113u);
            random = random * 1664525u + 1013904223u;
            cars[id].pixelY = static_cast<uint8_t>((random >> 16u) % 113u);
            cars[id].direction = static_cast<uint8_t>(random & 7u);
            cars[id].visible = (random & 8u) != 0u;
            changes.Mark(cars[id]);
        }
        for (uint8_t y = 0; y < 16u; ++y)
            for (uint8_t x = 0; x < 16u; ++x)
            {
                if (changes.rows[y] & (1u << x)) map[y][x] = TileSignature(cars, 20u, x, y);
                assert(map[y][x] == TileSignature(cars, 20u, x, y));
            }
    }
    return 0;
}

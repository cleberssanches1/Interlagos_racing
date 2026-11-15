#pragma once

#include <cstdint>

// Pure layout rules for the 128x128 VDP2 minimap. A shifted 16x16 marker can
// touch three cells in each axis; the last cell must remain inside the art.
namespace MinimapMarkerLayout
{
struct Pose
{
    uint8_t pixelX = 0u;
    uint8_t pixelY = 0u;
    uint8_t direction = 0u;
    bool visible = false;
};

inline uint8_t CellX(const Pose& pose)
{
    const uint8_t cell = static_cast<uint8_t>(pose.pixelX >> 3u);
    return cell > 13u ? 13u : cell;
}

inline uint8_t CellY(const Pose& pose)
{
    const uint8_t cell = static_cast<uint8_t>(pose.pixelY >> 3u);
    return cell > 13u ? 13u : cell;
}

inline bool CoversTile(const Pose& pose, uint8_t tileX, uint8_t tileY)
{
    if (!pose.visible) return false;
    const uint8_t x = CellX(pose);
    const uint8_t y = CellY(pose);
    return tileX >= x && tileX < x + 3u &&
           tileY >= y && tileY < y + 3u;
}

inline uint8_t OwnerForTile(const Pose* poses, uint8_t count,
                            uint8_t tileX, uint8_t tileY)
{
    for (uint8_t i = 0u; i < count; ++i)
        if (CoversTile(poses[i], tileX, tileY)) return i;
    return 0xffu;
}

// A marker touches at most 3x3 cells. The mask also handles disappearance,
// overlapping markers and a turn that changes only the player's arrow.
struct DirtyTiles
{
    uint16_t rows[16]{};

    void Mark(const Pose& pose)
    {
        if (!pose.visible) return;
        const uint8_t x = CellX(pose), y = CellY(pose);
        const uint16_t bits = static_cast<uint16_t>(7u << x);
        for (uint8_t row = y; row < y + 3u; ++row) rows[row] |= bits;
    }

    void Clear()
    {
        for (uint8_t row = 0u; row < 16u; ++row) rows[row] = 0u;
    }
};

// Each owner's local tile has independent banks: unchanged cells may still
// refer to either bank when only part of the map is recomposed.
inline uint8_t NextTileBank(uint16_t& bankBits, uint8_t localTile)
{
    const uint16_t bit = static_cast<uint16_t>(1u << localTile);
    bankBits ^= bit;
    return (bankBits & bit) ? 1u : 0u;
}

// Horizontal span of the NPC diamond in its 16x16 sprite coordinates.
inline bool NpcDiamondSpan(int16_t spriteY, int16_t& first, int16_t& last)
{
    const int16_t dy = static_cast<int16_t>(spriteY - 7);
    const int16_t distanceY = dy < 0 ? static_cast<int16_t>(-dy) : dy;
    if (distanceY > 3) return false;
    const int16_t halfWidth = static_cast<int16_t>(3 - distanceY);
    first = static_cast<int16_t>(7 - halfWidth);
    last = static_cast<int16_t>(7 + halfWidth);
    return true;
}
} // namespace MinimapMarkerLayout

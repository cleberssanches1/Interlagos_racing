#pragma once
#include <cstddef>
#include <cstdint>

namespace NpcRenderPriority
{
struct Entry { uint64_t distanceSquared; uint8_t id; bool focused = false; };

inline uint64_t DistanceSquared(int32_t ax, int32_t az, int32_t bx, int32_t bz)
{
    const int64_t dx = (static_cast<int64_t>(ax) - bx) / 65536;
    const int64_t dz = (static_cast<int64_t>(az) - bz) / 65536;
    return static_cast<uint64_t>(dx * dx + dz * dz);
}

inline void Insert(Entry* items, size_t& count, Entry value)
{
    size_t i = count++;
    while (i > 0u && ((!items[i - 1u].focused && value.focused) ||
           (items[i - 1u].focused == value.focused &&
            (items[i - 1u].distanceSquared > value.distanceSquared ||
             (items[i - 1u].distanceSquared == value.distanceSquared && items[i - 1u].id > value.id)))))
    {
        items[i] = items[i - 1u];
        --i;
    }
    items[i] = value;
}
}

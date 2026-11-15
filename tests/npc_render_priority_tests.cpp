#include <cassert>
#include "npc_render_priority.hpp"

int main()
{
    using namespace NpcRenderPriority;
    constexpr int32_t u = 65536;
    Entry entries[4]{};
    size_t count = 0u;
    Insert(entries, count, {DistanceSquared(0, 0, 10*u, 0), 4u});
    Insert(entries, count, {DistanceSquared(0, 0, 0, 0), 3u});
    Insert(entries, count, {DistanceSquared(0, 0, -10*u, 0), 1u});
    Insert(entries, count, {DistanceSquared(0, 0, 3*u, 4*u), 2u});
    assert(count == 4u);
    assert(entries[0].id == 3u && entries[1].id == 2u);
    assert(entries[2].id == 1u && entries[3].id == 4u);
    assert(DistanceSquared(INT32_MIN, 0, INT32_MAX, 0) > 0u);
    Entry focused[2]{};
    count = 0u;
    Insert(focused, count, {0u, 0u, false});
    Insert(focused, count, {100u, 9u, true});
    assert(focused[0].id == 9u && focused[1].id == 0u);
}

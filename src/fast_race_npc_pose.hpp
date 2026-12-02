#pragma once

#include <cstddef>
#include <cstdint>

// Fixed pose packet for the 19 fast-race rail NPCs.
// The Slave fills one mailbox through the cache-through mirror and the Master
// copies it into its own array. Serial 0 means "nothing new".
namespace FastRaceNpcPose
{
constexpr size_t kCount = 19u;

struct Sample
{
    int32_t xRaw = 0;
    int32_t yRaw = 0;
    int32_t zRaw = 0;
    int32_t segmentId = -1;
    int16_t yawDeg = 0;
    int16_t steering = 0;
    uint8_t active = 0;
};

struct Mailbox
{
    Sample cars[kCount]{};
    uint16_t npcTicks = 0;
    uint32_t serial = 0;
};

// Player XZ, speed and time-attack phase sampled on the Master before dispatch.
// The rail step reads this copy so it does not pull a dirty Master cache line.
struct PlayerSample
{
    int32_t xRaw = 0;
    int32_t yRaw = 0;
    int32_t zRaw = 0;
    uint32_t frame = 0;
    int16_t speedKmh = 0;
    uint8_t phase = 0;
};

inline bool ShouldApply(uint32_t seenSerial, uint32_t incomingSerial)
{
    return incomingSerial != 0u && incomingSerial != seenSerial;
}
} // namespace FastRaceNpcPose

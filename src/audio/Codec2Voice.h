#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ratspeak_protocol.h"

namespace jacce::audio {

constexpr uint32_t kMemoProfile = 0x10;
constexpr size_t kFrameSamples = 320;
constexpr size_t kFrameBytes = 4;
constexpr uint32_t kSampleRate = 8000;

struct Codec2ArenaStats {
    size_t persistent, peak, capacity;
};
bool codec2ArenaStats(const uint8_t* storage, Codec2ArenaStats* out);

size_t codec2StrayAllocations();

}

#include "Codec2Voice.h"

#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <new>
#include <type_traits>

extern "C" {
#include "codec2.h"
}

namespace jacce::audio {
#ifdef JACCE_PACKED_CODEBOOK
bool prepareVoiceTables();
#endif
namespace {

static_assert(sizeof(short) == sizeof(int16_t) && std::is_signed<short>::value, "Codec2 PCM is short, the ABI's int16_t");

constexpr uint32_t kMagic = 0x42433243;

constexpr size_t kArenaBytes = 33792;
constexpr size_t kAllocAlign = alignof(void*) > alignof(float) ? alignof(void*) : alignof(float);

struct Storage {
    uint32_t magic;
    uint32_t profile;
    uint32_t failed;
    uint32_t reserved;
    CODEC2* codec;
    size_t persistent;
    size_t peak;
    alignas(kAllocAlign) unsigned char arena[kArenaBytes];
};

struct Arena {
    unsigned char* base;
    size_t capacity;
    size_t used;
    size_t peak;
    bool overflow;
};

thread_local Arena* current = nullptr;
std::atomic<size_t> strays{0};

class ArenaScope {
public:
    ArenaScope(Arena& arena) : _previous(current) { current = &arena; }
    ~ArenaScope() { current = _previous; }
    ArenaScope(const ArenaScope&) = delete;
    ArenaScope& operator=(const ArenaScope&) = delete;

private:
    Arena* _previous;
};

bool aligned(const uint8_t* pointer) {
    return pointer && reinterpret_cast<uintptr_t>(pointer) % alignof(Storage) == 0;
}

void wipe(void* pointer, size_t length) {
    volatile unsigned char* bytes = static_cast<volatile unsigned char*>(pointer);
    while (length--) *bytes++ = 0;
}

Storage* live(uint8_t* storage) {
    auto* state = reinterpret_cast<Storage*>(storage);
    return state->magic == kMagic && !state->failed && state->codec ? state : nullptr;
}

template <typename Call>
bool withScratch(Storage& state, Call call) {
    Arena arena{state.arena, sizeof state.arena, state.persistent, state.peak, false};
    {
        ArenaScope scope(arena);
        call();
    }
    if (arena.peak > state.peak) state.peak = arena.peak;
    if (arena.overflow) state.failed = 1;
    return !arena.overflow;
}

}

bool codec2ArenaStats(const uint8_t* storage, Codec2ArenaStats* out) {
    if (!out || !aligned(storage)) return false;
    const auto* state = reinterpret_cast<const Storage*>(storage);
    if (state->magic != kMagic) return false;
    *out = {state->persistent, state->peak, sizeof state->arena};
    return true;
}

size_t codec2StrayAllocations() { return strays.load(); }

}

using namespace jacce::audio;

extern "C" {

void* jacce_codec2_malloc(size_t size) {
    Arena* arena = current;
    if (!arena) {
        ++strays;
        return nullptr;
    }
    const size_t start = (arena->used + kAllocAlign - 1) / kAllocAlign * kAllocAlign;
    if (start > arena->capacity || size > arena->capacity - start) {
        arena->overflow = true;
        ++strays;
        return nullptr;
    }
    arena->used = start + size;
    if (arena->used > arena->peak) arena->peak = arena->used;
    return arena->base + start;
}

void* jacce_codec2_calloc(size_t count, size_t size) {
    if (size && count > SIZE_MAX / size) {
        if (current) current->overflow = true;
        ++strays;
        return nullptr;
    }
    void* pointer = jacce_codec2_malloc(count * size);
    if (pointer) memset(pointer, 0, count * size);
    return pointer;
}

void jacce_codec2_free(void*) {}

size_t rs_handheld_voice_codec_size(void) { return sizeof(Storage); }
size_t rs_handheld_voice_codec_align(void) { return alignof(Storage); }

rs_handheld_status_t rs_handheld_voice_codec_init(uint8_t* storage, size_t capacity, uint32_t profile) {
    if (!aligned(storage)) return RS_HANDHELD_ERR_INVALID_ARG;
    if (capacity < sizeof(Storage)) return RS_HANDHELD_ERR_CAPACITY;

    if (profile != kMemoProfile) return RS_HANDHELD_ERR_UNSUPPORTED;
#ifdef JACCE_PACKED_CODEBOOK
    if (!prepareVoiceTables()) return RS_HANDHELD_ERR_INTERNAL;
#endif
    auto* state = new (storage) Storage;
    state->magic = 0;

    wipe(state->arena, sizeof state->arena);
    Arena arena{state->arena, sizeof state->arena, 0, 0, false};
    CODEC2* codec;
    {
        ArenaScope scope(arena);
        codec = codec2_create(CODEC2_MODE_700C);
    }
    if (!codec || arena.overflow) {
        wipe(storage, sizeof(Storage));
        return RS_HANDHELD_ERR_INTERNAL;
    }

    state->codec = codec;
    state->profile = profile;
    state->failed = 0;
    state->reserved = 0;
    state->persistent = arena.used;
    state->peak = arena.peak;
    state->magic = kMagic;
    return RS_HANDHELD_OK;
}

rs_handheld_status_t rs_handheld_voice_codec_encode(uint8_t* storage, const int16_t* pcm, size_t, uint8_t* out, size_t,
                                                    size_t* out_len) {
    if (!aligned(storage) || !pcm || !out || !out_len) return RS_HANDHELD_ERR_INVALID_ARG;
    return RS_HANDHELD_ERR_UNSUPPORTED;
}

rs_handheld_status_t rs_handheld_voice_codec_decode(uint8_t* storage, const uint8_t* payload, size_t, int16_t* pcm,
                                                    size_t, size_t* out_samples) {
    if (!aligned(storage) || !payload || !pcm || !out_samples) return RS_HANDHELD_ERR_INVALID_ARG;
    return RS_HANDHELD_ERR_UNSUPPORTED;
}

rs_handheld_status_t rs_handheld_voice_codec_encode_frame(uint8_t* storage, const int16_t* pcm, size_t samples,
                                                          uint8_t* out, size_t capacity) {
    if (!aligned(storage) || !pcm || !out) return RS_HANDHELD_ERR_INVALID_ARG;
    Storage* state = live(storage);
    if (!state) return RS_HANDHELD_ERR_NOT_READY;
    if (samples != kFrameSamples) return RS_HANDHELD_ERR_INVALID_ARG;
    if (capacity < kFrameBytes) return RS_HANDHELD_ERR_CAPACITY;

    short* speech = const_cast<short*>(reinterpret_cast<const short*>(pcm));
    unsigned char bits[kFrameBytes];
    const bool ok = withScratch(*state, [&] { codec2_encode(state->codec, bits, speech); });
    if (!ok) return RS_HANDHELD_ERR_INTERNAL;
    memcpy(out, bits, kFrameBytes);
    return RS_HANDHELD_OK;
}

rs_handheld_status_t rs_handheld_voice_codec_decode_frame(uint8_t* storage, const uint8_t* payload, size_t length,
                                                          int16_t* pcm, size_t capacity) {
    if (!aligned(storage) || !payload || !pcm) return RS_HANDHELD_ERR_INVALID_ARG;
    Storage* state = live(storage);
    if (!state) return RS_HANDHELD_ERR_NOT_READY;
    if (length != kFrameBytes) return RS_HANDHELD_ERR_INVALID_ARG;
    if (capacity < kFrameSamples) return RS_HANDHELD_ERR_CAPACITY;

    short* speech = reinterpret_cast<short*>(pcm);
    const bool ok = withScratch(*state, [&] { codec2_decode(state->codec, speech, payload); });
    return ok ? RS_HANDHELD_OK : RS_HANDHELD_ERR_INTERNAL;
}

void rs_handheld_voice_codec_clear(uint8_t* storage) {
    if (aligned(storage)) wipe(storage, sizeof(Storage));
}

#ifdef JACCE_CODEC2_VOICE_PROFILE

rs_handheld_status_t rs_handheld_voice_profile(uint32_t profile, rs_handheld_voice_profile_t* out) {
    if (!out || reinterpret_cast<uintptr_t>(out) % alignof(rs_handheld_voice_profile_t)) return RS_HANDHELD_ERR_INVALID_ARG;
    if (profile != kMemoProfile) return RS_HANDHELD_ERR_UNSUPPORTED;
    *out = rs_handheld_voice_profile_t{};
    out->native_samples = kFrameSamples;
    out->native_bytes = kFrameBytes;
    return RS_HANDHELD_OK;
}
#endif

}

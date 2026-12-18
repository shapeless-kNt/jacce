#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace handheld::rrc {

struct StoredHub {
    uint8_t address[16]{};
    uint8_t publicKey[64]{};
    char name[33]{};
};

struct HubStore {
    static constexpr size_t RecordSize = 16 + 64 + 32;
    static constexpr size_t blobLimit(size_t capacity) { return 4 + 1 + capacity * RecordSize + 4; }

    static size_t encode(const StoredHub* hubs, size_t count, uint8_t* out, size_t capacity) {
        if (!out || (count && !hubs) || count > 255 || capacity < blobLimit(count)) return 0;
        std::memcpy(out, "BRH1", 4);
        out[4] = uint8_t(count);
        size_t at = 5;
        for (size_t i = 0; i < count; ++i) {
            std::memcpy(out + at, hubs[i].address, 16); at += 16;
            std::memcpy(out + at, hubs[i].publicKey, 64); at += 64;
            std::memcpy(out + at, hubs[i].name, 32); at += 32;
        }
        const uint32_t sum = fnv(out, at);
        for (int i = 0; i < 4; ++i) out[at++] = uint8_t(sum >> (8 * i));
        return at;
    }

    static int decode(const uint8_t* in, size_t length, StoredHub* hubs, size_t capacity) {
        if (!in || !hubs || length < 9 || std::memcmp(in, "BRH1", 4)) return -1;
        const size_t count = in[4];
        if (count > capacity || length != 5 + count * RecordSize + 4) return -1;
        uint32_t sum = 0;
        for (int i = 0; i < 4; ++i) sum |= uint32_t(in[length - 4 + i]) << (8 * i);
        if (sum != fnv(in, length - 4)) return -1;
        size_t at = 5;
        for (size_t i = 0; i < count; ++i) {
            hubs[i] = {};
            std::memcpy(hubs[i].address, in + at, 16); at += 16;
            std::memcpy(hubs[i].publicKey, in + at, 64); at += 64;
            std::memcpy(hubs[i].name, in + at, 32); at += 32;
            hubs[i].name[32] = 0;
        }
        return int(count);
    }

private:
    static uint32_t fnv(const uint8_t* bytes, size_t length) {
        uint32_t hash = 2166136261u;
        for (size_t i = 0; i < length; ++i) { hash ^= bytes[i]; hash *= 16777619u; }
        return hash;
    }
};

}

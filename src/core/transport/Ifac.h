#pragma once

#include <cstddef>
#include <cstdint>

namespace handheld::ifac {

constexpr size_t LoraTagBytes = 8;
constexpr size_t TcpTagBytes = 16;

using Fn = bool (*)(uint8_t interface_id, const uint8_t* in, size_t len, uint8_t* out, size_t cap, size_t* out_len);

struct Hooks {
    Fn mask = nullptr;
    Fn unmask = nullptr;
};
inline Hooks hooks{};

}

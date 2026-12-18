#pragma once
#include <cstdint>

namespace handheld::ui {

inline uint32_t nextCardRrcCommand() {
    static uint32_t next = 0;
    return next == UINT32_MAX ? 0 : ++next;
}
}

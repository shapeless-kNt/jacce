#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace fake {
inline uint32_t now = 1000;
}
inline unsigned long millis() { return fake::now; }
inline long random(long max) { return max > 1 ? 0x57 % max : 0; }

struct FakeSerial {
    __attribute__((format(printf, 2, 3))) void printf(const char*, ...) {}
    void println(const char* = "") {}
    void print(const char*) {}
};
inline FakeSerial Serial;

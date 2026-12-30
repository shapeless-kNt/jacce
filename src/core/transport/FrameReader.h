#pragma once
#include <cstddef>
#include <cstdint>

namespace handheld {
// In TCP framing the closing flag also opens the next frame.
// Consume shared delimiters once and retain the opening state.
class FrameReader {
    enum class State : uint8_t { Seek, Payload, Quoted };
    State state = State::Seek;
    size_t used = 0;
public:
    void reset() { used = 0; state = State::Seek; }

    template<size_t N>
    size_t consume(uint8_t byte, uint8_t (&dst)[N]) {
        if (byte == 0x7e) {
            const size_t count = state == State::Payload ? used : 0;
            state = State::Payload;
            used = 0;
            return count;
        }
        if (state == State::Seek) return 0;
        if (state == State::Quoted) {
            if (byte != 0x5d && byte != 0x5e) { reset(); return 0; }
            byte ^= 0x20;
            state = State::Payload;
        } else if (byte == 0x7d) {
            state = State::Quoted;
            return 0;
        }
        if (used < N) dst[used++] = byte;
        else reset();
        return 0;
    }
};
}

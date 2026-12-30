#include <cstdio>
#include <cstring>
#include <thread>

extern "C" {
#define __EMBEDDED__
#include "defines.h"
#define newamp1vq_cb reference
#include "codebooknewamp1.c"
#undef newamp1vq_cb
}

namespace jacce::audio { bool prepareVoiceTables(); }

static bool compare() {
    if (!jacce::audio::prepareVoiceTables()) return false;
    for (unsigned i = 0; i != 3; ++i) {
        const auto& original = reference[i];
        const auto& actual = newamp1vq_cb[i];
        if (actual.k != original.k || actual.m != original.m ||
            actual.log2m != original.log2m) return false;
        if (!original.cb) return !actual.cb && i == 2;
        if (!actual.cb || std::memcmp(actual.cb, original.cb,
                original.k * original.m * sizeof(float))) return false;
    }
    return false;
}

int main() {
    bool first = false, second = false;
    std::thread a([&] { first = compare(); });
    std::thread b([&] { second = compare(); });
    a.join();
    b.join();
    if (!first || !second || !compare()) return 1;
    std::puts("20480 Codec2 coefficients match upstream bit for bit");
}

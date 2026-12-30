#include "check.h"
#include "core/transport/FrameReader.h"
#include <initializer_list>

TEST(shared_flags_and_fragmented_escapes) {
    handheld::FrameReader r;
    uint8_t out[2]{};
    for (auto v : {0, 0x7e, 0x7e, 0x7d, 0x5d, 0x7d, 0x5e}) CHECK(!r.consume(v, out));
    CHECK_EQ(r.consume(0x7e, out), 2u);
    CHECK(out[0] == 0x7d && out[1] == 0x7e);
    CHECK(!r.consume(42, out));
    CHECK_EQ(r.consume(0x7e, out), 1u);
    CHECK_EQ(out[0], 42);
}

TEST(discard_invalid_frame_then_resync) {
    handheld::FrameReader r;
    uint8_t out[2]{};
    for (auto v : {0x7e, 1, 0x7d, 0x7e, 2, 0x7d, 0x44, 3, 0x7e, 4, 5, 6, 0x7e})
        CHECK(!r.consume(v, out));
    CHECK(!r.consume(7, out));
    CHECK_EQ(r.consume(0x7e, out), 1u);
    CHECK_EQ(out[0], 7);
    CHECK(!r.consume(9, out));
    r.reset();
    CHECK(!r.consume(10, out));
    CHECK(!r.consume(0x7e, out));
}

TEST(roundtrip_all_octets) {
    handheld::FrameReader r;
    uint8_t out[256]{};
    CHECK(!r.consume(0x7e, out));
    for (unsigned i = 0; i < 256; ++i) {
        bool escaped = i == 125 || i == 126;
        if (escaped) CHECK(!r.consume(125, out));
        CHECK(!r.consume(escaped ? i ^ 32 : i, out));
    }
    CHECK_EQ(r.consume(0x7e, out), 256u);
    for (unsigned i = 0; i < 256; ++i) CHECK_EQ(out[i], i);
}

#include "core/transport/SplitPolicy.h"
TEST(split_orphans_never_block_tx) {
    using namespace handheld;
    for (unsigned n = 1; n <= 254; ++n) {
        const auto opening = n == 254 ? Fragment::First : Fragment::Ignore;
        CHECK(fragment(false, true, false, n, 254) == opening);
        CHECK(fragment(true, false, false, n, 254) == opening);
        CHECK(fragment(true, true, false, n, 254) == Fragment::Last);
        CHECK(fragment(true, true, true, n, 254) == Fragment::Last);
        CHECK(fragment(true, false, true, n, 254) == Fragment::Ignore);
    }
    CHECK(fragment(true, true, false, 255, 254) == Fragment::Ignore);
    CHECK(fragment(true, true, false, 0, 254) == Fragment::Ignore);
}

int main() { return jacce_test::runAll(); }

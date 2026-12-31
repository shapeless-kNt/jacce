#include "check.h"
#include "transport/LoRaInterface.h"
#include "Arduino.h"
#include "radio/RadioSettings.h"

using Bytes = std::vector<uint8_t>;

struct Rig {
    FakeRadio radio;
    LoRaInterface lora{&radio};
    std::vector<Bytes> got;
    Rig() {
        lora.setRawSink([this](const uint8_t* p, size_t n) { got.emplace_back(p, p + n); });
        CHECK(lora.start());
    }
    bool send(size_t n) { const Bytes b(n, 0x11); return lora.sendRaw(b.data(), b.size()); }
    void pass(uint32_t ms = 10) { fake::now += ms; lora.loop(); }
    void finishTx() { radio.txDone = true; pass(); }
};
static Bytes frame(uint8_t header, size_t payload, uint8_t fill = 0xAA) {
    Bytes f(payload + 1, fill);
    f[0] = header;
    return f;
}

TEST(retune_drains_then_retires_only_the_old_network) {
    Rig r;
    UserSettings next;
    const auto generation = r.lora.generation();
    unsigned changes = 0;
    auto apply = [&] {
        return applyLiveRadioSettings(r.radio, r.lora, next, true, [&] {
            ++changes;
            CHECK_EQ(r.lora.generation(), generation + changes);
            CHECK(!r.send(20));  // still paused while the runtime closes links
        });
    };
    CHECK(r.send(100));
    CHECK(apply() == RadioApply::Pending);
    CHECK_EQ(r.lora.generation(), generation);
    CHECK(r.radio.frequency != next.loraFrequency);
    r.finishTx();
    CHECK(apply() == RadioApply::Applied);
    CHECK_EQ(r.radio.frequency, next.loraFrequency);
    CHECK_EQ(changes, 1u);
    CHECK(apply() == RadioApply::Applied);
    --next.loraTxPower;
    CHECK(apply() == RadioApply::Applied);
    CHECK_EQ(r.radio.power, next.loraTxPower);
    CHECK_EQ(changes, 1u);
    ++next.loraSF;
    CHECK(apply() == RadioApply::Applied);
    CHECK_EQ(changes, 2u);
    CHECK(r.send(20));
}

TEST(tx_and_back_to_rx) {
    Rig r;
    CHECK(r.send(100));
    CHECK_EQ(r.radio.sent.size(), size_t(1));
    CHECK(!r.radio.receiving);
    r.finishTx();
    CHECK(r.radio.receiving);
    CHECK(!r.lora.busy());
}

TEST(split_tx_sends_both_halves) {
    Rig r;
    CHECK(r.send(300));
    r.finishTx();
    CHECK_EQ(r.radio.sent.size(), size_t(2));
    CHECK_EQ(r.radio.sent[0].size(), size_t(255));
    CHECK_EQ(r.radio.sent[1].size(), size_t(47));
    r.finishTx();
    CHECK(r.radio.receiving);
}

TEST(rx_is_not_restarted_between_packets) {
    Rig r;
    const int receives = r.radio.receives;
    bool first = true;
    r.lora.setRawSink([&](const uint8_t* p, size_t n) {
        r.got.emplace_back(p, p + n);
        if (first) { first = false; r.radio.arrive(frame(0x20, 40)); }  // arrives while the first is delivered
    });
    r.radio.arrive(frame(0x10, 30));
    r.pass();
    r.pass();
    CHECK_EQ(r.got.size(), size_t(2));
    CHECK_EQ(r.radio.receives, receives);
}

TEST(split_rx) {
    Rig r;
    r.radio.arrive(frame(0x31, 254, 1));
    r.pass();
    CHECK(r.lora.busy());
    r.radio.arrive(frame(0x31, 60, 2));
    r.pass();
    CHECK_EQ(r.got.size(), size_t(1));
    CHECK_EQ(r.got[0].size(), size_t(314));
    CHECK(r.got[0][253] == 1 && r.got[0][254] == 2);
    CHECK(!r.lora.busy());
}

TEST(orphan_second_half_does_not_pair_with_the_next_packet) {
    Rig r;
    r.radio.arrive(frame(0x31, 60, 2));  // its first half was missed
    r.pass();
    CHECK(!r.lora.busy());
    r.radio.arrive(frame(0x31, 254, 3));  // same sequence nibble by chance
    r.pass();
    r.radio.arrive(frame(0x31, 10, 4));
    r.pass();
    CHECK_EQ(r.got.size(), size_t(1));
    CHECK_EQ(r.got[0].size(), size_t(264));
}

TEST(stale_or_interrupted_first_half_is_dropped) {
    Rig r;
    r.radio.arrive(frame(0x31, 254));
    r.pass();
    r.pass(r.lora.splitRxTimeoutMs() + 1);
    CHECK(!r.lora.busy());
    r.radio.arrive(frame(0x31, 254));
    r.pass();
    r.radio.arrive(frame(0x40, 20));  // another packet: the second half was missed
    r.pass();
    CHECK(!r.lora.busy());
    CHECK_EQ(r.got.size(), size_t(1));
    r.radio.arrive(frame(0x31, 30));
    r.pass();
    CHECK_EQ(r.got.size(), size_t(1));
}

TEST(preamble_covers_rate_and_respects_longer_saved_preferences) {
    CHECK_EQ(RnodePreamble::symbols(8, 125000, 5), 18L);
    CHECK_EQ(RnodePreamble::symbols(7, 125000, 5), 24L);
    CHECK_EQ(RnodePreamble::symbols(7, 250000, 5), 47L);
    CHECK_EQ(RnodePreamble::symbols(12, 125000, 8), 18L);
    CHECK_EQ(RnodePreamble::symbols(5, 500000, 5), 94L);
    UserSettings next;
    Rig r;
    unsigned changes = 0;
    auto apply = [&] { return applyLiveRadioSettings(r.radio, r.lora, next, true, [&] { ++changes; }); };
    CHECK(apply() == RadioApply::Applied);
    CHECK_EQ(next.loraPreamble, 18L);
    CHECK_EQ(r.radio.preamble, 24L);
    const int receives = r.radio.receives;
    CHECK(apply() == RadioApply::Applied);
    CHECK_EQ(r.radio.receives, receives);
    next.loraPreamble = 32;
    CHECK(apply() == RadioApply::Applied);
    CHECK_EQ(r.radio.preamble, 32L);
    CHECK_EQ(changes, 1u);
    next.loraCR = 6;
    CHECK(apply() == RadioApply::Applied);
    next.loraBW = 250000;
    CHECK(apply() == RadioApply::Applied);
    CHECK_EQ(changes, 3u);
    CHECK_EQ(r.radio.preamble, 47L);
}

TEST(a_different_split_sequence_releases_the_old_partial_packet) {
    Rig r;
    r.radio.arrive(frame(0x31, 254));
    r.pass();
    CHECK(r.lora.busy());
    r.radio.arrive(frame(0x41, 12));
    r.pass();
    CHECK(!r.lora.busy());
    r.radio.arrive(frame(0x31, 14));
    r.pass();
    CHECK(r.got.empty());
}

TEST(retune_waits_for_rx_and_discards_unread_old_frame) {
    Rig r;
    UserSettings next;
    unsigned changes = 0;
    auto apply = [&] { return applyLiveRadioSettings(r.radio, r.lora, next, true, [&] { ++changes; }); };
    r.radio.arrive(frame(0x31, 254, 1));
    r.pass();
    CHECK(apply() == RadioApply::Pending);
    CHECK_EQ(changes, 0u);
    r.radio.arrive(frame(0x31, 80, 2));
    r.pass();
    CHECK_EQ(r.got.size(), size_t(1));
    CHECK(r.lora.lastRxRssi() < 0);
    r.radio.arrive(frame(0x30, 50, 3));
    CHECK(apply() == RadioApply::Applied);
    CHECK_EQ(r.lora.lastRxRssi(), 0);
    r.radio.arrive(frame(0x30, 60, 4));
    r.pass();
    CHECK_EQ(r.got.size(), size_t(2));
    CHECK_EQ(r.got.back().size(), size_t(60));
}

TEST(retune_is_not_allowed_during_maintenance) {
    Rig r;
    const auto generation = r.lora.generation();
    UserSettings next;
    r.lora.beginMaintenance();
    CHECK(applyLiveRadioSettings(r.radio, r.lora, next, false, [] { CHECK(false); }) == RadioApply::Unavailable);
    CHECK_EQ(generation, r.lora.generation());
    CHECK(r.radio.frequency != next.loraFrequency);
}

int main() { return jacce_test::runAll(); }

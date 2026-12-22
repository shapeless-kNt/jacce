#include <algorithm>
#include <string>
#include <vector>

#include "ModemCmux.h"
#include "FakeModem.h"
#include "../../src/boards/tdeckmax/app/PhoneTransport.h"
#include "check.h"

using jacce::modem::Cmux;

namespace {

struct Rig : Cmux::Sink {
    std::vector<uint8_t> wire;
    std::vector<std::pair<uint8_t, std::string>> data;
    std::vector<std::pair<uint8_t, uint8_t>> ctrl;
    Cmux mux{[this](const uint8_t* d, size_t n) { wire.insert(wire.end(), d, d + n); }, *this};
    void onCmuxData(uint8_t dlci, const uint8_t* d, size_t n) override {
        data.emplace_back(dlci, std::string(reinterpret_cast<const char*>(d), n));
    }
    void onCmuxControl(uint8_t dlci, uint8_t type) override { ctrl.emplace_back(dlci, type); }
    void feed(const std::vector<uint8_t>& b) { mux.feed(b.data(), b.size()); }
};

std::vector<uint8_t> frame(uint8_t dlci, uint8_t control, const std::string& info, bool two_byte_len = false) {
    std::vector<uint8_t> h = {uint8_t(dlci << 2 | 0x01), control};
    const size_t n = info.size();
    if (two_byte_len || n > 127) {
        h.push_back(uint8_t((n & 0x7F) << 1));
        h.push_back(uint8_t(n >> 7));
    } else {
        h.push_back(uint8_t(n << 1 | 1));
    }
    std::vector<uint8_t> f = {0xF9};
    f.insert(f.end(), h.begin(), h.end());
    f.insert(f.end(), info.begin(), info.end());
    f.push_back(Cmux::fcs(h.data(), h.size()));
    f.push_back(0xF9);
    return f;
}

}

TEST(fcs_matches_esp_modem_close_down_frame) {

    const uint8_t h[3] = {0x03, 0xEF, 0x05};
    CHECK_EQ(int(Cmux::fcs(h, 3)), 0xF2);
}

TEST(sabm_and_disc_frames) {
    Rig r;
    r.mux.sabm(0);
    r.mux.sabm(1);
    r.mux.disc(2);

    const uint8_t s0[3] = {0x03, 0x3F, 0x01}, s1[3] = {0x07, 0x3F, 0x01}, d2[3] = {0x0B, 0x53, 0x01};
    const std::vector<uint8_t> want = {0xF9, 0x03, 0x3F, 0x01, Cmux::fcs(s0, 3), 0xF9,
                                       0xF9, 0x07, 0x3F, 0x01, Cmux::fcs(s1, 3), 0xF9,
                                       0xF9, 0x0B, 0x53, 0x01, Cmux::fcs(d2, 3), 0xF9};
    CHECK(r.wire == want);
}

TEST(send_sets_cr_as_initiator) {

    Rig r;
    r.mux.send(2, reinterpret_cast<const uint8_t*>("AT\r"), 3);
    const uint8_t h[3] = {0x0B, 0xEF, 0x07};
    const std::vector<uint8_t> want = {0xF9, 0x0B, 0xEF, 0x07, 'A', 'T', '\r', Cmux::fcs(h, 3), 0xF9};
    CHECK(r.wire == want);
}

TEST(send_splits_into_127_byte_uih_frames_and_round_trips) {
    Rig tx, rx;
    std::string payload(300, 'x');
    for (size_t i = 0; i < payload.size(); ++i) payload[i] = char('A' + i % 26);
    tx.mux.send(2, reinterpret_cast<const uint8_t*>(payload.data()), payload.size());

    CHECK_EQ(tx.wire.size(), size_t(300 + 3 * 6));
    rx.feed(tx.wire);
    CHECK_EQ(rx.data.size(), size_t(3));
    std::string joined;
    for (auto& d : rx.data) {
        CHECK_EQ(int(d.first), 2);
        joined += d.second;
    }
    CHECK(joined == payload);
    CHECK_EQ(rx.mux.badFrames(), 0u);
}

TEST(two_byte_length_frames_from_the_modem) {
    Rig r;
    const std::string big(1400, 'p');
    r.feed(frame(2, 0xEF, big));
    CHECK_EQ(r.data.size(), size_t(1));
    CHECK(r.data[0].second == big);
}

TEST(incomplete_data_cannot_absorb_later_call_and_sms_indications) {
    Rig r;
    r.mux.expirePartial();
    auto packet = frame(2,Cmux::kUih,std::string(1400,'x'));
    r.mux.feed(packet.data(),17);
    r.mux.expirePartial();
    r.feed(frame(1,Cmux::kUih,"RING\r\n"));
    r.mux.expirePartial();
    auto sms = frame(1,Cmux::kUih,"+CMTI: \"SM\",1\r\n");
    r.mux.feed(sms.data()+1,sms.size()-1);
    CHECK_EQ(r.mux.badFrames(),1u);
    CHECK_EQ(r.data.size(),size_t(2));
    CHECK_EQ(r.data[0].second,"RING\r\n");
    CHECK_EQ(r.data[1].second,"+CMTI: \"SM\",1\r\n");
}

TEST(short_fcs_variant_is_accepted_and_counted) {
    Rig r;
    std::vector<uint8_t> f = frame(1, 0xEF, std::string(200, 'q'));
    const uint8_t h3[3] = {f[1], f[2], f[3]};
    f[f.size() - 2] = Cmux::fcs(h3, 3);
    r.feed(f);
    CHECK_EQ(r.data.size(), size_t(1));
    CHECK_EQ(r.mux.shortFcsFrames(), 1u);
}

TEST(control_frames_and_shared_flags) {
    Rig r;

    std::vector<uint8_t> a = frame(0, 0x73, ""), b = frame(1, 0x73, ""), c = frame(2, 0x1F, "");
    std::vector<uint8_t> all(a.begin(), a.end());
    all.insert(all.end(), b.begin() + 1, b.end());
    all.insert(all.end(), c.begin(), c.end());
    r.feed(all);
    CHECK_EQ(r.ctrl.size(), size_t(3));
    CHECK_EQ(int(r.ctrl[0].second), int(Cmux::kUa));
    CHECK_EQ(int(r.ctrl[1].first), 1);
    CHECK_EQ(int(r.ctrl[2].second), int(Cmux::kDm));
}

TEST(bad_fcs_and_garbage_are_dropped_and_the_decoder_resyncs) {
    Rig r;
    std::vector<uint8_t> good = frame(1, 0xEF, "\r\nOK\r\n");
    std::vector<uint8_t> bad = good;
    bad[bad.size() - 2] ^= 0x55;
    std::vector<uint8_t> in = {'A', 'T', 0x00, 0x13};
    in.insert(in.end(), bad.begin(), bad.end());
    in.insert(in.end(), good.begin(), good.end());
    r.feed(in);
    CHECK_EQ(r.data.size(), size_t(1));
    CHECK(r.data[0].second == "\r\nOK\r\n");
    CHECK(r.mux.badFrames() >= 1u);
}

TEST(byte_by_byte_feeding) {
    Rig r;
    std::vector<uint8_t> f = frame(1, 0xFF, "+CSQ: 20,99\r\n");
    for (uint8_t b : f) r.mux.feed(&b, 1);
    CHECK_EQ(r.data.size(), size_t(1));
    CHECK(r.data[0].second == "+CSQ: 20,99\r\n");
}

TEST(oversized_length_is_rejected) {
    Rig r;
    std::vector<uint8_t> f = {0xF9, 0x05, 0xEF, 0x00, 0xFF};
    r.feed(f);
    r.feed(frame(1, 0xEF, "ok"));
    CHECK_EQ(r.data.size(), size_t(1));
    CHECK(r.mux.badFrames() >= 1u);
}

// Deliver the same fragmented AT indications across a data-channel
// disconnect, its acknowledgement and the next data open. The fake SIM
// exposes a single valid PDU. No actual dial, SIM or network is used.
TEST(inbound_notifications_interleaved_with_data_release_and_reopen) {
    using jacce::fw::phone::MuxOpening;
    using jacce::modem::ModemConfig;
    using jacce::modem::ModemState;
    using fake::L;
    struct Receiver : Cmux::Sink {
        fake::Rig& phone;
        MuxOpening channels;
        explicit Receiver(fake::Rig& p) : phone(p) {}
        void onCmuxData(uint8_t dlci, const uint8_t* bytes, size_t size) override {
            if (dlci == 1 && channels.hasAt()) phone.m->onBytes(bytes, size);
        }
        void onCmuxControl(uint8_t dlci, uint8_t type) override {
            if (type == Cmux::kUa && !channels.closedData(dlci)) channels.acknowledge(dlci);
        }
    };
    for (bool reOpen : {false,true}) for (size_t chunk : {1u,2u,7u,127u,256u,8192u}) {
        ModemConfig cfg;
        cfg.managed_standby = true;
        fake::Rig phone(nullptr, cfg);
        CHECK(phone.bootToIdle());
        phone.m->setStandby(true);
        CHECK(phone.m->requestMux());
        phone.step(2000);
        CHECK(phone.m->canParkMuxData());
        Receiver rx(phone);
        auto& ch = rx.channels;
        for (int dlci=0; dlci<3; ++dlci) {
            CHECK_EQ(ch.next(dlci),dlci);
            CHECK(ch.acknowledge(uint8_t(dlci)));
        }
        CHECK(ch.parkData(50, true, true, 0));
        if (reOpen) {
            CHECK(ch.closedData(2));
            CHECK(ch.resumeData());
            CHECK_EQ(ch.next(80),2);
        }
        phone.resp["AT+CLCC"] = L("+CLCC: 2,1,4,0,0,\"390000000000\",145,\"\"") + L("OK");
        phone.resp["AT+CMGR=3"] = L("+CMGR: 0,,28") +
            L("07917283010010F5040BC87238880900F10000993092516195800AE8329BFD4697D9EC37") + L("OK");
        std::vector<uint8_t> bytes;
        for (const auto& packet : {
                 frame(1, Cmux::kUih, "\r\n+CM"),
                 frame(2, Cmux::kUih, std::string(1400, char(0xf9)) + L("NO CARRIER")),
                 frame(1, Cmux::kUih, "TI: \"SM\",3\r\nRI"),
                 frame(2, Cmux::kUa | Cmux::kPf, ""),
                 frame(1, Cmux::kUih, "NG\r\nNO CARRIER\r\n")})
            bytes.insert(bytes.end(), packet.begin(), packet.end());
        Cmux mux([](const uint8_t*,size_t){}, rx);
        for (size_t i=0;i<bytes.size();i+=chunk)
            mux.feed(bytes.data()+i, std::min(chunk, bytes.size()-i));
        phone.step(500);
        CHECK_EQ(mux.goodFrames(),5u);
        CHECK_EQ(mux.badFrames(),0u);
        CHECK(ch.hasAt() && ch.hasData()==reOpen);
        CHECK(phone.m->state()==ModemState::Incoming);
        CHECK(!phone.uart.dtr && phone.board.rail);
        CHECK_EQ(phone.sms.stored.size(),1u);
        CHECK(phone.tr.find("STORE") >= 0);
        CHECK(phone.tr.find("TX AT+CMGD=3") > phone.tr.find("STORE"));
    }
}

int main() { return jacce_test::runAll(); }

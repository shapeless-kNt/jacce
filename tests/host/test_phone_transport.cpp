#include "../../src/boards/tdeckmax/app/PhoneTransport.h"
#include "../../src/boards/tdeckmax/app/IpcpGuard.h"
#include "check.h"

using jacce::fw::phone::DeferredData;
using jacce::fw::phone::InheritedPpp;
using jacce::fw::phone::MuxOpening;
using jacce::fw::phone::setVerified;
using Action = DeferredData::Action;

TEST(retained_probe_only_with_a_silent_first_at_and_an_existing_rail) {
    using jacce::fw::phone::RetainedProbe;
    RetainedProbe probe;
    probe.plainAt(50);
    CHECK(!probe.sendFramed(750));
    probe.arm();
    probe.plainAt(1000);
    CHECK(!probe.decode('\r'));
    CHECK(!probe.sendFramed(1500));
    probe.arm();
    probe.plainAt(UINT32_MAX-200);
    CHECK(!probe.sendFramed(298));
    CHECK(probe.sendFramed(299));
    CHECK(!probe.sendFramed(300));
    CHECK(probe.decode(0xf9));
    CHECK(probe.decode(0x07));
    probe.cancel();
    CHECK(!probe.decode(0xf9));
    probe.arm();
    CHECK(!probe.decode('O'));
    CHECK(!probe.enabled());
}

TEST(recovered_mux_retires_only_the_old_ppp_session) {
    for (bool ack : {false,true}) {
        MuxOpening m;
        m.adoptAt();
        CHECK_EQ(m.mask(),3);
        CHECK(!m.releaseOrphan(0,false));
        CHECK(!m.releaseOrphan(0,true));
        CHECK_EQ(m.next(0),-1);
        CHECK(m.resumeData());
        CHECK_EQ(m.next(0),2);
        CHECK(!m.acknowledge(1));
        CHECK(!m.releaseOrphan(0,true));
        CHECK(m.acknowledge(2));
        CHECK(m.orphan());
        CHECK(!m.releaseOrphan(0,false));
        CHECK(m.releaseOrphan(1,true));
        CHECK(!m.releaseOrphan(2,true));
        CHECK(!m.resumeData());
        CHECK(!m.closedData(1));
        CHECK(!m.acknowledge(2));
        CHECK(ack ? m.closedData(2) : m.expireClose(2001));
        CHECK(m.resumeData());
        CHECK_EQ(m.next(2010),2);
        CHECK(m.acknowledge(2));
        CHECK(m.orphan());
        m.verifiedDataPort();
        CHECK(m.hasAt() && m.hasData() && !m.orphan());
    }
}

TEST(inherited_ppp_traffic_confirms_only_the_old_channel) {
    MuxOpening m;
    m.adoptAt();
    m.observeOldData();
    CHECK_EQ(m.next(0),-1);
    CHECK(!m.parkData(0,true,true,0));
    CHECK(!m.releaseOrphan(1,false));
    CHECK(m.releaseOrphan(2,true));
    m.observeOldData();
    CHECK(!m.hasData() && m.hasAt() && m.closing());
}

TEST(inherited_port_probes_before_terminating_or_dialling) {
    using Step = InheritedPpp::Action;
    for (bool echo : {true,false}) {
        InheritedPpp p;
        MuxOpening m;
        m.adoptAt();
        m.verifiedDataPort();
        CHECK(m.orphan());
        m.observeOldData();
        CHECK(p.next(0,false) == Step::Wait);
        CHECK(p.next(50,true) == Step::Probe);
        std::string answer = echo ? "\rAT\r\r\nOK\r\n" : "\r\nNO CARRIER\r\nERROR\r\nOK\r\n";
        for (uint8_t b : answer) p.receive(&b,1);
        CHECK(p.next(70,false) == Step::Wait);
        CHECK(p.next(71,true) == Step::Ready);
        m.verifiedDataPort();
        CHECK(!m.orphan() && m.hasData());
        CHECK(!m.releaseOrphan(75,true));
    }
}

TEST(inherited_ppp_ends_once_and_requires_a_new_command_response) {
    using Step = InheritedPpp::Action;
    for (bool ready : {true,false}) {
        InheritedPpp p;
        CHECK(p.next(UINT32_MAX-499,true) == Step::Probe);
        const uint8_t noise[] = {0x7e,0xff,3,'\r','O','K','\r',0x7e};
        const uint8_t ok[] = {'\r','O','K','\r'};
        p.receive(noise,sizeof noise);
        CHECK(p.next(999,true) == Step::Wait);
        CHECK(p.next(1000,false) == Step::Wait);
        CHECK(p.next(1100,true) == Step::Terminate);
        p.receive(ok,sizeof ok);
        CHECK(p.next(5099,true,true) == Step::Wait);
        CHECK(p.next(5100,true,true) == Step::Probe);
        if (ready) p.receive(ok,sizeof ok);
        CHECK(p.next(6600,false) == Step::Wait);
        CHECK(p.next(6601,true) == (ready ? Step::Ready : Step::Escape));
        if (ready) continue;
        p.receive(ok,sizeof ok);
        CHECK(p.next(7800,true) == Step::Wait);
        CHECK(p.next(7801,true) == Step::Probe);
        CHECK(p.next(9301,true) == Step::Close);
        CHECK(p.next(9400,true) == Step::Probe);
        CHECK(p.next(10900,true) == Step::Refuse);
        CHECK(p.next(70000,true) == Step::Probe);
        p.receive(ok,sizeof ok);
        CHECK(p.next(70100,true) == Step::Ready);
    }
}

TEST(silent_reopened_port_never_becomes_a_dial_target) {
    MuxOpening m;
    m.adoptAt();
    m.observeOldData();
    m.refuseOrphan();
    CHECK(m.hasAt() && !m.hasData() && m.failed());
    m.deferDataRetry();
    CHECK(m.parked() && m.orphan() && !m.failed());
    CHECK(m.resumeData());
    CHECK_EQ(m.next(100),2);
    CHECK(m.acknowledge(2));
    CHECK(m.orphan());
}

TEST(inherited_ppp_distinguishes_echo_and_corrupt_ack_from_termination) {
    jacce::fw::phone::IpcpGuard g;
    g.feed(InheritedPpp::terminate,sizeof InheritedPpp::terminate,0);
    CHECK(!g.terminated());
    uint8_t ack[] = {0x7e,0xff,0x7d,0x23,0xc0,0x21,0x7d,0x26,0x47,0x7d,0x20,0x7d,0x24,0x5f,0x32,0x7e};
    ack[13] ^= 1;
    g.feed(ack,sizeof ack,1);
    CHECK(!g.terminated());
    ack[13] ^= 1;
    for (auto byte : ack) g.feed(&byte,1,2);
    CHECK(g.terminated() && !g.stalled());
}

TEST(max_sense_uses_only_input_bias_and_restores_both_pad_registers) {
    using jacce::fw::phone::MaxModemInputs;
    constexpr uint32_t pu=1u<<8, pd=1u<<7, ie=1u<<9;
    constexpr uint32_t both=MaxModemInputs::mask;
    // Floating, actively high, mixed levels, a transition, ambiguous
    // starting states, then a concurrent change outside the bias bits.
    for (int scenario=0; scenario<10; ++scenario) {
        const uint32_t initialRi=0x1000u | ie | (scenario==5 ? pd : pu);
        const uint32_t initialRx=0x2000u | pu | (scenario==6 ? 0u : ie);
        volatile uint32_t ri=initialRi, rx=initialRx;
        const MaxModemInputs inputs{ri,rx,pu,pd,ie};
        int elapsed=0, reads=0;
        auto sample=[&]() -> uint32_t {
            ++reads;
            if (!elapsed) return scenario==7 ? 0u : both;
            CHECK(elapsed==80 || elapsed==200);
            if (scenario==1) return both;
            if (scenario==2) return 1u<<7;
            if (scenario==3) return 1u<<11;
            if (scenario==4 && elapsed==200) return both;
            if (scenario==8 && elapsed==80) return both;
            if (scenario==9 && elapsed==200) ri=ri | 0x4000u;
            return 0;
        };
        auto delay=[&](uint32_t us) {
            CHECK_EQ(ri,(initialRi & ~pu) | pd);
            CHECK_EQ(rx,(initialRx & ~pu) | pd);
            elapsed+=int(us);
        };
        CHECK_EQ(inputs.released(sample, delay),scenario==0);
        const bool rejectedBeforeBias=scenario>=5 && scenario<=7;
        CHECK_EQ(elapsed,rejectedBeforeBias ? 0 : 200);
        CHECK_EQ(reads,scenario==7 ? 1 : rejectedBeforeBias ? 0 : 3);
        CHECK_EQ(ri,initialRi | (scenario==9 ? 0x4000u : 0u));
        CHECK_EQ(rx,initialRx);
    }
}

TEST(control_then_at_then_data_each_need_their_own_ack) {
    MuxOpening m;
    CHECK(!m.acknowledge(0));
    CHECK_EQ(m.next(10), 0);
    CHECK(!m.acknowledge(1));
    CHECK(!m.acknowledge(255));
    CHECK(m.acknowledge(0));
    CHECK_EQ(m.mask(), 1);
    CHECK(!m.acknowledge(0));
    CHECK(!m.hasAt());
    CHECK_EQ(m.next(11), 1);
    CHECK(!m.acknowledge(2));
    CHECK(m.acknowledge(1));
    CHECK(m.hasAt());
    CHECK_EQ(m.mask(), 3);
    CHECK(!m.hasData());
    CHECK_EQ(m.next(12), 2);
    CHECK(m.acknowledge(2));
    CHECK(m.hasData());
    CHECK_EQ(m.mask(), 7);
    CHECK_EQ(m.next(100000), -1);
    CHECK(!m.failed());
}

TEST(control_retry_crosses_millis_wrap_and_at_failure_is_bounded) {
    MuxOpening m;
    uint32_t now = UINT32_MAX - 100;
    CHECK_EQ(m.next(now), 0);
    CHECK_EQ(m.next(now + 499), -1);
    now += 500;
    CHECK_EQ(m.next(now), 0);
    CHECK(m.acknowledge(0));
    for (unsigned i = 0; i < 3; ++i) {
        CHECK_EQ(m.next(now), 1);
        CHECK(!m.failed());
        now += 500;
    }
    CHECK_EQ(m.next(now), -1);
    CHECK(m.failed());
    CHECK(!m.hasAt());
    CHECK(!m.acknowledge(1));
    CHECK_EQ(m.next(now + 500), -1);
}

TEST(data_timeout_preserves_at_channel) {
    MuxOpening m;
    CHECK_EQ(m.next(0), 0);
    CHECK(m.acknowledge(0));
    CHECK_EQ(m.next(1), 1);
    CHECK(m.acknowledge(1));
    CHECK_EQ(m.next(2), 2);
    CHECK_EQ(m.next(502), 2);
    CHECK_EQ(m.next(1002), 2);
    CHECK_EQ(m.next(1502), -1);
    CHECK(m.failed());
    CHECK(m.hasAt());
    CHECK(!m.hasData());
}

TEST(cmux_idle_only_closes_data_and_requires_fresh_ack) {
    for (bool lost : {false,true}) {
        MuxOpening m;
        for (int i=0; i<=2; ++i) {
            CHECK_EQ(m.next(i), i);
            CHECK(m.acknowledge(uint8_t(i)));
        }
        uint32_t t=UINT32_MAX-4000;
        CHECK(!m.parkData(t-30000, true, true, 10000));
        CHECK(!m.parkData(t-1000, false, true, 10000));
        CHECK(!m.parkData(t, true, true, 10000));
        for (int i=1; i<=10; ++i)
            CHECK(!m.parkData(t+i*1000u, true, i%3!=0 && i<10, 10000));
        t+=10001;
        CHECK(m.parkData(t, true, true, 10000));
        CHECK(m.hasAt() && !m.hasData() && m.closing());
        CHECK_EQ(m.mask(),3);
        CHECK(!m.closedData(0) && !m.closedData(1));
        CHECK(!m.resumeData());
        CHECK_EQ(m.next(t+1000),-1);
        CHECK(!m.expireClose(t+1999));
        CHECK(!m.confirmedPark());
        if (lost) CHECK(m.expireClose(t+2000));
        else CHECK(m.closedData(2));
        CHECK_EQ(m.confirmedPark(),!lost);
        CHECK(!m.acknowledge(2));
        CHECK(m.hasAt() && !m.hasData() && m.parked());
        CHECK_EQ(m.next(t+100000),-1);
        CHECK(m.resumeData());
        CHECK(!m.confirmedPark());
        CHECK_EQ(m.next(t+100001),2);
        CHECK(!m.acknowledge(1));
        CHECK(m.acknowledge(2) && m.hasAt() && m.hasData());
    }
}

TEST(data_reopen_failure_allows_a_later_attempt_without_switching_at) {
    MuxOpening m;
    for (int i=0; i<2; ++i) {
        CHECK_EQ(m.next(i),i);
        CHECK(m.acknowledge(uint8_t(i)));
    }
    for (int i=0; i<3; ++i) CHECK_EQ(m.next(10+i*500),2);
    CHECK_EQ(m.next(1510),-1);
    CHECK(m.failed() && m.hasAt());
    m.deferDataRetry();
    CHECK(m.parked() && m.hasAt() && !m.failed());
    CHECK(m.resumeData());
    CHECK_EQ(m.next(9000),2);
    CHECK(m.acknowledge(2));
    CHECK(m.hasAt() && m.hasData());
}

TEST(plain_uart_until_data_requested_and_no_switch_during_call) {
    DeferredData d;
    CHECK(d.next(1, true, false, false, false) == Action::Wait);
    d.requestUp(2);
    CHECK(d.next(2, false, false, false, false) == Action::Wait);
    CHECK(d.next(3, true, false, false, false) == Action::Negotiate);
    d.negotiated();
    CHECK(d.next(4, true, true, false, false) == Action::Wait);
    CHECK(d.next(5, true, true, false, true) == Action::Wait);
    CHECK(d.next(6, true, false, true, false) == Action::Wait);
    CHECK(d.next(7, false, false, true, true) == Action::Wait);
    CHECK(d.next(8, true, false, true, true) == Action::Dial);
    d.submitted(Action::Dial);
    CHECK(!d.pending());
    CHECK(d.next(9, true, false, true, true) == Action::Wait);
}

TEST(no_delayed_dial_after_data_is_turned_off) {
    DeferredData d;
    d.requestUp(0);
    d.negotiated();
    d.cancelUp();
    CHECK(!d.pending());
    CHECK(d.next(1, true, false, true, true) == Action::Wait);
    d.requestPdp(2, "example.net");
    d.requestUp(3);
    d.cancelUp();
    CHECK(d.next(4, true, false, true, true) == Action::Configure);
    CHECK_EQ(d.apn(), "example.net");
    d.submitted(Action::Configure);
    CHECK(d.next(5, true, false, true, true) == Action::Wait);
}

TEST(configure_context_before_dial_and_timeout_without_replaying) {
    DeferredData d;
    d.requestUp(100);
    d.requestPdp(101, "apn");
    CHECK(d.next(102, true, false, true, true) == Action::Configure);
    d.submitted(Action::Configure);
    CHECK(d.wantsUp());
    CHECK(d.next(103, false, false, true, true) == Action::Wait);
    CHECK(d.next(104, true, false, true, true) == Action::Dial);
    d.clear();
    d.requestUp(UINT32_MAX - 9);
    CHECK(d.next(29989, false, false, false, false) == Action::Wait);
    CHECK(d.next(29990, false, false, false, false) == Action::Cancel);
    d.clear();
    d.requestUp(30000);
    d.negotiated();
    CHECK(d.next(30001, true, false, false, false) == Action::Cancel);
}

TEST(expander_requires_readback_and_retries_only_the_selected_output) {
    struct Io {
        uint16_t bits = 1u << 7;
        unsigned writes = 0;
        bool set(uint8_t pin, bool on) {
            if (++writes == 1) return false;
            if (writes > 2) {
                if (on) bits |= 1u << pin;
                else bits &= ~(1u << pin);
            }
            return true;
        }
        bool readOutputs(uint16_t& out) {
            out = bits;
            return writes <= 4;
        }
    } io;
    CHECK(setVerified(io, 10, true));
    CHECK_EQ(io.writes, 3u);
    CHECK_EQ(io.bits, (1u << 10) | (1u << 7));
    CHECK(setVerified(io, 10, false));
    CHECK_EQ(io.bits, 1u << 7);
    CHECK(!setVerified(io, 6, true));
    CHECK_EQ(io.writes, 7u);
}

TEST(binary_sms_round_trips_all_octets_in_the_json_field) {
    std::string bytes;
    for (unsigned i = 0; i < 256; ++i) bytes.push_back(char(i));
    const auto hex = jacce::fw::phone::binarySmsHex(bytes);
    CHECK_EQ(hex.size(), size_t(512));
    for (unsigned i = 0; i < 256; ++i) {
        char expected[3];
        std::snprintf(expected, sizeof expected, "%02X", i);
        CHECK_EQ(hex.substr(2*i, 2), expected);
    }
}

TEST(foreground_phone_activity_postpones_background_mux_even_at_millis_wrap) {
    jacce::fw::phone::TelephonyActivity activity;
    CHECK(!activity.recent(0));
    activity.note(UINT32_MAX-9);
    CHECK(activity.recent(2989));
    CHECK(!activity.recent(2990));
    CHECK(!activity.recent(0)); // previously expired observations stay expired
    activity.note(3000);
    activity.note(4000);
    CHECK(activity.recent(6999));
    CHECK(!activity.recent(7000));
}

namespace {
using jacce::fw::phone::IpcpGuard;
// Golden PPP frames, FCS calculated independently with binascii.crc_hqx
// and reflected bits. Exercise ACFC, escaped flags and split escape pairs.
constexpr uint8_t nak[] = {0x7e, 0xff, 0x7d, 0x23, 0x80, 0x21, 0x7d, 0x23, 0x7d, 0x5e, 0x7d, 0x20, 0x7d,
    0x2a, 0x7d, 0x23, 0x7d, 0x26, 0xc0, 0x7d, 0x20, 0x7d, 0x22, 0x7d, 0x21, 0x5b,
    0x7d, 0x31, 0x7e};
constexpr uint8_t rej[] = {0x7e, 0x80, 0x21, 0x7d, 0x24, 0x7d, 0x5d, 0x7d, 0x20, 0x7d, 0x2a, 0x7d, 0x23,
    0x7d, 0x26, 0xc0, 0x7d, 0x20, 0x7d, 0x22, 0x7d, 0x21, 0xd7, 0xed, 0x7e};
constexpr uint8_t ack[] = {0x7e, 0xff, 0x7d, 0x23, 0x80, 0x21, 0x7d, 0x22, 0x7d, 0x5e, 0x7d, 0x20, 0x7d,
    0x2a, 0x7d, 0x23, 0x7d, 0x26, 0xc0, 0x7d, 0x20, 0x7d, 0x22, 0x7d, 0x21, 0x7c,
    0x3d, 0x7e};
constexpr uint8_t ipv6[] = {0x7e, 0x80, 0x57, 0x7d, 0x24, 0x7d, 0x5d, 0x7d, 0x20, 0x7d, 0x2a, 0x7d, 0x23,
    0x7d, 0x26, 0xc0, 0x7d, 0x20, 0x7d, 0x22, 0x7d, 0x21, 0x6a, 0x46, 0x7e};
constexpr uint8_t lcp[] = {0x7e, 0xff, 0x7d, 0x23, 0xc0, 0x21, 0x7d, 0x24, 0x7d, 0x5d, 0x7d, 0x20, 0x7d,
    0x2a, 0x7d, 0x23, 0x7d, 0x26, 0xc0, 0x7d, 0x20, 0x7d, 0x22, 0x7d, 0x21, 0xc9,
    0x54, 0x7e};
constexpr uint8_t badLength[] = {0x7e, 0x80, 0x21, 0x7d, 0x24, 0x7d, 0x5d, 0x7d, 0x20, 0x7d, 0x2c, 0x7d, 0x23,
    0x7d, 0x26, 0xc0, 0x7d, 0x20, 0x7d, 0x22, 0x7d, 0x21, 0x7d, 0x3a, 0xb5, 0x7e};
}

TEST(ipcp_guard_requires_a_burst_of_valid_negative_replies) {
    IpcpGuard guard;
    for (unsigned i = 0; i < IpcpGuard::limit; ++i) {
        CHECK(!guard.stalled());
        const uint32_t now = UINT32_MAX - 100u + i * 8;
        if (i % 2) guard.feed(rej, sizeof rej, now);
        else for (auto byte : nak) guard.feed(&byte, 1, now);
    }
    CHECK(guard.stalled());
    guard.feed(ack, sizeof ack, 200);
    CHECK(!guard.stalled());
}

TEST(ipcp_guard_ignores_noise_other_protocols_and_delayed_replies) {
    IpcpGuard guard;
    for (unsigned i = 0; i < 100; ++i) {
        const auto now = i * IpcpGuard::windowMs;
        guard.feed(nak, sizeof nak, now);
        for (unsigned j = 0; j < IpcpGuard::limit; ++j) {
            guard.feed(ipv6, sizeof ipv6, now);
            guard.feed(lcp, sizeof lcp, now);
            guard.feed(badLength, sizeof badLength, now);
            guard.feed(rej, sizeof rej - 2, now);
            guard.feed(rej + sizeof rej - 1, 1, now);
        }
        CHECK(!guard.stalled());
    }
}

TEST(modem_rx_bursts_leave_time_for_idle_without_periodic_wakes) {
    constexpr uint32_t start = UINT32_MAX - 5;
    jacce::fw::phone::ModemWorkSlice slice(start);
    for (uint32_t i = 0; i <= 160; ++i) {
        slice.resumed(start + i, start + i);
        CHECK_EQ(slice.due(start + i), i > 0 && i % 16 == 0);
    }
    slice.resumed(160, 10160);
    CHECK(!slice.due(10160));
    CHECK(!slice.due(10175));
    CHECK(slice.due(10176));
}

TEST(max_ring_window_bounds_stuck_level_without_reviving_old_edges) {
    for (uint32_t t : {0u, UINT32_MAX-1500u}) {
        jacce::fw::phone::RingWindow ring;
        CHECK_EQ(ring.releasePollMs(t,true),20u);
        CHECK(!ring.recent(t));
        ring.edge(t);
        unsigned checks=0;
        for(uint32_t dt=0;dt<15000;){
            CHECK_EQ(ring.recent(t+dt),dt<3000);
            CHECK_EQ(ring.releasePollMs(t+dt,false),20u);
            const auto retry=ring.releasePollMs(t+dt,true);
            CHECK_EQ(retry,dt<3000?20u:80u);
            dt+=retry;
            ++checks;
        }
        CHECK_EQ(checks,300u);
        CHECK(!ring.recent(t+1));
        ring.edge(t+1);
        CHECK(ring.recent(t+3000));
        CHECK(!ring.recent(t+3001));
        ring.edge(t+3500);
        ring.edge(t+6400);
        CHECK(ring.recent(t+9400-1));
        CHECK(!ring.recent(t+9400));
        ring={};
        CHECK_EQ(ring.releasePollMs(t+10000,true),20u);
    }
}

int main() { return jacce_test::runAll(); }

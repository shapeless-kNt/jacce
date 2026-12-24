#include "FakeModem.h"
#include "check.h"

#include <algorithm>
#include <string>

using namespace jacce::modem;
using fake::L;
using fake::Rig;

namespace {
long sent(const Rig& r, const std::string& command) {
    return std::count(r.uart.cmds.begin(), r.uart.cmds.end(), command);
}

ModemEvent latest(const Rig& r) {
    auto calls = r.events.of(ModemEvent::Type::Call);
    return calls.empty() ? ModemEvent{} : calls.back();
}

std::string voiceStatus(const Rig& r) {
    std::string result;
    for (const auto& event : r.events.of(ModemEvent::Type::Diagnostics))
        if (event.id == 2) result = event.text;
    return result;
}

constexpr const char* number = "+390000000000";
constexpr const char* atd = "ATD+390000000000;";
constexpr const char* mt = "+CLCC: 2,1,4,0,0,\"390000000000\",145,\"\"";
constexpr const char* mo = "+CLCC: 1,0,0,0,0,\"+390000000000\",145,\"\"";
}

TEST(call_reporting_initialized_and_initial_list_recovered) {
    Rig r;
    r.resp["AT+CLCC"] = L(mt) + L("OK");
    r.m->start();
    r.step(2250);
    CHECK_EQ(sent(r, "ATS0=000"), 1);
    CHECK_EQ(sent(r, "AT+CLCC=1"), 1);
    CHECK(r.m->state() == ModemState::Incoming);
    CHECK_EQ(latest(r).number, std::string(number));
    CHECK(!r.board.audio && !sent(r, "ATA"));
}

TEST(ri_wakes_uart_and_recovers_lost_ring) {
    Rig r;
    CHECK(r.bootToIdle());
    r.step(2500);
    CHECK(r.uart.dtr);
    r.resp["AT+CLCC"] = L(mt) + L("OK");
    r.m->onRingIndicator();
    CHECK(!r.uart.dtr);
    CHECK(r.m->state() == ModemState::Idle);
    r.step(250);
    CHECK(r.m->state() == ModemState::Incoming);
    CHECK_EQ(latest(r).number, std::string(number));
    CHECK(!r.board.audio);
}

TEST(ri_without_voice_is_not_a_call) {
    Rig r;
    CHECK(r.bootToIdle());
    r.resp["AT+CLCC"] = L("+CLCC: 3,1,4,1,0") + L("OK");
    r.m->onRingIndicator();
    r.step(300);
    r.feed(L("+CRING: FAX") + L("+CRING: ASYNC"));
    CHECK(r.m->state() == ModemState::Idle);
    CHECK(!sent(r, "ATA"));
}

TEST(extended_ring_fragmentation_without_caller_id) {
    Rig r;
    r.resp["AT+CLCC=1"] = L("ERROR");
    r.resp["AT+CLIP=1"] = L("ERROR");
    CHECK(r.bootToIdle());
    for (char c : L("+CRING: VOICE")) r.feed(std::string(1, c));
    CHECK(r.m->state() == ModemState::Incoming);
    CHECK(latest(r).number.empty());
    CHECK(r.m->answer());
    r.step(50);
    CHECK_EQ(sent(r, "ATA"), 1);
    CHECK(r.m->state() == ModemState::Active && r.board.audio);
}

TEST(clip_recovers_international_calling_prefix) {
    Rig r;
    CHECK(r.bootToIdle());
    r.feed(L("+CLIP: \"390000000000\",145,,,,0"));
    CHECK_EQ(latest(r).number, std::string(number));
}

TEST(unsolicited_call_status_ringing_answer_hangup) {
    Rig r;
    CHECK(r.bootToIdle());
    r.feed(L(mt) + L("RING") + L(mt));
    CHECK(r.m->state() == ModemState::Incoming);
    CHECK_EQ(latest(r).number, std::string(number));
    CHECK_EQ(sent(r, "ATA"), 0);
    CHECK(r.m->answer());
    r.step(100);
    CHECK(r.m->state() == ModemState::Active);
    r.feed(L("+CLCC: 1,1,6,0,0"));
    CHECK(r.m->state() == ModemState::Active);
    r.feed(L("+CLCC: 2,1,6,0,0"));
    CHECK(r.m->state() == ModemState::Idle && !r.board.audio);
    CHECK(latest(r).end_reason == CallEndReason::Remote);
}

TEST(unsolicited_dial_status_keeps_id_and_handles_hold_resume) {
    Rig r;
    CHECK(r.bootToIdle());
    CHECK(r.m->dial(number));
    r.step(100);
    r.feed(L("+CLCC: 1,0,3,0,0"));
    CHECK(latest(r).call_phase == CallPhase::Alerting);
    r.feed(L(mo));
    CHECK(r.m->state() == ModemState::Active);
    r.feed(L("+CLCC: 1,0,1,0,0"));
    CHECK(latest(r).call_phase == CallPhase::Held);
    r.feed(L(mo));
    CHECK(latest(r).call_phase == CallPhase::Active);
    r.feed(L("+CLCC: 1,0,6,0,0"));
    CHECK(r.m->state() == ModemState::Idle && !r.board.audio);
    CHECK_EQ(sent(r, atd), 1);
}

TEST(multiple_clcc_rows_follow_tracked_call) {
    Rig r;
    CHECK(r.bootToIdle());
    CHECK(r.m->dial(number));
    r.resp["AT+CLCC"] = L("+CLCC: 2,1,5,0,0") + L(mo) + L("OK");
    r.step(2400);
    CHECK(r.m->state() == ModemState::Active);
    r.resp["AT+CLCC"] = L("+CLCC: 1,0,0") + L("OK");
    r.step(2400);
    CHECK(r.m->state() == ModemState::Active);
}

TEST(rejected_hangup_does_not_hide_live_call) {
    Rig r;
    CHECK(r.bootToIdle());
    CHECK(r.m->dial(number));
    r.step(50);
    r.feed(L("VOICE CALL: BEGIN"));
    r.resp["AT+CLCC"] = L(mo) + L("OK");
    r.resp["AT+CHUP"] = L("+CME ERROR: 3");
    CHECK(r.m->hangUp());
    r.step(300);
    CHECK(r.m->state() == ModemState::Active && r.board.audio);
    r.resp["AT+CHUP"] = L("NO CARRIER") + L("OK");
    CHECK(r.m->hangUp());
    r.step(300);
    CHECK(r.m->state() == ModemState::Idle && !r.board.audio);
    CHECK(latest(r).end_reason == CallEndReason::LocalHangup);
}

TEST(cancel_answer_before_wake_even_if_reject_fails) {
    Rig r;
    CHECK(r.bootToIdle());
    r.step(2500);
    r.feed(L("RING"));
    r.resp["AT+CHUP"] = L("ERROR");
    r.resp["AT+CLCC"] = L(mt) + L("OK");
    CHECK(r.m->answer());
    CHECK(r.m->hangUp());
    r.step(300);
    CHECK(!sent(r, "ATA"));
    CHECK(r.m->state() == ModemState::Incoming);
    CHECK(!r.board.audio);
}

TEST(dial_routes_early_audio_even_if_the_final_result_is_delayed) {
    Rig r;
    CHECK(r.bootToIdle());
    r.resp[atd] = "";
    CHECK(r.m->dial(number));
    r.step(100);
    CHECK(r.board.audio);
    CHECK(r.tr.find("AUDIO ON") >= 0 && r.tr.find("AUDIO ON") < r.tr.find(std::string("TX ") + atd));
    r.feed(L("+CME ERROR: 30"));
    CHECK(!r.board.audio);
    CHECK_EQ(sent(r, atd), 1);
}

TEST(failed_dial_asks_for_cause_without_redial) {
    Rig r;
    CHECK(r.bootToIdle());
    r.resp[atd] = L("+CME ERROR: 30");
    r.resp["AT+CEER"] = L("+CEER: \"31 Normal unspecified\"") + L("OK");
    CHECK(r.m->dial(number));
    r.step(500);
    CHECK_EQ(sent(r, "AT+CEER"), 1);
    CHECK_EQ(sent(r, atd), 1);
    CHECK(latest(r).end_reason == CallEndReason::Failed);
    bool report = false;
    for (const auto& e : r.events.of(ModemEvent::Type::Warning))
        if (e.text.find("Normal unspecified") != std::string::npos) report = true;
    CHECK(report);
    CHECK_EQ(voiceStatus(r), std::string("ATD CME 30 / CEER 31"));
}

TEST(no_carrier_before_setup_is_failed_not_connected) {
    Rig r;
    CHECK(r.bootToIdle());
    r.resp[atd] = L("OK") + L("NO CARRIER");
    CHECK(r.m->dial(number));
    r.step(100);
    CHECK(latest(r).end_reason == CallEndReason::Failed);
    CHECK_EQ(sent(r, atd), 1);
}

TEST(timeout_does_not_hide_a_live_call_or_dial_again) {
    ModemConfig cfg;
    cfg.dial_timeout_ms = 500;
    Rig r(nullptr, cfg);
    CHECK(r.bootToIdle());
    r.resp[atd] = "";
    r.resp["AT+CLCC"] = L(mo) + L("OK");
    CHECK(r.m->dial(number));
    r.step(1000);
    CHECK(r.m->state() == ModemState::Active && r.board.audio);
    CHECK_EQ(sent(r, atd), 1);
}

TEST(voice_call_announcement_variants) {
    int32_t duration = -1;
    CHECK(at::parseVoiceCall("VOICE CALL:BEGIN", duration) == at::VoiceCall::Begin);
    CHECK(at::parseVoiceCall("VOICE CALL: END: 01:02:03", duration) == at::VoiceCall::End);
    CHECK_EQ(duration, 3723);
    CHECK(at::parseVoiceCall("VOICE CALL:END:000008", duration) == at::VoiceCall::End);
    CHECK_EQ(duration, 8);
    CHECK(at::parseVoiceCall("VOICE CALL: ENDING", duration) == at::VoiceCall::None);
}

TEST(a76xx_output_gain_when_clvl_unsupported) {
    Rig r;
    r.resp["AT+CLVL=?"] = L("ERROR");
    r.resp["AT+COUTGAIN=?"] = L("+COUTGAIN: (0-7)") + L("OK");
    r.resp["AT+COUTGAIN?"] = L("+COUTGAIN: 4") + L("OK");
    CHECK(r.bootToIdle());
    CHECK(r.m->dial(number));
    r.step(50);
    r.feed(L("VOICE CALL: BEGIN"));
    r.step(50);
    CHECK_EQ(sent(r, "AT+COUTGAIN?"), 1);
    CHECK_EQ(sent(r, "AT+COUTGAIN=4"), 0);
    CHECK(r.m->setVolume(5));
    r.step(50);
    CHECK_EQ(sent(r, "AT+COUTGAIN=7"), 1);
}

TEST(wake_loss_retries_only_the_harmless_probe) {
    ModemConfig cfg;
    cfg.probe_after_sleep = true;
    Rig r(nullptr, cfg);
    CHECK(r.bootToIdle());
    r.step(2500);
    int probes = 0;
    r.hook = [&](const std::string& cmd) -> std::optional<std::string> {
        if (cmd == "AT" && ++probes == 1) return std::string();
        return {};
    };
    CHECK(r.m->dial(number));
    r.step(500);
    CHECK_EQ(sent(r, atd), 0);
    r.step(800);
    CHECK_EQ(probes, 2);
    CHECK_EQ(sent(r, atd), 1);
}

TEST(mute_control_only_acknowledges_success_and_does_not_leak_between_calls) {
    Rig r;
    CHECK(r.bootToIdle());
    CHECK(r.m->dial(number));
    r.step(100);
    r.feed(L("VOICE CALL: BEGIN"));
    r.resp["AT+CMUT=1"] = L("ERROR");
    CHECK(r.m->setMute(true));
    r.step(100);
    CHECK(r.events.hasWarning(Warning::MuteFailed));
    CHECK(!r.events.hasWarning(Warning::MuteApplied));
    r.resp["AT+CMUT=1"] = L("OK");
    CHECK(r.m->setMute(true));
    r.step(100);
    CHECK(r.events.hasWarning(Warning::MuteApplied));
    r.feed(L("NO CARRIER"));
    CHECK(r.m->dial(number));
    r.step(100);
    r.feed(L("VOICE CALL: BEGIN"));
    r.step(100);
    CHECK_EQ(sent(r, "AT+CMUT=0"), 1);
}

TEST(ims_unregistered_and_delayed_cs_fallback_do_not_end_dial) {
    Rig r;
    r.resp["AT+CIREG?"] = L("+CIREG: 0,0") + L("OK");
    CHECK(r.bootToIdle());
    CHECK(r.m->dial(number));
    r.step(100);
    CHECK_EQ(voiceStatus(r), std::string("ATD OK"));
    r.feed(L("+CEREG: 2") + L("+CREG: 2"));
    r.step(8500);
    CHECK(r.m->state() == ModemState::Outgoing);
    CHECK(latest(r).call_phase == CallPhase::Dialing);
    r.feed(L("+CREG: 1"));
    r.resp["AT+CLCC"] = L("+CLCC: 1,0,3,0,0") + L(mo) + L("OK");
    r.step(2000);
    CHECK(r.m->state() == ModemState::Active && r.board.audio);
    CHECK_EQ(sent(r, atd), 1);
    CHECK_EQ(r.board.pulses, 0);
    CHECK_EQ(r.tr.find("RAIL OFF"), -1L);
}

TEST(voice_handover_preserves_same_peer_and_ignores_old_leg_release) {
    Rig r;
    CHECK(r.bootToIdle());
    CHECK(r.m->dial(number));
    r.resp["AT+CLCC"] = L(mo) + L("OK");
    r.step(12500);
    CHECK(r.m->state() == ModemState::Active);
    r.feed(L("+CEREG: 2") + L("+CREG: 2"));
    r.resp["AT+CLCC"] = L("OK");
    r.step(6500);
    CHECK(r.m->state() == ModemState::Active && r.board.audio);
    r.feed(L("+CREG: 1") + L("+CLCC: 2,0,0,0,0,\"390000000000\",145") +
           L("+CLCC: 1,0,6,0,0"));
    CHECK(r.m->state() == ModemState::Active && r.board.audio);
    r.feed(L("+CLCC: 2,0,6,0,0"));
    CHECK(r.m->state() == ModemState::Idle && !r.board.audio);
    CHECK_EQ(sent(r, atd), 1);
    CHECK_EQ(r.tr.find("RAIL OFF"), -1L);
}

namespace {
struct LossTransport final : ModemTransport {
    explicit LossTransport(fake::Uart& port) : io(port) {}
    fake::Uart& io;
    uint32_t epoch = 0;
    unsigned detaches = 0;
    bool safe = true;
    bool enterMux() override { return io.enterMux(); }
    void setDtr(bool high) override { io.setDtr(high); }
    void write(const uint8_t* d, size_t n) override { io.write(d, n); }
    uint32_t muxRxEpoch() const override { return epoch; }
    bool leaveMuxAfterLoss() override { ++detaches; return safe; }
};

struct LossRig : Rig {
    LossTransport transport{uart};
    LossRig() {
        cfg.auto_pdp = cfg.managed_standby = cfg.guard_manual_restart = true;
        cfg.recovery_pulse_ms = 200;
        cfg.restart_off_ms = 2300;
        cfg.pwrkey_pulse_ms = 50;
        m = std::make_unique<Modem>(ModemDeps{transport, clock, board, sms, *sim, events, nullptr}, cfg);
        resp["AT+CGMM"] = L("A7682E") + L("OK");
        resp["AT+CGDCONT?"] = L("+CGDCONT: 1,\"IPV4V6\",\"saved.example\",\"\",0,0,,,,") + L("OK");
        resp["AT+CNMP?"] = L("+CNMP: 2") + L("OK");
        resp["AT+CEMODE?"] = L("+CEMODE: 2") + L("OK");
        resp["AT+CIREG?"] = L("+CIREG: 2,0,0") + L("OK");
        CHECK(bootToIdle());
        CHECK(m->requestMux());
        step(1200);
        CHECK(m->muxReady());
    }

    void silentClcc(bool ppp, int phase = 2) {
        if (ppp) CHECK(m->holdAwake(true));
        CHECK(m->dial(number));
        step(100);
        CHECK_EQ(sent(*this, atd), 1);
        feed(L("+CLCC: 1,0," + std::to_string(phase) + ",0,0"));
        serve();
        board.lines_low = true;
        powered = false;
        const auto before = sent(*this, "AT+CLCC");
        for (int i = 0; i < 500 && sent(*this, "AT+CLCC") == before; ++i) step(10);
        CHECK_EQ(sent(*this, "AT+CLCC"), before + 1);
        CHECK_EQ(uart.cmds.back(), std::string("AT+CLCC"));
    }
};
}

TEST(cmux_silent_fallback_confirms_loss_before_detach_without_redial_or_sms_replay) {
    for (bool ppp : {false, true}) {
        LossRig r;
        r.silentClcc(ppp);
        const auto mark = r.uart.cmds.size();
        CHECK(r.m->sendSms(number, "queued", 7));
        r.step(11400);
        CHECK(r.cmdsFrom(mark) == (std::vector<std::string>{"AT", "AT"}));
        CHECK_EQ(r.board.sense_count, 3);
        CHECK(r.m->error() == ErrorReason::Unresponsive);
        CHECK_EQ(r.m->msUntilNextWork(), r.cfg.reg_poll_ms);
        CHECK_EQ(r.events.of(ModemEvent::Type::SmsSendFailed).size(), 1u);
        r.step(r.cfg.reg_poll_ms);
        CHECK_EQ(r.transport.detaches, 0u);
        CHECK_EQ(r.board.sense_count, 4);
        r.needs_pwrkey = ppp;
        r.powered = true;
        r.step(5000);
        CHECK_EQ(r.transport.detaches, 1u);
        CHECK(!r.m->muxReady() && r.m->state() == ModemState::Idle);
        CHECK_EQ(r.board.pulses, int(ppp));
        CHECK_EQ(sent(r, atd), 1);
        CHECK_EQ(r.tr.find("RAIL OFF"), -1L);
        CHECK(std::none_of(r.uart.cmds.begin(), r.uart.cmds.end(),
                           [](const std::string& c) { return c.rfind("AT+CMGS=", 0) == 0; }));
    }
}

TEST(cmux_fallback_vetoes_detach_on_other_traffic_late_ring_or_busy_writer) {
    for (int veto = 0; veto < 5; ++veto) {
        LossRig r;
        r.silentClcc(true);
        if (veto == 0) ++r.transport.epoch;
        if (veto == 1) r.board.lines_low = false;
        r.step(11400 + r.cfg.reg_poll_ms);
        if (veto == 2) ++r.transport.epoch;
        if (veto == 3) r.transport.safe = false;
        if (veto == 4) r.feed(L("RING"));
        r.step(1000);
        CHECK_EQ(r.transport.detaches, veto == 3 ? 1u : 0u);
        CHECK_EQ(sent(r, atd), 1);
        CHECK(r.board.rail && !r.board.key && !r.board.pulses && r.m->muxReady());
        if (veto == 4) CHECK(r.m->state() == ModemState::Incoming);
    }
}

TEST(cmux_alerting_and_connected_calls_never_arm_early_transport_recovery) {
    for (int phase : {3, 0}) {
        LossRig r;
        r.silentClcc(true, phase);
        r.step(15000);
        CHECK_EQ(r.transport.detaches, 0u);
        CHECK_EQ(r.board.sense_count, 0);
        CHECK(r.board.rail && !r.board.key && !r.board.pulses && r.board.audio);
        CHECK(r.m->state() == (phase ? ModemState::Outgoing : ModemState::Active));
    }
}

TEST(cmux_matching_call_urc_during_last_probe_survives_missing_at_final) {
    for (int phase : {3, 0}) {
        LossRig r;
        r.silentClcc(true);
        r.step(10200);
        CHECK_EQ(r.uart.cmds.back(), std::string("AT"));
        r.feed(L("+CLCC: 1,0," + std::to_string(phase) + ",0,0"));
        r.step(1500);
        CHECK(r.m->state() == (phase ? ModemState::Outgoing : ModemState::Active));
        CHECK(r.m->muxReady() && r.board.audio && !r.board.pulses);
        CHECK_EQ(r.transport.detaches, 0u);
        CHECK_EQ(sent(r, atd), 1);
    }
}

TEST(framed_reboot_banner_reprobes_the_existing_cmux_without_a_second_power_cycle) {
    LossRig r;
    CHECK(r.m->dial(number));
    r.step(100);
    CHECK_EQ(sent(r, atd), 1);
    r.feed(L("RDY"));
    CHECK(!r.m->muxReady() && !r.board.audio);
    r.step(2000);
    CHECK(r.m->state() == ModemState::Idle && r.m->muxReady());
    CHECK_EQ(sent(r, atd), 1);
    CHECK_EQ(sent(r, "AT+CMUX=0"), 1);
    CHECK_EQ(sent(r, "AT+CATR=4"), 2);
    CHECK_EQ(r.transport.detaches, 0u);
    CHECK_EQ(r.tr.find("RAIL OFF"), -1L);
    CHECK(!r.board.pulses);
}

TEST(ambiguous_packet_disconnect_on_cmux_is_checked_against_voice) {
    Rig r;
    CHECK(r.bootToIdle());
    CHECK(r.m->requestMux());
    r.step(500);
    CHECK(r.m->dial(number));
    r.step(50);
    r.feed(L(mo));
    const auto polls = sent(r, "AT+CLCC");
    r.resp["AT+CLCC"] = L(mo) + L("OK");
    r.feed(L("NO CARRIER"));
    r.step(300);
    CHECK_EQ(sent(r, "AT+CLCC"), polls + 1);
    CHECK(r.m->state() == ModemState::Active && r.board.audio);
    r.feed(L("VOICE CALL: END: 000020"));
    CHECK(r.m->state() == ModemState::Idle && !r.board.audio);
}

TEST(cmux_packet_disconnect_before_incoming_voice_index_checks_clcc) {
    for (const char* first : {"RING", "+CLIP: \"390000000000\",145,,,,0"}) {
        Rig r;
        CHECK(r.bootToIdle());
        CHECK(r.m->requestMux());
        r.step(500);
        CHECK(r.m->muxReady());
        const auto polls = sent(r, "AT+CLCC");
        r.resp["AT+CLCC"] = L(mt) + L("OK");
        r.feed(L(first) + L("NO CARRIER") + L("NO CARRIER"));
        CHECK(r.m->state() == ModemState::Incoming);
        r.step(100);
        CHECK_EQ(sent(r, "AT+CLCC"), polls + 1);
        CHECK_EQ(latest(r).number, std::string(number));
        CHECK(r.m->answer());
        r.step(100);
        CHECK(r.m->state() == ModemState::Active && r.board.audio);
        CHECK_EQ(sent(r, "ATA"), 1);
    }
}

TEST(cmux_data_disconnect_while_answer_pending_requires_voice_confirmation) {
    for (bool connected : {true,false}) {
        ModemConfig cfg;
        cfg.managed_standby = true;
        Rig r(nullptr,cfg);
        CHECK(r.bootToIdle());
        CHECK(r.m->requestMux());
        r.step(2000);
        r.m->setStandby(true);
        r.feed(L("RING"));
        r.resp["ATA"] = L("NO CARRIER");
        r.resp["AT+CLCC"] = connected ? L("+CLCC: 2,1,0,0,0,\"390000000000\",145,\"\"") + L("OK") : L("OK");
        CHECK(r.m->answer());
        r.step(5000);
        CHECK_EQ(sent(r,"ATA"),1);
        CHECK_EQ(sent(r,"AT+CMUX=0"),1);
        CHECK(r.board.rail && !r.uart.dtr);
        if (connected) CHECK(r.m->state()==ModemState::Active && r.board.audio);
        else CHECK(r.m->state()==ModemState::Idle && !r.board.audio);
    }
}

TEST(cmux_packet_disconnect_confirmation_can_also_find_a_real_release) {
    Rig r;
    CHECK(r.bootToIdle());
    CHECK(r.m->requestMux());
    r.step(500);
    CHECK(r.m->muxReady());
    r.feed(L("RING") + L("NO CARRIER"));
    r.step(500);
    CHECK(r.m->state() == ModemState::Incoming);
    r.step(4000);
    CHECK(r.m->state() == ModemState::Idle);
    CHECK(latest(r).end_reason == CallEndReason::Missed);
    CHECK_EQ(sent(r, "ATA"), 0);
}

TEST(clcc_incoming_row_does_not_wait_for_final_result) {
    Rig r;
    CHECK(r.bootToIdle());
    r.resp["AT+CLCC"] = L(mt);
    r.m->onRingIndicator();
    r.step(300);
    CHECK(r.m->state() == ModemState::Incoming);
    CHECK_EQ(latest(r).number, std::string(number));
    r.feed(L("ERROR"));
    CHECK(r.m->state() == ModemState::Incoming);
    CHECK(r.m->answer());
    r.step(100);
    CHECK_EQ(sent(r, "ATA"), 1);
    CHECK(r.m->state() == ModemState::Active);
}

TEST(padded_urcs_and_withheld_number_in_gsm_call) {
    Rig r;
    CHECK(r.bootToIdle());
    r.feed(L("  RING  "));
    CHECK(r.m->state() == ModemState::Incoming);
    r.feed(L("+CLCC: 2,1,4,0,0,\"390000000000\",145,\"\",,1") +
           L("+CLIP: \"390000000000\",145,,,,0"));
    CHECK(latest(r).number.empty());
    r.feed(L(" NO CARRIER  "));
    CHECK(latest(r).end_reason == CallEndReason::Missed);
}

TEST(failed_dial_reports_network_final_without_restart_or_personal_info) {
    for (const auto* result : {"NO CARRIER", "ERROR", "BUSY", "NO ANSWER"}) {
        Rig r;
        CHECK(r.bootToIdle());
        r.resp[atd] = L(std::string(" ") + result + "  ");
        r.resp["AT+CEER"] = L(std::string("+CEER: ") + number) + L("OK");
        CHECK(r.m->dial(number));
        r.step(500);
        CHECK_EQ(voiceStatus(r), std::string("ATD ") + result);
        CHECK_EQ(sent(r, atd), 1);
        CHECK_EQ(sent(r, "AT+CEER"), 1);
        CHECK(r.m->state() == ModemState::Idle && !r.board.audio);
        CHECK_EQ(r.tr.find("RAIL OFF"), -1L);
        for (const auto& e : r.events.of(ModemEvent::Type::Diagnostics)) {
            if (e.id != 2) continue;
            CHECK(e.text.find(number) == std::string::npos);
            CHECK(e.text.size() <= 48);
        }
    }
}

TEST(one_empty_or_malformed_poll_does_not_end_established_call) {
    Rig r;
    CHECK(r.bootToIdle());
    CHECK(r.m->dial(number));
    r.resp["AT+CLCC"] = L(mo) + L("OK");
    r.step(4500);
    CHECK(r.m->state() == ModemState::Active);
    r.resp["AT+CLCC"] = L("OK");
    r.step(2000);
    CHECK(r.m->state() == ModemState::Active);
    r.resp["AT+CLCC"] = L("+CLCC: 1,0,0") + L("OK");
    r.step(2000);
    CHECK(r.m->state() == ModemState::Active);
    r.resp["AT+CLCC"] = L("OK");
    r.step(2000);
    CHECK(r.m->state() == ModemState::Active);
    r.step(2000);
    CHECK(r.m->state() == ModemState::Idle && !r.board.audio);
    CHECK(latest(r).end_reason == CallEndReason::Remote);
}

TEST(first_call_status_is_a_release_for_the_same_party) {
    Rig r;
    CHECK(r.bootToIdle());
    CHECK(r.m->dial(number));
    r.step(50);
    r.feed(L("+CLCC: 2,0,6,0,0,\"390000000001\",145"));
    CHECK(r.m->state() == ModemState::Outgoing);
    r.feed(L("+CLCC: 1,0,6,0,0,\"390000000000\",145"));
    r.step(50);
    CHECK(r.m->state() == ModemState::Idle);
    CHECK(latest(r).end_reason == CallEndReason::Failed);
    CHECK_EQ(voiceStatus(r), std::string("ATD CLCC release"));
    CHECK_EQ(sent(r, atd), 1);
    CHECK_EQ(sent(r, "AT+CEER"), 1);
}

TEST(disappeared_setup_is_bounded_even_without_release_indication) {
    Rig r;
    CHECK(r.bootToIdle());
    CHECK(r.m->dial(number));
    r.step(16000);
    CHECK(r.m->state() == ModemState::Outgoing);
    r.step(17000);
    CHECK(r.m->state() == ModemState::Idle && !r.board.audio);
    CHECK_EQ(voiceStatus(r), std::string("ATD CLCC empty"));
    CHECK_EQ(sent(r, atd), 1);
    CHECK_EQ(sent(r, "AT+CEER"), 1);
    CHECK_EQ(r.tr.find("RAIL OFF"), -1L);
}

TEST(native_audio_b15_voice_leg_and_binary_stream){
    using A=NativeAudio;A a;Rig r;
    r.resp["AT+CGMM"]=L("A7682E")+L("OK");
    r.resp["AT+CGMR"]=L("+CGMR: A011B15A7682M7")+L("OK");
    CHECK(r.bootToIdle());r.step(500);
    r.m->serviceAudio(a);CHECK(a.supported);CHECK(!a.leg);
    strcpy(a.file,"c:/jcr_0011223344556677.amr");
    CHECK(a.validFile());
    auto command=[&](A::Op op){
        a.op=op;a.status=A::Request;
        for(int i=0;i<100&&a.status==A::Request;i++){r.m->serviceAudio(a);r.step(10);}
        return a.status.load();
    };
    CHECK(command(A::Mixed)==A::Failed);
    CHECK(r.m->dial(number));r.step(100);r.feed(L(mo));
    r.resp["AT+CREC=?"]=L("+CREC: (0-2),FILEPATH")+L("OK");
    CHECK(command(A::MixedSupport)==A::Failed);
    r.resp["AT+CREC=?"]=L("+CREC: (0-3),[{non-ascii}]\"FILEPATH\"")+L("OK");
    CHECK(command(A::MixedSupport)==A::Done);
    r.resp["AT+CLCC"]=L(mo)+L("OK");r.m->serviceAudio(a);CHECK(a.leg);a.token=a.leg.load();
    CHECK(command(A::Leg)==A::Done);
    r.resp["AT+CREC=3,\"c:/jcr_0011223344556677.amr\""]=L("+CREC: 3")+L("OK");
    CHECK(command(A::Mixed)==A::Done);
    r.feed(L("+CLCC: 1,0,1,0,0"));r.m->serviceAudio(a);CHECK(a.interrupted);
    r.resp["AT+CREC=0"]=L("+CREC: 0")+L("OK");
    CHECK(command(A::Stop)==A::Done);
    r.feed(L("+CLCC: 1,0,6,0,0"));r.resp["AT+CLCC"]=L("OK");r.step(500);
    r.resp["AT+FSCD?"]=L("+FSCD: C:/other")+L("OK");
    CHECK(command(A::Root)==A::Failed);
    r.resp["AT+FSCD?"]=L("+FSCD: C:/")+L("OK");
    CHECK(command(A::Root)==A::Done);
    r.resp["AT+FSATTRI=\"c:/jcr_0011223344556677.amr\""]=L("ERROR");
    r.resp["AT+FSATTRI=\"jcr_0011223344556677.amr\""]=L("+FSATTRI: 74284")+L("OK");
    CHECK(command(A::Size)==A::Done);CHECK(a.value==74284);
    const std::string payload=std::string(1,'\0')+L("RING")+L("OK")+L("NO CARRIER");
    a.want=payload.size();
    r.resp["AT+CFTRANTX=\"c:/jcr_0011223344556677.amr\",0,"+std::to_string(a.want)]=
      L("+CFTRANTX: DATA,"+std::to_string(a.want))+payload+L("+CFTRANTX: 0")+L("OK");
    CHECK(command(A::Read)==A::Done);
    CHECK(std::memcmp(a.bytes,payload.data(),payload.size())==0);
    r.resp["AT+FSDEL=\"jcr_0011223344556677.amr\""]=L("OK");
    CHECK(command(A::Root)==A::Done);
    CHECK(command(A::Delete)==A::Done);
    CHECK(r.uart.cmds.back()=="AT+FSDEL=\"jcr_0011223344556677.amr\"");
    CHECK(r.m->state()==ModemState::Idle);
}
TEST(modem_drive_read_only_listing_and_binary_copy){
    using A=NativeAudio;A a;Rig r;
    r.resp["AT+CGMM"]=L("A7682E")+L("OK");
    r.resp["AT+CGMR"]=L("+CGMR: A011B15A7682M7")+L("OK");
    CHECK(r.bootToIdle());r.step(500);
    auto command=[&](A::Op op){
        a.op=op;a.status=A::Request;
        for(int i=0;i<100&&a.status==A::Request;i++){r.m->serviceAudio(a);r.step(10);}
        return a.status.load();
    };
    r.resp["AT+FSLS=2"]=L("+FSLS: FILES:")+L("record.wav")+L("test 2.amr")+L("../bad")+L("OK");
    r.resp["AT+FSCD?"]=L("+FSCD: C:/")+L("OK");
    CHECK(command(A::Root)==A::Done);
    CHECK(command(A::Files)==A::Done);
    CHECK(a.files.size()==2);if(a.files.size()!=2)return;
    CHECK(a.files[0]=="record.wav");CHECK(a.files[1]=="test 2.amr");
    for(auto invalid:{"..","a/b","a\\b","*.wav","x\"","x\rAT","C:foo","bad."}){
        a.source=invalid;CHECK(command(A::FileSize)==A::Failed);
        CHECK(command(A::FileDelete)==A::Failed);
    }
    a.source=a.files[0];
    r.resp["AT+FSATTRI=\"record.wav\""]=L("+FSATTRI: 74284")+L("OK");
    CHECK(command(A::FileSize)==A::Done);CHECK(a.value==74284);
    std::string bytes=std::string(1,'\0')+L("RING")+L("OK");
    a.offset=1024;a.want=bytes.size();
    r.resp["AT+CFTRANTX=\"c:/record.wav\",1024,"+std::to_string(a.want)]=
        L("+CFTRANTX: DATA,"+std::to_string(a.want))+bytes+L("+CFTRANTX: 0")+L("OK");
    CHECK(command(A::FileRead)==A::Done);CHECK(!memcmp(a.bytes,bytes.data(),bytes.size()));
    for(auto& c:r.uart.cmds)CHECK(c.find("AT+FSDEL")==std::string::npos);
    r.resp["AT+FSDEL=\"record.wav\""]=L("OK");
    CHECK(command(A::FileDelete)==A::Done);
    CHECK(sent(r,"AT+FSDEL=\"record.wav\"")==1);
    CHECK(r.m->dial(number));r.step(100);r.feed(L(mo));
    CHECK(command(A::Files)==A::Failed);CHECK(command(A::FileRead)==A::Failed);
    CHECK(command(A::FileDelete)==A::Failed);
    CHECK(sent(r,"AT+FSDEL=\"record.wav\"")==1);
}
TEST(native_audio_b15_incoming_refuses_ambiguous_leg){
    using A=NativeAudio;A a;Rig r;
    r.resp["AT+CGMM"]=L("A7682E")+L("OK");
    r.resp["AT+CGMR"]=L("+CGMR: A011B15A7682M7")+L("OK");
    CHECK(r.bootToIdle());r.step(500);r.m->serviceAudio(a);
    strcpy(a.file,"c:/jcr_0011223344556677.wav");
    r.feed(L(mt));r.m->serviceAudio(a);CHECK(!a.leg);
    a.op=A::Mixed;a.status=A::Request;r.m->serviceAudio(a);CHECK(a.status==A::Failed);
    CHECK(r.m->answer());r.step(100);r.m->serviceAudio(a);CHECK(a.leg);
    a.token=a.leg.load();a.op=A::Leg;a.status=A::Request;
    r.resp["AT+CLCC"]=L("+CLCC: 2,1,0,0,0")+L("+CLCC: 3,1,5,0,0")+L("OK");
    for(int i=0;i<100&&a.status==A::Request;i++){r.m->serviceAudio(a);r.step(10);}
    CHECK(a.status==A::Failed);r.m->serviceAudio(a);CHECK(!a.leg);
    CHECK(r.m->state()==ModemState::Active);
    r.feed(L("+CLCC: 2,1,6,0,0"));r.m->serviceAudio(a);CHECK(!a.leg);
    for(const auto& cmd:r.uart.cmds)CHECK(cmd.find("AT+CREC=")==std::string::npos);
}
TEST(native_audio_rejects_unverified_revision){
    NativeAudio a;Rig r;
    r.resp["AT+CGMM"]=L("A7682E")+L("OK");
    r.resp["AT+CGMR"]=L("+CGMR: UNKNOWN")+L("OK");
    CHECK(r.bootToIdle());r.step(500);r.m->serviceAudio(a);CHECK(!a.supported);
    a.op=NativeAudio::Local;a.status=NativeAudio::Request;r.m->serviceAudio(a);
    CHECK(a.status==NativeAudio::Failed);
}
int main() { return jacce_test::runAll(); }

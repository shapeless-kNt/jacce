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

int main() { return jacce_test::runAll(); }

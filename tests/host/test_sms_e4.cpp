#include <algorithm>
#include <string>
#include <vector>

#include "FakeModem.h"
#include "check.h"

namespace {
using namespace jacce::modem;
using fake::L;
using fake::Rig;
using Type = ModemEvent::Type;

const std::string number = "+46708251358";
const std::string original = "0011000B916407281553F80000A70AE8329BFD4697D9EC37";
const std::string alternate = "01000B916407281553F800000AE8329BFD4697D9EC37";

void ready(Rig& r) {
    r.resp["AT+CGMM"] = L("A7682E") + L("OK");
    r.resp["AT+CSCA?"] = L("+CSCA: \"+39333123456\",145") + L("OK");
    r.resp["AT+CMGS=23"] = "";
    r.resp["AT+CMGS=22"] = "";
    CHECK(r.bootToIdle());
    CHECK(!r.forbiddenSeen());
}

bool start(Rig& r) {
    return r.m->sendSms(number, "hellohello", 17);
}

unsigned times(const Rig& r, const std::string& command) {
    return std::count(r.uart.cmds.begin(), r.uart.cmds.end(), command);
}

unsigned bodies(const Rig& r) {
    return std::count_if(r.uart.cmds.begin(), r.uart.cmds.end(),
                         [](const std::string& c) { return c.find("^Z") != std::string::npos; });
}

TEST(sms_e4_pdu_parameters_rejected_once) {
    for (bool prompt : {true,false}) {
        Rig r;
        ready(r);
        CHECK(start(r));
        if (prompt) r.feed("\r\n> ");
        r.feed(L("+CMS ERROR: 304"));
        CHECK_EQ(r.uart.cmds.back(), "AT+CMGS=22");
        CHECK_EQ(bodies(r), unsigned(prompt));
        r.feed("\r\n> ");
        CHECK_EQ(r.uart.cmds.back(), "07919333133254F6" + alternate + "^Z");
        r.feed(L("+CMS ERROR: 304"));
        CHECK_EQ(times(r, "AT+CMGS=22"), 1u);
        CHECK_EQ(times(r, "AT+CMGS=23"), 1u);
        CHECK_EQ(bodies(r), unsigned(prompt) + 1);
        CHECK(r.events.of(Type::SmsSent).empty());
        auto failed = r.events.of(Type::SmsSendFailed);
        CHECK(failed.size() == 1 && failed[0].id == 17 && failed[0].value == 304 && !failed[0].flag);
    }
}

TEST(sms_e4_mode_repair_is_pre_prompt_only) {
    Rig r;
    ready(r);
    r.resp["AT+CMGF=0"] = "";
    CHECK(start(r));
    r.feed(L("+CMS ERROR: 305"));
    CHECK_EQ(r.uart.cmds.back(), "AT+CMGF=0");
    CHECK_EQ(bodies(r), 0u);
    r.feed(L("OK"));
    CHECK_EQ(r.uart.cmds.back(), "AT+CMGS=23");
    r.feed("\r\n> ");
    CHECK_EQ(r.uart.cmds.back(), original + "^Z");
    r.feed(L("+CMGS: 7") + L("OK"));
    CHECK_EQ(bodies(r), 1u);
    CHECK_EQ(r.events.of(Type::SmsSent).size(), 1u);
    CHECK(r.events.of(Type::SmsSendFailed).empty());
    CHECK(!r.forbiddenSeen());
}

TEST(sms_e4_mode_repair_does_not_loop_or_restart) {
    for (bool repair : {false,true}) {
        Rig r;
        ready(r);
        CHECK(start(r));
        r.feed(L("+CMS ERROR: 305"));
        r.feed(L(repair ? "OK" : "ERROR"));
        if (repair) r.feed(L("+CMS ERROR: 305"));
        CHECK_EQ(bodies(r), 0u);
        CHECK_EQ(times(r, "AT+CMGF=0"), 1u);
        CHECK_EQ(times(r, "AT+CMGS=23"), repair ? 2u : 1u);
        CHECK_EQ(r.events.of(Type::SmsSendFailed).size(), 1u);
        CHECK(r.m->state() == ModemState::Idle);
        CHECK(r.board.rail);
    }
}

TEST(sms_e4_no_second_submit_on_ambiguous_or_network_failure) {
    for (const std::string& failure : {
            L("ERROR"), L("+CME ERROR: 14"), L("+CMS ERROR: 305"),
            L("+CMS ERROR: 330"), L("+CMS ERROR: 331"), L("+CMS ERROR: 332"),
            L("+CMS ERROR: 500"), L("+CMGS: 8") + L("+CMS ERROR: 304"),
            L(" \t+CMGS: 8  ") + L("+CMS ERROR: 304"),
            L("+CMGS: ??") + L("+CMS ERROR: 304"), L("OK"),
            L("+CMGS: 8") + L("+CMGS: 9") + L("OK"), L("+CMGS: 8")}) {
        Rig r;
        ready(r);
        CHECK(start(r));
        r.feed("\r\n> " + failure);
        r.step(46000, 50);
        auto failed = r.events.of(Type::SmsSendFailed);
        CHECK(failed.size() == 1 && failed[0].id == 17 && !failed[0].text.empty());
        if (!failed.empty() && (failure.find("+CMGS:") != failure.npos ||
                                failure == L("+CMS ERROR: 332") || failure == L("+CMS ERROR: 500") ||
                                failure == L("OK"))) CHECK(failed[0].flag);
        CHECK(r.events.of(Type::SmsSent).empty());
        CHECK_EQ(times(r, "AT+CMGS=23"), 1u);
        CHECK_EQ(times(r, "AT+CMGS=22"), 0u);
        CHECK_EQ(times(r, "AT+CMGF=0"), 0u);
        CHECK_EQ(bodies(r), 1u);
    }
}

TEST(sms_e4_padded_ack_after_fragmented_prompt) {
    Rig r;
    ready(r);
    CHECK(start(r));
    for (char c : std::string("\r\n > ") + L("  +CMGS: 42 \t") + L(" OK  "))
        r.feed(std::string(1, c));
    CHECK_EQ(bodies(r), 1u);
    CHECK(r.events.of(Type::SmsSendFailed).empty());
    const auto sent = r.events.of(Type::SmsSent);
    CHECK(sent.size() == 1 && sent.front().id == 17 && sent.front().value2 == 42);
}

TEST(sms_e4_interrupted_mode_repair_has_single_result) {
    for (bool graceful : {true,false}) {
        Rig r;
        ready(r);
        CHECK(start(r));
        r.feed(L("+CMS ERROR: 305"));
        CHECK_EQ(r.uart.cmds.back(), "AT+CMGF=0");
        if (graceful) r.m->powerOff();
        else r.feed(L("+SIMCARD: REMOVED"));
        r.feed(L("ERROR"));
        const auto failed = r.events.of(Type::SmsSendFailed);
        CHECK(failed.size() == 1 && failed[0].id == 17 && !failed[0].flag);
        CHECK(r.events.of(Type::SmsSent).empty());
        CHECK_EQ(times(r, "AT+CMGS=23"), 1u);
        CHECK_EQ(bodies(r), 0u);
    }
}

TEST(sms_e4_no_second_submit_during_call_shutdown_or_sim_change) {
    for (int action : {1,2,3}) {
        Rig r;
        ready(r);
        CHECK(start(r));
        r.feed("\r\n>");
        if (action == 1) r.feed(L("RING"));
        if (action == 2) r.m->powerOff();
        if (action == 3) r.feed(L("+SIMCARD: REMOVED"));
        r.feed(L("+CMS ERROR: 304"));
        CHECK_EQ(r.events.of(Type::SmsSendFailed).size(), 1u);
        CHECK_EQ(bodies(r), 1u);
        CHECK_EQ(times(r, "AT+CMGS=22"), 0u);
    }
}

TEST(sms_e4_multipart_recovery_preserves_payload_and_accepted_parts) {
    for (const std::string& body : std::vector<std::string>{std::string(425, 'g') + "€[test]",
                                                           std::string(165, 'a') + "漢字🎵"}) {
        Rig r;
        ready(r);
        std::string result;
        unsigned request = 0;
        int len = 0;
        std::vector<int> sequences;
        r.hook = [&](const std::string& cmd) -> std::optional<std::string> {
            if (cmd.rfind("AT+CMGS=", 0) == 0) {
                len = std::stoi(cmd.substr(8));
                return "\r\n>";
            }
            if (cmd.find("^Z") == std::string::npos) return std::nullopt;
            SmsPdu pdu;
            CHECK(decodePdu(cmd.substr(0,cmd.size()-2), len, pdu) == PduError::None);
            CHECK_EQ(pdu.address, number);
            CHECK(pdu.concat.present && pdu.concat.total == 3 && pdu.concat.ref == 1);
            sequences.push_back(pdu.concat.seq);
            ++request;
            if (request <= 2) CHECK(pdu.smsc.empty() && pdu.first_octet == 0x51);
            else CHECK(pdu.smsc == "+39333123456" && pdu.first_octet == 0x41);
            if (request == 2) return L("+CMS ERROR: 304");
            result += pdu.text;
            return L("+CMGS: " + std::to_string(request)) + L("OK");
        };
        CHECK(r.m->sendSms(number, body, 50));
        r.step(200);
        CHECK(sequences == std::vector<int>({1,2,2,3}));
        CHECK_EQ(result, body);
        auto sent = r.events.of(Type::SmsSent);
        CHECK(sent.size() == 1 && sent.front().id == 50 && sent.front().value == 3);
        CHECK(r.events.of(Type::SmsSendFailed).empty());
    }
}

TEST(sms_e4_diagnostics_distinguish_prompt_and_submission_without_private_data) {
    for (bool prompt : {false,true}) {
        Rig r;
        ready(r);
        CHECK(start(r));
        if (prompt) r.feed("\r\n> ");
        r.feed(L("+CMS ERROR: 331"));
        const auto failed = r.events.of(Type::SmsSendFailed);
        const auto diag = r.events.of(Type::Diagnostics);
        CHECK(failed.size() == 1 && failed[0].value == 331 &&
              failed[0].text.find(prompt ? "after data" : "before data") != std::string::npos);
        CHECK(!failed.empty() && !diag.empty() && diag.back().id == 1 && diag.back().text == failed.front().text);
        for (const auto& e : diag) {
            if (e.id != 1) continue;
            CHECK(e.text.find(number) == e.text.npos && e.text.find("hellohello") == e.text.npos &&
                  e.text.find("39333123456") == e.text.npos && e.text.find(original) == e.text.npos &&
                  e.text.size() <= 48 && e.number.empty());
        }
    }
}

TEST(sms_e4_cannot_overwrite_or_override_smsc_from_malformed_data) {
    SubmitPart part;
    CHECK(alternateSubmit(original, "", part));
    CHECK_EQ(part.hex, "00" + alternate);
    CHECK_EQ(part.tpdu_len, 22);
    CHECK(!alternateSubmit(part.hex, "", part));
    CHECK(!alternateSubmit(original, "079193", part));
    CHECK(!alternateSubmit(original, "0791933313325G76", part));
    CHECK(!alternateSubmit(original, "0781933313325476", part));
    CHECK(!alternateSubmit(original, "079193331332543\r", part));
    CHECK(!alternateSubmit(original, "039121F3", part));
    CHECK(!alternateSubmit(original, "09912143658709214365", part));
    CHECK(alternateSubmit(original, "03912143", part));
    CHECK(alternateSubmit(original, "099121436587092143F5", part));
    CHECK(!alternateSubmit("001100FF91BBAAFF12EE", "", part));
    CHECK(!alternateSubmit("0001000891332211", "", part));
}

TEST(sms_e4_cleanup_yields_to_user_send) {
    Rig r;
    r.resp["AT+CMGL=4"] =
        L("+CMGL: 1,0,,28") + L("07917283010010F5040BC87238880900F10000993092516195800AE8329BFD4697D9EC37") +
        L("+CMGL: 2,0,,28") + L("07917283010010F5040BC87238880900F10000993092516195800AE8329BFD4697D9EC37") +
        L("OK");
    r.resp["AT+CMGD=1"] = "";
    ready(r);
    CHECK_EQ(r.uart.cmds.back(), "AT+CMGD=1");
    CHECK(start(r));
    r.feed(L("OK"));
    CHECK_EQ(r.uart.cmds.back(), "AT+CMGS=23");
    r.feed("\r\n>" + L("+CMGS: 12") + L("OK"));
    CHECK_EQ(r.uart.cmds.back(), "AT+CMGD=2");
    CHECK_EQ(bodies(r), 1u);
    CHECK_EQ(r.events.of(Type::SmsSent).size(), 1u);
}

ModemConfig maxSmsConfig() {
    ModemConfig config;
    config.allow_sleep = false;
    config.idle_clcc_ms = 3000;
    config.recover_sms_before_prompt = true;
    return config;
}

TEST(max_text_mode_detected_before_repair) {
    for (int mode : {0, 1, 2}) {
        Rig r(nullptr, maxSmsConfig());
        ready(r);
        CHECK(start(r));
        r.feed(L("ERROR"));
        CHECK_EQ(r.uart.cmds.back(), "AT+CMGF?");
        CHECK_EQ(bodies(r), 0u);
        r.feed(L("+CMGF: " + std::to_string(mode)) + L("OK"));
        if (mode == 1) {
            CHECK_EQ(r.uart.cmds.back(), "AT+CMGF=0");
            r.feed(L("OK"));
            CHECK_EQ(r.uart.cmds.back(), "AT+CMGS=23");
            r.feed("\r\n> ");
            CHECK_EQ(r.uart.cmds.back(), original + "^Z");
            r.feed(L("+CMGS: 7") + L("OK"));
            CHECK_EQ(bodies(r), 1u);
            CHECK_EQ(r.events.of(Type::SmsSent).size(), 1u);
            CHECK(r.events.of(Type::SmsSendFailed).empty());
        } else {
            CHECK_EQ(times(r, "AT+CMGF=0"), 0u);
            CHECK_EQ(times(r, "AT+CMGS=23"), 1u);
            CHECK_EQ(r.events.of(Type::SmsSendFailed).size(), 1u);
        }
    }
}

TEST(max_busy_probe_requires_ready_and_never_uses_pin) {
    for (const auto* code : {"+CME ERROR: 14", "+CMS ERROR: 314"}) {
        for (const auto* state : {"READY", "SIM PIN", "NOT READY", "NOT INSERTED"}) {
            Rig r(nullptr, maxSmsConfig());
            ready(r);
            r.resp["AT+CPIN?"] = L(std::string("+CPIN: ") + state) + L("OK");
            CHECK(start(r));
            r.feed(L(code));
            CHECK_EQ(r.m->msUntilNextWork(), r.cfg.sim_busy_retry_ms);
            r.step(r.cfg.sim_busy_retry_ms - 10);
            CHECK_EQ(times(r, "AT+CPIN?"), 1u);
            CHECK_EQ(times(r, "AT+CMGS=23"), 1u);
            r.step(20);
            CHECK_EQ(times(r, "AT+CPIN?"), 2u);
            CHECK_EQ(bodies(r), 0u);
            if (std::string(state) == "READY") {
                CHECK_EQ(times(r, "AT+CMGS=23"), 2u);
                r.feed("\r\n>" + L("+CMGS: 23") + L("OK"));
                CHECK_EQ(bodies(r), 1u);
                CHECK_EQ(r.events.of(Type::SmsSent).size(), 1u);
                CHECK(r.events.of(Type::SmsSendFailed).empty());
            } else {
                CHECK_EQ(times(r, "AT+CMGS=23"), 1u);
                CHECK_EQ(r.events.of(Type::SmsSendFailed).size(), 1u);
                CHECK(r.events.of(Type::SmsSent).empty());
            }
            CHECK(!r.forbiddenSeen());
        }
    }
}

TEST(max_no_recovery_after_body_or_reference) {
    for (const auto* code : {"ERROR", "+CME ERROR: 14", "+CMS ERROR: 314"}) {
        for (bool body : {false,true}) {
            Rig r(nullptr, maxSmsConfig());
            ready(r);
            CHECK(start(r));
            r.feed(body ? "\r\n>" : L("+CMGS: 8"));
            r.feed(L(code));
            r.step(2000);
            CHECK_EQ(bodies(r), unsigned(body));
            CHECK_EQ(times(r, "AT+CMGS=23"), 1u);
            CHECK_EQ(times(r, "AT+CMGF?"), 1u);
            CHECK_EQ(times(r, "AT+CPIN?"), 1u);
            CHECK_EQ(r.events.of(Type::SmsSendFailed).size(), 1u);
        }
    }
}

TEST(max_limited_recovery_no_recursion_or_reboot) {
    for (const auto* code : {"ERROR", "+CME ERROR: 14", "+CMS ERROR: 314"}) {
        Rig r(nullptr, maxSmsConfig());
        ready(r);
        r.resp["AT+CMGF?"] = L("+CMGF: 1") + L("OK");
        CHECK(start(r));
        r.feed(L(code));
        r.step(1200);
        CHECK_EQ(times(r, "AT+CMGS=23"), 2u);
        r.feed(L(code));
        r.step(3500);
        CHECK_EQ(times(r, "AT+CMGS=23"), 2u);
        CHECK_EQ(bodies(r), 0u);
        CHECK_EQ(r.events.of(Type::SmsSendFailed).size(), 1u);
        CHECK(r.m->state() == ModemState::Idle);
        CHECK_EQ(r.tr.find("RAIL OFF"), -1L);
    }
}

TEST(max_busy_guard_interrupted_without_send) {
    for (const auto* urc : {"+CPIN: NOT INSERTED", "RDY", "RING", "+CMGS: 91", "+CREG: 0\r\n+CEREG: 0"}) {
        Rig r(nullptr, maxSmsConfig());
        ready(r);
        CHECK(start(r));
        r.feed(L("+CMS ERROR: 314"));
        r.feed(L(urc));
        r.step(1800);
        CHECK_EQ(times(r, "AT+CMGS=23"), 1u);
        CHECK_EQ(bodies(r), 0u);
        CHECK_EQ(r.events.of(Type::SmsSendFailed).size(), 1u);
        CHECK(r.events.of(Type::SmsSent).empty());
    }
}

TEST(max_no_pdu_following_guard_error_or_late_reference) {
    for (auto line : {L("ERROR"), L("+CMGS: 2")+L("OK"), L("+CREG: 0")+L("+CEREG: 0")+L("OK")}) {
        Rig r(nullptr, maxSmsConfig());
        ready(r);
        CHECK(start(r));
        r.feed(L("ERROR"));
        r.feed(L("+CMGF: 1")+L("OK"));
        CHECK_EQ(r.uart.cmds.back(), "AT+CMGF=0");
        r.feed(line);
        CHECK_EQ(times(r, "AT+CMGS=23"), 1u);
        CHECK_EQ(bodies(r), 0u);
        CHECK_EQ(r.events.of(Type::SmsSendFailed).size(), 1u);
    }
}

// A CMS 332 after the PDU is a network timeout. Exercise a simulated modem
// whose bearer preference can be changed independently of the final result.
std::string pathStatus(const Rig& r) {
    std::string result;
    for (const auto& event : r.events.of(Type::Diagnostics))
        if (event.id == 8) result = event.text;
    return result;
}

void smsPathReady(Rig& r, int initial = 3, const std::string& caps = "(0-3)") {
    r.resp["AT+CGSMS?"] = L("+CGSMS: " + std::to_string(initial)) + L("OK");
    r.resp["AT+CGSMS=?"] = L("+CGSMS: " + caps) + L("OK");
    ready(r);
    CHECK_EQ(times(r, "AT+CGSMS=2") + times(r, "AT+CGSMS=3"), 0u);
}

void networkTimeout(Rig& r, unsigned id) {
    CHECK(r.m->sendSms(number, "hellohello", id));
    r.step(100);
    CHECK_EQ(r.uart.cmds.back(), "AT+CMGS=23");
    r.feed("\r\n> ");
    CHECK_EQ(r.uart.cmds.back(), original + "^Z");
    r.feed(L("+CMS ERROR: 332"));
    r.step(100);
    const auto failures = r.events.of(Type::SmsSendFailed);
    CHECK(!failures.empty() && failures.back().id == id && failures.back().value == 332 &&
          failures.back().flag && failures.back().text == "CMGS: CMS 332 after data");
    CHECK(r.events.of(Type::SmsSent).empty());
}

ModemConfig experimentalSmsPath() {
    auto c = maxSmsConfig();
    c.adapt_sms_bearer = true;
    return c;
}

TEST(production_sms_332_preserves_carrier_selection_and_does_not_retry) {
    for (int initial : {2,3}) {
        Rig r(nullptr, maxSmsConfig());
        smsPathReady(r, initial);
        networkTimeout(r, 102);
        CHECK_EQ(pathStatus(r), "332 / CGSMS unchanged");
        CHECK_EQ(times(r, "AT+CGSMS=2") + times(r, "AT+CGSMS=3"), 0u);
        CHECK_EQ(bodies(r), 1u);
    }
}

TEST(max_sms_numeric_and_verbose_332_before_and_after_submission) {
    for (const char* reply : {"+CMS ERROR: 332", "+CMS ERROR: Network timeout"}) {
        for (bool submitted : {false, true}) {
            Rig r(nullptr, maxSmsConfig());
            smsPathReady(r);
            const auto reads = times(r, "AT+CGSMS?");
            CHECK(start(r));
            r.step(100);
            CHECK_EQ(r.uart.cmds.back(), "AT+CMGS=23");
            if (submitted) r.feed("\r\n> ");
            r.feed(L(reply));
            r.step(45000);
            const auto failed = r.events.of(Type::SmsSendFailed);
            CHECK(failed.size() == 1 && failed[0].id == 17 && failed[0].value == 332 &&
                  failed[0].flag == submitted &&
                  failed[0].text == (submitted ? "CMGS: CMS 332 after data" : "CMGS: CMS 332 before data"));
            CHECK(r.events.of(Type::SmsSent).empty());
            CHECK_EQ(pathStatus(r), submitted ? "332 / CGSMS unchanged" : "");
            CHECK_EQ(times(r, "AT+CGSMS?"), reads + unsigned(submitted));
            CHECK_EQ(bodies(r), unsigned(submitted));
            CHECK_EQ(std::count_if(r.uart.cmds.begin(), r.uart.cmds.end(), [](const std::string& c) {
                return c.rfind("AT+CMGS=", 0) == 0;
            }), 1);
            CHECK(std::none_of(r.uart.cmds.begin(), r.uart.cmds.end(), [](const std::string& c) {
                return c.rfind("AT+CGSMS=", 0) == 0 || c.rfind("AT+CSCA=", 0) == 0;
            }));
        }
    }
}

TEST(max_sms_332_changes_next_request_only_then_restores_once) {
    for (const auto* caps : {"(0-3)", "(0,1,2,3)", "(2, 3)", "(2-3)"}) {
        for (int initial : {2, 3}) {
            Rig r(nullptr, experimentalSmsPath());
            smsPathReady(r, initial, caps);
            const auto reads = times(r, "AT+CGSMS?");
            const std::string other = std::to_string(5 - initial), first = std::to_string(initial);
            r.hook = [&](const std::string& cmd) -> std::optional<std::string> {
                if (cmd == "AT+CGSMS=2" || cmd == "AT+CGSMS=3")
                    r.resp["AT+CGSMS?"] = L(std::string("+CGSMS: ") + cmd.back()) + L("OK");
                return {};
            };
            networkTimeout(r, 101);
            CHECK_EQ(pathStatus(r), "332 / next SMS CGSMS " + other);
            CHECK_EQ(times(r, "AT+CGSMS=" + other), 1u);
            CHECK_EQ(times(r, "AT+CGSMS=" + first), 0u);
            CHECK_EQ(times(r, "AT+CGSMS?"), reads + 2);
            r.step(45000);
            CHECK_EQ(bodies(r), 1u);
            networkTimeout(r, 102);
            CHECK_EQ(pathStatus(r), "332 / restored CGSMS " + first);
            CHECK_EQ(times(r, "AT+CGSMS?"), reads + 4);
            networkTimeout(r, 103);
            r.step(45000);
            CHECK_EQ(times(r, "AT+CGSMS=?"), 2u);
            CHECK_EQ(times(r, "AT+CGSMS=" + first), 1u);
            CHECK_EQ(times(r, "AT+CGSMS=" + other), 1u);
            CHECK_EQ(times(r, "AT+CMGS=23"), 3u);
            CHECK_EQ(r.events.of(Type::SmsSendFailed).size(), 3u);
            CHECK_EQ(bodies(r), 3u);
            CHECK(!r.forbiddenSeen());
        }
    }
}

TEST(max_sms_332_rejects_bad_readback_and_cannot_loop) {
    for (auto reply : {L("OK"), L("ERROR"), std::string()}) {
        Rig r(nullptr, experimentalSmsPath());
        smsPathReady(r);
        r.resp["AT+CGSMS=2"] = reply;  // A stale readback of 3 never means 2.
        networkTimeout(r, 101);
        r.step(10000);
        CHECK_EQ(pathStatus(r), std::string("332 / CGSMS unconfirmed"));
        networkTimeout(r, 102);
        CHECK_EQ(times(r, "AT+CGSMS=2"), 1u);
        CHECK_EQ(times(r, "AT+CGSMS=3"), 0u);
        CHECK_EQ(times(r, "AT+CGSMS=?"), 1u);
        CHECK_EQ(bodies(r), 2u);
        CHECK(!r.forbiddenSeen());
    }
}

TEST(max_sms_332_requires_valid_current_value_capabilities_and_sim_identity) {
    for (auto reply : {L("ERROR"), L("OK"), L("+CGSMS: (0-2)") + L("OK"),
             L("+CGSMS: (3)") + L("OK"), L("+CGSMS: (2,3) extra") + L("OK"),
             L("+CGSMS: (0-3)") + L("+CGSMS: (0-3)") + L("OK")}) {
        Rig r(nullptr, experimentalSmsPath());
        smsPathReady(r);
        r.resp["AT+CGSMS=?"] = reply;
        networkTimeout(r, 101);
        CHECK_EQ(times(r, "AT+CGSMS=?"), 1u);
        CHECK_EQ(times(r, "AT+CGSMS=2") + times(r, "AT+CGSMS=3"), 0u);
        CHECK_EQ(bodies(r), 1u);
    }
    for (int mode : {0, 1, 3, 4}) {
        Rig r(nullptr, experimentalSmsPath());
        if (mode == 3) r.resp["AT+CICCID"] = r.resp["AT+CIMI"] = L("ERROR");
        smsPathReady(r, mode);
        networkTimeout(r, 101);
        CHECK_EQ(times(r, "AT+CGSMS=?"), 0u);
        CHECK_EQ(times(r, "AT+CGSMS=2") + times(r, "AT+CGSMS=3"), 0u);
        CHECK_EQ(bodies(r), 1u);
    }
}

TEST(max_sms_332_before_data_or_after_a_reference_never_changes_bearer) {
    for (bool body : {false, true}) {
        Rig r(nullptr, experimentalSmsPath());
        smsPathReady(r);
        CHECK(start(r));
        if (body) r.feed("\r\n> " + L("  +CMGS: 27 "));
        r.feed(L("+CMS ERROR: 332"));
        r.step(45000);
        const auto failed = r.events.of(Type::SmsSendFailed);
        CHECK(failed.size() == 1 && failed[0].value == 332 && failed[0].flag == body);
        CHECK_EQ(times(r, "AT+CGSMS=?"), 0u);
        CHECK_EQ(times(r, "AT+CMGS=23"), 1u);
        CHECK_EQ(bodies(r), unsigned(body));
        CHECK(r.events.of(Type::SmsSent).empty());
    }
}

TEST(max_sms_332_aborts_bearer_change_on_interruption_or_late_reference) {
    for (const auto* urc : {"RING", "+CPIN: NOT INSERTED", "+SIMCARD: REMOVED", "RDY",
                            "+CREG: 0\r\n+CEREG: 0", "UNDER-VOLTAGE WARNING",
                            "+CMGS: 29", " \t+CMGS: 8  "}) {
        for (int stage : {0, 1, 2}) {
            Rig r(nullptr, experimentalSmsPath());
            smsPathReady(r);
            if (stage == 1) r.resp["AT+CGSMS?"] = "";
            if (stage == 2) r.resp["AT+CGSMS=?"] = "";
            CHECK(start(r));
            r.feed("\r\n> ");
            if (stage == 0) r.feed(L(urc));
            r.feed(L("+CMS ERROR: 332"));
            r.step(30);
            if (stage > 0) {
                CHECK_EQ(r.uart.cmds.back(), stage == 1 ? "AT+CGSMS?" : "AT+CGSMS=?");
                r.feed(L(urc));
                r.feed(L(stage == 1 ? "+CGSMS: 3" : "+CGSMS: (0-3)") + L("OK"));
            }
            r.step(100);
            if (std::string(urc) == "RING") CHECK(r.m->state() == ModemState::Incoming);
            CHECK_EQ(times(r, "AT+CGSMS=2") + times(r, "AT+CGSMS=3"), 0u);
            CHECK_EQ(times(r, "AT+CMGS=23"), 1u);
            CHECK_EQ(bodies(r), 1u);
            const auto failed = r.events.of(Type::SmsSendFailed);
            CHECK(failed.size() == 1 && failed[0].flag);
            CHECK(r.events.of(Type::SmsSent).empty());
        }
    }
}

TEST(max_sms_332_stops_multipart_and_preserves_a_separate_send) {
    for (bool queued : {false, true}) {
        Rig r(nullptr, experimentalSmsPath());
        smsPathReady(r);
        int size = 0;
        std::vector<std::string> seen;
        r.hook = [&](const std::string& cmd) -> std::optional<std::string> {
            if (cmd.rfind("AT+CMGS=", 0) == 0) {
                size = std::stoi(cmd.substr(8));
                return "\r\n> ";
            }
            if (cmd == "AT+CGSMS=2") r.resp["AT+CGSMS?"] = L("+CGSMS: 2") + L("OK");
            if (cmd.find("^Z") == std::string::npos) return {};
            SmsPdu part;
            CHECK(decodePdu(cmd.substr(0, cmd.size() - 2), size, part) == PduError::None);
            CHECK_EQ(part.address, number);
            CHECK(part.smsc.empty());
            seen.push_back(part.text);
            if (seen.size() == 2) return L("+CMS ERROR: 332");
            return L("+CMGS: 7") + L("OK");
        };
        const std::string message = std::string(153, 'a') + std::string(153, 'b') + "never transmit";
        CHECK(r.m->sendSms(number, message, 101));
        if (queued) CHECK(r.m->sendSms(number, "new request", 102));
        r.step(1000);
        CHECK_EQ(times(r, "AT+CGSMS=2"), queued ? 0u : 1u);
        CHECK_EQ(times(r, "AT+CGSMS=3"), 0u);
        if (!queued) CHECK(r.m->sendSms(number, "new request", 102));
        r.step(45000);
        const auto failed = r.events.of(Type::SmsSendFailed);
        const auto sent = r.events.of(Type::SmsSent);
        CHECK(failed.size() == 1 && failed[0].flag && failed[0].value == 332 && failed[0].id == 101);
        CHECK(sent.size() == 1 && sent[0].id == 102 && sent[0].value2 == 7);
        CHECK(seen == std::vector<std::string>({std::string(153, 'a'), std::string(153, 'b'), "new request"}));
        CHECK_EQ(bodies(r), 3u);
        CHECK(!r.forbiddenSeen());
    }
}
}

int main() { return jacce_test::runAll(); }

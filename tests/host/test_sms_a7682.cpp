#include <algorithm>
#include <string>
#include <vector>

#include "FakeModem.h"
#include "check.h"

using namespace jacce::modem;
using fake::L;
using fake::Rig;
using T = ModemEvent::Type;

namespace {
const std::string number = "+46708251358";
const std::string tpdu = "11000B916407281553F80000A70AE8329BFD4697D9EC37";
const std::string incoming = "07917283010010F5040BC87238880900F10000993092516195800AE8329BFD4697D9EC37";

void prepare(Rig& r, std::string centre = L("ERROR")) {
    r.resp["AT+CGMM"] = L("A7682E") + L("OK");
    r.resp["AT+CSCA?"] = std::move(centre);
    r.resp["AT+CMGS=23"] = "";
    CHECK(r.bootToIdle());
    CHECK(!r.forbiddenSeen());
}

int smscStatus(const Rig& r) {
    for (const auto& e : r.events.of(T::SimService)) {
        if (e.id == 6) {
            CHECK(e.number.empty() && e.text.empty());
            return e.value;
        }
    }
    return -99;
}

size_t sentParts(const Rig& r) {
    return std::count_if(r.uart.cmds.begin(), r.uart.cmds.end(),
                         [](const std::string& c) { return c.find("^Z") != std::string::npos; });
}
}

TEST(a7682_prompt_with_or_without_padding_is_consumed_once) {
    for (const std::string prompt : {">", "> ", " > ", "\t>\r\n"}) {
        Rig r;
        prepare(r);
        CHECK(r.m->sendSms(number, "hellohello", 2));
        r.step(20);
        CHECK_EQ(r.uart.cmds.back(), std::string("AT+CMGS=23"));
        r.feed(L("+CUSD: 0,\"X> Y\",15"));
        CHECK_EQ(sentParts(r), 0u);
        for (const char c : prompt) r.feed(std::string(1, c));
        CHECK_EQ(sentParts(r), 1u);
        CHECK_EQ(r.uart.cmds.back(), "00" + tpdu + "^Z");
        r.feed(L("> ") + L("+CMGS: 0") + L("OK"));
        r.step(100);
        CHECK_EQ(sentParts(r), 1u);
        CHECK_EQ(r.events.of(T::SmsSent).size(), 1u);
        CHECK(r.events.of(T::SmsSendFailed).empty());
    }
}

TEST(a7682_explicit_sim_smsc_keeps_tpdu_length) {
    for (const auto& item : std::vector<std::pair<std::string,std::string>>{
             {"+393331234567", "0791933313325476"}, {"+39333123456", "07919333133254F6"}}) {
        Rig r;
        prepare(r, L("+CSCA: \"" + item.first + "\", 145") + L("OK"));
        CHECK_EQ(smscStatus(r), 1);
        CHECK(r.m->sendSms(number, "hellohello", 1));
        CHECK_EQ(r.uart.cmds.back(), std::string("AT+CMGS=23"));
        r.feed("\r\n>");
        CHECK_EQ(r.uart.cmds.back(), "00" + tpdu + "^Z");
        r.feed(L("+CMS ERROR: 304"));
        CHECK_EQ(r.uart.cmds.back(), std::string("AT+CMGS=22"));
        r.feed("\r\n>");
        CHECK_EQ(r.uart.cmds.back(), item.second + "01000B916407281553F800000AE8329BFD4697D9EC37^Z");
        r.feed(L("+CMGS: 7,\"00AB\"") + L("OK"));
        CHECK_EQ(r.events.of(T::SmsSent).size(), 1u);
        CHECK(!r.forbiddenSeen());
    }
}

TEST(a7682_default_smsc_for_empty_unknown_or_local_centre) {
    for (const auto& item : std::vector<std::pair<std::string,int>>{
             {"ERROR",-1},{"+CSCA: \"\",145",0},{"+CSCA: \"32145678\",129",1},
             {"+CSCA: \"+12345;\",145",-1},{"+CSCA: \"+1234\",ABC",-1}}) {
        Rig r;
        prepare(r, item.first == "ERROR" ? L("ERROR") : L(item.first) + L("OK"));
        CHECK_EQ(smscStatus(r), item.second);
        CHECK(r.m->sendSms(number, "hellohello", 2));
        r.feed("\r\n> ");
        CHECK_EQ(r.uart.cmds.back(), "00" + tpdu + "^Z");
        r.feed(L("+CMS ERROR: 330"));
        auto ev = r.events.of(T::SmsSendFailed);
        CHECK(ev.size() == 1 && ev.front().value == 330 && !ev.front().flag);
        CHECK(!r.forbiddenSeen());
    }
}

TEST(a7682_cmgs_needs_a_prompt_and_a_valid_reference) {
    for (const std::string reply : {"+CMGS: 999", "+CMGS: 2,GG", "+CMGS: 3,ABC", "+CMGS: 7,12,34", ""}) {
        Rig r;
        prepare(r);
        CHECK(r.m->sendSms(number, "hellohello", 1));
        r.feed(L("+CMGS: 36") + "\r\n> " + L(reply) + L("OK"));
        auto ev = r.events.of(T::SmsSendFailed);
        CHECK(ev.size() == 1 && ev[0].value == -3 && ev[0].flag);
        CHECK(r.events.of(T::SmsSent).empty());
        CHECK_EQ(sentParts(r), 1u);
    }
    Rig r;
    prepare(r);
    CHECK(r.m->sendSms(number, "hellohello", 1));
    r.feed(L("+CMGS: 36") + L("OK"));
    CHECK_EQ(sentParts(r), 0u);
    CHECK(r.events.of(T::SmsSent).empty());
    CHECK_EQ(r.events.of(T::SmsSendFailed).size(), 1u);
}

TEST(a7682_timeout_does_not_repeat_an_ambiguous_submission) {
    Rig r;
    prepare(r);
    CHECK(r.m->sendSms(number, "hellohello", 45));
    CHECK(!r.m->sendSms(number, "hellohello", 45));
    r.feed("\r\n> ");
    r.step(50000, 50);
    r.feed(L("+CMGS: 33") + L("OK"));
    auto ev = r.events.of(T::SmsSendFailed);
    CHECK(ev.size() == 1 && ev[0].id == 45 && ev[0].flag && ev[0].value == -3);
    CHECK_EQ(sentParts(r), 1u);
    CHECK(r.events.of(T::SmsSent).empty());
}

TEST(a7682_network_loss_before_prompt_cancels_once_even_after_reattach) {
    for (bool final : {false, true}) {
        Rig r;
        prepare(r);
        CHECK(r.m->sendSms(number, "hellohello", 51));
        CHECK(r.m->sendSms(number, std::string(162, 'z'), 52));
        r.feed(L("+CREG: 0"));
        CHECK(r.m->registered());
        CHECK(r.events.of(T::SmsSendFailed).empty());
        r.feed(L("+CEREG: 0") + L("+CREG: 2") + L("> "));
        CHECK_EQ(r.uart.cmds.back(), "<ESC>");
        if (final) r.feed(L("OK"));
        r.feed(L("+CREG: 1") + L("+CEREG: 1"));
        r.step(2500);
        CHECK_EQ(std::count(r.uart.cmds.begin(), r.uart.cmds.end(), "<ESC>"), 1);
        CHECK_EQ(sentParts(r), 0u);
        const auto failures = r.events.of(T::SmsSendFailed);
        CHECK(failures.size() == 2 && failures[0].id == 51 && failures[1].id == 52);
        for (const auto& failure : failures)
            CHECK(failure.value == -4 && !failure.flag && failure.text == "CMGS: network lost before data");
        CHECK(r.events.of(T::SmsSent).empty());
    }
}

TEST(a7682_detach_in_same_read_as_final_keeps_accepted_sms_but_stops_queued_one) {
    Rig r;
    prepare(r);
    CHECK(r.m->sendSms(number, "hellohello", 53));
    CHECK(r.m->sendSms(number, "hellohello", 54));
    r.feed("\r\n> ");
    r.feed(L("+CMGS: 7") + L("OK") + L("+CREG: 0") + L("+CEREG: 0") + L("+CEREG: 1"));
    CHECK_EQ(std::count(r.uart.cmds.begin(), r.uart.cmds.end(), "AT+CMGS=23"), 1);
    CHECK_EQ(std::count(r.uart.cmds.begin(), r.uart.cmds.end(), "<ESC>"), 0);
    CHECK_EQ(sentParts(r), 1u);
    const auto sent = r.events.of(T::SmsSent);
    const auto failed = r.events.of(T::SmsSendFailed);
    CHECK(sent.size() == 1 && sent[0].id == 53);
    CHECK(failed.size() == 1 && failed[0].id == 54 && !failed[0].flag);
}

TEST(a7682_loss_between_parts_is_partial_and_never_resumes) {
    for (bool firstAccepted : {false, true}) {
        Rig r;
        prepare(r);
        CHECK(r.m->sendSms(number, std::string(161, 'z'), 55));
        r.feed("\r\n> ");
        if (firstAccepted) r.feed(L("+CMGS: 9") + L("OK"));
        r.feed(L("+CEREG: 0") + L("+CREG: 0"));
        r.feed(L("+CREG: 1") + L("+CMGS: 9") + L("OK"));
        CHECK_EQ(std::count(r.uart.cmds.begin(), r.uart.cmds.end(), "<ESC>"), firstAccepted ? 1 : 0);
        CHECK_EQ(sentParts(r), 1u);
        const auto failed = r.events.of(T::SmsSendFailed);
        CHECK(failed.size() == 1 && failed[0].id == 55 && failed[0].flag);
        CHECK(r.events.of(T::SmsSent).empty());
    }
}

TEST(a7682_sms_only_registration_and_committed_final_still_work) {
    for (bool accepted : {false, true}) {
        Rig r;
        prepare(r);
        CHECK(r.m->sendSms(number, "hellohello", 56));
        r.feed(L("+CREG: 0") + L("+CEREG: 6") + "\r\n> ");
        CHECK_EQ(sentParts(r), 1u);
        r.feed(L("+CEREG: 0"));
        CHECK(r.events.of(T::SmsSendFailed).empty());
        r.feed(accepted ? L("+CMGS: 12") + L("OK") : L("+CMS ERROR: 332"));
        CHECK_EQ(std::count(r.uart.cmds.begin(), r.uart.cmds.end(), "<ESC>"), 0);
        CHECK_EQ(r.events.of(T::SmsSent).size(), accepted ? 1u : 0u);
        const auto failed = r.events.of(T::SmsSendFailed);
        CHECK(accepted ? failed.empty() : failed.size() == 1 && failed[0].value == 332 && failed[0].flag);
    }
}

TEST(a7682_prompt_timeout_and_cme_error_are_distinct) {
    Rig r;
    prepare(r);
    CHECK(r.m->sendSms(number, "hellohello", 1));
    r.step(r.cfg.prompt_timeout_ms + 100);
    auto ev = r.events.of(T::SmsSendFailed);
    CHECK(ev.size() == 1 && ev[0].value == -2 && !ev[0].flag);
    CHECK_EQ(r.uart.cmds.back(), std::string("<ESC>"));
    CHECK(r.m->sendSms(number, "hellohello", 2));
    r.feed(L("+CME ERROR: 14"));
    ev = r.events.of(T::SmsSendFailed);
    CHECK(ev.size() == 2 && ev.back().value == -5 && ev.back().value2 == 14 && !ev.back().flag);
    CHECK_EQ(sentParts(r), 0u);
}

TEST(a7682_cmtis_and_notifications_during_submission_and_read) {
    Rig r;
    prepare(r);
    r.resp["AT+CMGR=3"] = L("+CMGR: 0,,28") + L("+CSQ: 21,0") + L(incoming) + L("OK");
    CHECK(r.m->sendSms(number, "hellohello", 1));
    r.feed(L("+CMTI: \"SM\",3") + "\r\n> " + L("+CMGS: 126") + L("+CEREG: 1") + L("OK"));
    r.step(300);
    CHECK_EQ(sentParts(r), 1u);
    CHECK_EQ(r.events.of(T::SmsSent).size(), 1u);
    CHECK(r.sms.stored.size() == 1 && r.sms.stored.front().text == "hellohello");
    CHECK(r.tr.find("STORE") >= 0 && r.tr.find("TX AT+CMGD=3") > r.tr.find("STORE"));
}

TEST(a7682_shutdown_and_unsent_messages_are_reported_once) {
    Rig r;
    prepare(r);
    CHECK(r.m->sendSms(number, "hellohello", 1));
    CHECK(r.m->sendSms(number, std::string(340, 'x'), 2));
    r.m->powerOff();
    CHECK(!r.m->sendSms(number, "hellohello", 3));
    r.feed("\r\n> " + L("OK"));
    r.step(500);
    CHECK_EQ(sentParts(r), 0u);
    auto ev = r.events.of(T::SmsSendFailed);
    CHECK(ev.size() == 2 && ev[0].id == 1 && ev[1].id == 2);
    for (const auto& e : ev) CHECK(e.value == -4 && !e.flag);
    CHECK(r.m->state() == ModemState::Off);
}

TEST(a7682_removed_sim_cannot_continue_queued_messages) {
    Rig r;
    prepare(r, L("+CSCA: \"+39333123456\",145") + L("OK"));
    CHECK(r.m->sendSms(number, "hellohello", 7));
    r.feed("\r\n>");
    CHECK(r.m->sendSms(number, "hellohello", 8));
    r.feed(L("+SIMCARD: NOT AVAILABLE") + L("+CMGS: 7") + L("OK"));
    r.step(500);
    const auto ev = r.events.of(T::SmsSendFailed);
    CHECK(ev.size() == 2 && ev[0].id == 7 && ev[0].flag && ev[1].id == 8 && !ev[1].flag);
    CHECK(r.events.of(T::SmsSent).empty());
    CHECK_EQ(sentParts(r), 1u);
    r.resp["AT+CSCA?"] = L("ERROR");
    r.resp["AT+CPIN?"] = L("+CPIN: READY") + L("OK");
    r.step(13000);
    CHECK(r.m->sendSms(number, "hellohello", 9));
    r.step(500);
    r.feed("\r\n> ");
    CHECK_EQ(r.uart.cmds.back(), "00" + tpdu + "^Z");
}

TEST(a7682_multipart_only_reports_success_after_every_reference) {
    for (const std::string& body : std::vector<std::string>{std::string(153, 'A') + "€[test]", std::string(140, 'a') + "漢字🎵"}) {
        for (bool fail : {false,true}) {
            Rig r;
            prepare(r, L("+CSCA: \"+39333123456\",145") + L("OK"));
            int part = 0, len = 0;
            std::string result;
            r.hook = [&](const std::string& cmd) -> std::optional<std::string> {
                if (cmd.rfind("AT+CMGS=", 0) == 0) {
                    len = std::stoi(cmd.substr(8));
                    return "\r\n>";
                }
                if (cmd.find("^Z") == std::string::npos) return std::nullopt;
                SmsPdu pdu;
                CHECK(decodePdu(cmd.substr(0,cmd.size()-2), len, pdu) == PduError::None);
                ++part;
                CHECK(pdu.concat.present && pdu.concat.seq == part);
                CHECK(pdu.smsc.empty());
                CHECK_EQ(pdu.address, number);
                result += pdu.text;
                if (fail && part == 2) return L("+CMS ERROR: 331");
                return L("+CMGS: " + std::to_string(part)) + L("OK");
            };
            CHECK(r.m->sendSms(number, body, 50));
            r.step(500);
            if (fail) {
                auto ev = r.events.of(T::SmsSendFailed);
                CHECK(ev.size() == 1 && ev[0].value == 331 && ev[0].flag);
                CHECK(r.events.of(T::SmsSent).empty());
                CHECK_EQ(part, 2);
            } else {
                CHECK_EQ(result, body);
                CHECK_EQ(r.events.of(T::SmsSent).size(), 1u);
                CHECK(r.events.of(T::SmsSendFailed).empty());
            }
        }
    }
}

TEST(a7682_partial_uart_read_cannot_delete_sms) {
    Rig r;
    prepare(r);
    r.resp["AT+CMGR=3"] = L("+CMGR: 0,,28") + L(incoming.substr(0, incoming.size() - 2)) + L("OK");
    r.feed(L("+CMTI: \"SM\",3"));
    r.step(100);
    CHECK(r.tr.find("TX AT+CMGD=3") < 0);
    CHECK(r.sms.stored.empty());
    CHECK(r.events.hasWarning(Warning::SmsReadFailed));
    r.resp["AT+CMGL=4"] = L("+CMGL: 3,1,,28") + L(incoming) + L("OK");
    r.step(r.cfg.sms_sweep_ms + 1000, 100);
    CHECK(r.sms.stored.size() == 1 && r.sms.stored.front().text == "hellohello");
    CHECK(r.tr.find("TX AT+CMGD=3") > r.tr.find("STORE"));
}

TEST(a7682_complete_last_submission_before_poweroff) {
    Rig r;
    prepare(r);
    CHECK(r.m->sendSms(number, "hellohello", 7));
    r.feed("\r\n> ");
    CHECK_EQ(sentParts(r), 1u);
    r.m->powerOff();
    r.feed(L("+CMGS: 25") + L("OK"));
    r.step(500);
    CHECK_EQ(r.events.of(T::SmsSent).size(), 1u);
    CHECK(r.events.of(T::SmsSendFailed).empty());
    CHECK(r.m->state() == ModemState::Off);
}

TEST(a7682_incoming_call_does_not_consume_sms_confirmation) {
    Rig r;
    prepare(r);
    CHECK(r.m->sendSms(number, "hellohello", 8));
    r.feed("\r\n> " + L("RING") + L("+CLIP: \"+393332223334\",145"));
    CHECK(r.m->state() == ModemState::Incoming);
    CHECK(r.m->answer());
    CHECK(r.tr.find("TX ATA") < 0);
    r.feed(L("+CMGS: 255") + L("OK"));
    CHECK_EQ(sentParts(r), 1u);
    CHECK_EQ(r.events.of(T::SmsSent).size(), 1u);
    CHECK_EQ(r.uart.cmds.back(), std::string("ATA"));
    r.step(100);
    CHECK(r.m->state() == ModemState::Active);
    r.feed(L("NO CARRIER"));
    CHECK(r.m->state() == ModemState::Idle);
    CHECK(!r.board.audio);
}

int main() { return jacce_test::runAll(); }

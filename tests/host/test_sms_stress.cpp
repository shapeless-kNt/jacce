#include "FakeModem.h"
#include "check.h"

using namespace jacce::modem;
using fake::L;
using fake::Rig;

// Deterministic stress on the real PDU and AT state machines. FakeModem
// simulates AT responses, not physical CMUX framing, RF or operator delivery.
TEST(sms_submit_stream_round_trip_and_wake) {
    unsigned messages = 0, parts = 0;
    for (unsigned scenario = 0; scenario < 12; ++scenario) {
        ModemConfig config;
        config.probe_after_sleep = true;
        config.cmux = scenario % 2;
        Rig r(nullptr, config);
        const std::string source = "+" + std::string("393331234567891").substr(0, scenario + 4);
        r.resp["AT+CSCA?"] = L("+CSCA: \"" + source + "\",145") + L("OK");
        r.resp["AT+CGMM"] = L("A7682E") + L("OK");
        CHECK(r.bootToIdle());
        for (unsigned n = 1; n <= 200; ++n) {
            static const char* const glyphs[] = {"A", "€", "🎵", "漢"};
            std::string body, result;
            for (unsigned i = 0; i < (n * 73) % 259 + 1; ++i) body += glyphs[n % 4];
            const std::string target = (n % 2 ? "+" : "") + std::string("393331234567891").substr(0, (n % 12) + 4);
            unsigned count = 0, total = 0;
            int len = 0;
            r.hook = [&](const std::string& command) -> std::optional<std::string> {
                if (command.rfind("AT+CMGS=", 0) == 0) {
                    len = std::stoi(command.substr(8));
                    return n % 3 == 0 ? "\r\n>" : n % 3 == 1 ? "\r\n> " : "\r\n > ";
                }
                if (command.find("^Z") == std::string::npos) return std::nullopt;
                SmsPdu pdu;
                CHECK(decodePdu(command.substr(0, command.size() - 2), len, pdu) == PduError::None);
                ++count;
                CHECK(pdu.address == target && pdu.smsc.empty());
                if (count == 1) total = pdu.concat.present ? pdu.concat.total : 1;
                if (total > 1) CHECK(pdu.concat.seq == count && pdu.concat.total == total);
                result += pdu.text;
                return L("+CEREG: 1") + L("+CMGS: " + std::to_string((n + count) % 256)) + L("OK");
            };
            // Every fifth submission starts after an idle/sleep interval.
            r.step(n % 5 == 0 ? 2300 : 20, 10);
            CHECK(r.m->sendSms(target, body, n));
            r.step(1000, 10);
            CHECK(result == body && total > 0 && count == total);
            CHECK(r.events.of(ModemEvent::Type::SmsSendFailed).empty());
            const auto sent = r.events.of(ModemEvent::Type::SmsSent);
            CHECK(sent.size() == 1 && sent.front().id == n);
            ++messages;
            parts += count;
            r.events.ev.clear();
            r.hook = nullptr;
        }
    }
    CHECK_EQ(messages, 2400u);
    CHECK_EQ(parts, 6336u);
}

int main() { return jacce_test::runAll(); }

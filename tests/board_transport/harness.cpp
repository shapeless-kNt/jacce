// Include the production task unchanged. Run each scenario in a fresh process
// so the task's static state and simulated hardware start from power-off.
#include "Arduino.h"

// The standalone PPP harness provides its own critical section stubs.
using portMUX_TYPE = int;
constexpr int portMUX_INITIALIZER_UNLOCKED = 0;
constexpr uint32_t FUN_PD = 1u << 7, FUN_PU = 1u << 8, FUN_IE = 1u << 9;
struct SensePads {
    volatile uint32_t ri = 0x1000u | FUN_IE | FUN_PU;
    volatile uint32_t rx = 0x2000u | FUN_IE | FUN_PU;
    uint32_t enabled = 0, driven = (1u << 7) | (1u << 11);
    unsigned elapsed = 0, windows = 0;
    bool locked = false;
    uint32_t levels() const {
        return driven | ((ri & FUN_PU) ? 1u << 7 : 0u) | ((rx & FUN_PU) ? 1u << 11 : 0u);
    }
} pads;
#define IO_MUX_GPIO7_REG (&pads.ri)
#define IO_MUX_GPIO11_REG (&pads.rx)
#define GPIO_ENABLE_REG pads.enabled
#define GPIO_IN_REG pads.levels()
#define REG_READ(reg) (reg)
void portENTER_CRITICAL(portMUX_TYPE *) {
    assert(!pads.locked);
    pads.locked = true;
    pads.elapsed = 0;
}
void esp_rom_delay_us(uint32_t us) {
    assert(pads.locked && (pads.ri & (FUN_PD | FUN_PU)) == FUN_PD &&
           (pads.rx & (FUN_PD | FUN_PU)) == FUN_PD);
    assert((!pads.elapsed && us == 80) || (pads.elapsed == 80 && us == 120));
    pads.elapsed += us;
}
void portEXIT_CRITICAL(portMUX_TYPE *) {
    assert(pads.locked && (pads.elapsed == 0 || pads.elapsed == 200));
    if (pads.elapsed) ++pads.windows;
    pads.locked = false;
}

#include "app/Telephony.cpp"
#include "hal/Xl9555.cpp"
#include "hal/FuelGauge.cpp"
#include "FakeModem.h"
#include <iostream>
using namespace jacce;
using namespace jacce::fw;
using fake::L;
using jacce::modem::Cmux;
using jacce::modem::ModemState;
namespace jacce::fw::pm {
void hold(Hold, bool) {}
void keepInSleep(uint8_t, bool) {}
void wakeAttach(uint8_t, bool, void (*)()) {}
void wakeDetach(uint8_t) {}
void maskFromIsr(uint8_t) {}
void rearm(uint8_t) {}
} // namespace jacce::fw::pm
namespace jacce::fw::phonejournal {
bool append(Kind, const JsonDocument &, const char *, bool *) {
    return true;
}
} // namespace jacce::fw::phonejournal
namespace jacce::fw::datalink {
State st = State::Down;
uint32_t resolver[2] = {};
bool stall = false;
bool init() {
    return true;
}
bool stop(bool onlyIfStarting) {
    if (st == State::Down || (onlyIfStarting && st != State::Starting)) return false;
    st = State::Down;
    return true;
}
void start(Writer) {
    st = stall ? State::Starting : State::Up;
}
void input(const uint8_t *, size_t) {}
bool closing() {
    return false;
}
void closeDone() {}
void setModemDns(uint32_t a, uint32_t b) {
    resolver[0] = a;
    resolver[1] = b;
}
State state() {
    return st;
}
} // namespace jacce::fw::datalink
struct Done {};
hal::Xl9555 io;
fake::Rig rig;
std::string mode;
int phase = 0, probes = 0, sends = 0, callAttempts = 0;
int disableSleep = 0, modeChanges = 0;
int consoleReads = 0;
int pdpWrites = 0, cfunOff = 0, cfunOn = 0, cfunVerified = 0;
uint32_t injected = 0, dataRequest = 0;
bool usesData() {
    return mode == "normal" || mode == "mux-powerdown" || mode == "no-ri" ||
           mode == "rat-data" || mode == "ims-data" || mode == "apn-auto-boot";
}
using EventType = modem::ModemEvent::Type;
bool hasEvent(EventType type, uint32_t id, const char *text) {
    return std::any_of(phone::events.begin(), phone::events.end(), [&](const modem::ModemEvent &e) {
        return e.type == type && e.id == id && e.text.find(text) != std::string::npos;
    });
}
bool rejectedRAT() {
    return std::any_of(phone::events.begin(), phone::events.end(), [](const modem::ModemEvent &e) {
        return e.type == EventType::SimService && e.id == 8 && !e.flag && e.text == "LOCAL / radio busy";
    });
}
bool rejectedIms() {
    return std::any_of(phone::events.begin(), phone::events.end(), [](const modem::ModemEvent &e) {
        return e.type == EventType::SimService && e.id == 9 && !e.flag && e.text == "LOCAL / radio busy";
    });
}
bool rejectedBothApns() {
    return std::count_if(phone::events.begin(), phone::events.end(), [](const modem::ModemEvent &e) {
        return e.type == EventType::SimService && e.id == 10 && e.value == 0 && e.text == "LOCAL / radio busy";
    }) == 2;
}
bool framed = false, refused = false, cancelled = false;
const std::string number = "+393331234567";
struct Peer : Cmux::Sink {
    Cmux parser{[](const uint8_t *d, size_t n) { Serial1.rx.insert(Serial1.rx.end(), d, d + n); }, *this};
    std::string partial[3];
    int expected = 0;
    void onCmuxControl(uint8_t dlci, uint8_t type) override {
        assert(type == Cmux::kSabm);
        assert(dlci == expected);
        if (dlci == 0 && ++probes == 1)
            return; // lose the first SABM, require retry
        if ((mode == "fail-control" && dlci == 0) || (mode == "fail-at" && dlci == 1) ||
            (mode == "fail-data" && dlci == 2))
            return;
        if (dlci == 1 && (mode == "cancel" || mode == "rat-data" || mode == "ims-data")) {
            assert(phone::dataDown());
            cancelled = true;
        }
        ++expected;
        uint8_t frame[] = {0xf9, uint8_t(dlci << 2 | 1), uint8_t(Cmux::kUa | Cmux::kPf), 1, 0, 0xf9};
        frame[4] = Cmux::fcs(frame + 1, 3);
        Serial1.rx.insert(Serial1.rx.end(), frame, frame + 6);
    }
    void send(std::string text, uint8_t dlci = 1) {
        if (text.empty())
            return;
        if (framed)
            parser.send(dlci, reinterpret_cast<const uint8_t *>(text.data()), text.size());
        else
            Serial1.rx.insert(Serial1.rx.end(), text.begin(), text.end());
    }
    void onCmuxData(uint8_t dlci, const uint8_t *d, size_t n) override {
        assert(dlci == 1 || dlci == 2);
        if (framed)
            assert(expected > dlci);
        for (size_t i = 0; i < n; ++i) {
            char c = d[i];
            std::string &p = partial[dlci];
            if (c != '\r' && c != '\x1A') {
                p += c;
                continue;
            }
            assert(p != "AT+CSCLK=1");
            if (p == "AT+CIMI" && cfunVerified) {
                // CFUN=1 alone cannot confirm the write while the SIM identity
                // is still unknown. No result or PPP before this reply.
                assert(phone::theModem->autoNetworkPending() && !framed);
                assert(!hasEvent(EventType::SimService, 10, ""));
            }
            if (p == "AT+CSCLK=0")
                ++disableSleep;
            if (p == "AT*IMSCFG=\"switch\",on") {
                assert(dlci == 1 && mode == "ims-data" && phase == 13 && !modeChanges);
                ++modeChanges;
            } else if (p == "AT*IMSRCFG=\"switch\"" && mode == "ims-data") {
                send(L(modeChanges ? "*IMSRCFG: \"switch\",\"on\"" :
                                     "*IMSRCFG: \"switch\",\"off\"") + L("OK"));
            } else if (p == "AT+CNMP=2") {
                assert(dlci == 1 && mode == "rat-data" && phase == 13 && !modeChanges);
                ++modeChanges; // Hold response while the UI also asks for PPP.
            } else if (p == "AT+CNMP?" && mode == "rat-data")
                send(L(modeChanges ? "+CNMP: 2" : "+CNMP: 38") + L("OK"));
            else if (dlci == 2 && mode == "apn-read") {
                assert(p == "AT+CGDCONT?" && !consoleReads);
                ++consoleReads;
                send(rig.answerFor(p), 2);
            } else if (dlci == 2 && mode == "apn-ppp-retry") {
                if (p == "AT+CGCONTRDP") {
                    if (phase == 1) {
                        send(L("+CGCONTRDP: 8,6,\"ims\",\"10.0.0.1\",,\"192.0.2.1\"") +
                             L("+CGCONTRDP: 1,5,\"web.example\",\"" + std::string(220, '0') +
                               "\", ,\"10.20.30.40\", \"10.20.30.41\"") + L("OK"), 2);
                    } else assert(phase == 3); // Next probe times out.
                } else {
                    assert(p == "ATD*99#");
                    datalink::stall = phase == 1;
                    send(L("CONNECT 115200"), 2);
                }
            } else if (dlci == 2 && mode == "apn-dns-ring") {
                assert(p == "AT+CGCONTRDP" && phase == 1);
                send(L("RING") + L("+CLIP: \"" + number + "\",145"));
                send(L("OK"), 2);
                ++phase;
            } else if (dlci == 2) {
                assert(usesData());
                assert(!phone::theModem->autoNetworkPending());
                assert(p == "AT+CGCONTRDP" || p == "ATD*99#");
                send(p == "ATD*99#" ? L("CONNECT") : L("OK"), 2);
            } else if (mode == "apn-auto-boot" && !phase && p == "AT+CGDCONT?") {
                assert(!framed && phone::theModem->autoNetworkPending());
                assert(phone::dataUp());
                dataRequest = t;
                ++phase; // Hold the response as the UI tries to bring up PPP.
            } else if (p.find("AT+CGDCONT=") == 0) {
                assert(mode == "apn-manual" && phase == 1 && dlci == 1 && !pdpWrites);
                assert(p == "AT+CGDCONT=1,\"IPV4V6\",\"data.example\"");
                ++pdpWrites;
                rig.resp["AT+CGDCONT?"] = L("+CGDCONT: 1,\"IPV4V6\",\"data.example\"") + L("OK");
                send(L("OK"));
            } else if (p == "AT+CFUN=0" || p == "AT+CFUN=1" || p == "AT+CFUN?") {
                assert((mode == "apn-manual" || mode == "apn-recheck") && phase == 1 && dlci == 1);
                assert(phone::theModem->autoNetworkPending() && !framed);
                if (p == "AT+CFUN=0") {
                    assert(!cfunOff && !cfunOn && !cfunVerified);
                    ++cfunOff;
                } else if (p == "AT+CFUN=1") {
                    assert(cfunOff == 1 && !cfunOn && !cfunVerified);
                    ++cfunOn;
                } else {
                    assert(cfunOff == 1 && cfunOn == 1 && !cfunVerified);
                    ++cfunVerified;
                    send(L("+CFUN: 1"));
                }
                send(L("OK"));
            } else if (c == '\x1A') {
                ++sends;
                assert(p.size() >= 200);
                if (mode == "tx-cms332") {
                    Wire.mv = 3759;
                    send(L("+CMS ERROR: 332"));
                } else send(L("+CMGS: 77") + L("OK"));
            } else if (p.find("AT+CMGS=") == 0)
                send("\r\n>");
            else if (p == "AT+CMUX=0") {
                assert(!framed);
                assert(dataRequest && !phone::theModem->autoNetworkPending());
                if (mode.find("apn-") != 0) assert(t - dataRequest >= 2900);
                if (mode == "refused") {
                    send(L("ERROR"));
                    refused = true;
                } else {
                    send(L("OK"));
                    framed = true;
                }
            } else if (p == "AT" && (mode == "cold-start" || mode == "release-retry" || mode == "slow-key") &&
                       (!Wire.releaseAt || t - Wire.releaseAt < 8000)) {
                // A cold A7682E needs one PWRKEY pulse then time to boot.
                assert(Wire.powerPulses <= 1);
                assert(t >= 1500);
            } else if (p == "ATA" || p == "ATD" + number + ";") {
                if (mode == "audio-retry" || mode == "audio-fault") {
                    assert(!(Wire.bits & (1u << XL9555_AUDIO_SEL)));
                    assert(Wire.failedAmpWrites == 3);
                } else {
                    assert(Wire.bits & (1u << XL9555_AUDIO_SEL));
                    assert(Wire.bits & (1u << XL9555_AMP_EN));
                }
                ++callAttempts;
                if (mode == "tx-reset" || (mode == "tx-reset-guard" && phase == 1)) {
                    Wire.mv = 3661;
                    send(L("RDY"));
                } else {
                    if (mode == "ims-csfb")
                        rig.resp["AT+CLCC"] = L("+CLCC: 1,0,0,0,0") + L("OK");
                    send(mode == "call-error" ? L("+CME ERROR: 3") : L("OK") + L("VOICE CALL: BEGIN"));
                }
            } else if (p == "AT+CHUP")
                send(L("OK") + L("NO CARRIER"));
            else if (p == "AT+CLCC" &&
                     (phone::theModem->state() == ModemState::Incoming || (mode == "no-ri" && phase == 1)))
                send(L("+CLCC: 1,1,4,0,0,\"" + number + "\",145") + L("OK"));
            else if (p == "AT+CLCC" && phone::theModem->state() == ModemState::Active)
                send(L("+CLCC: 1,1,0,0,0,\"" + number + "\",145") + L("OK"));
            else
                send(rig.answerFor(p));
            p.clear();
        }
    }
} peer;
// The task yields here. Feed wire replies, advance the fake clock and
// introduce phone events only when their preconditions are satisfied.
void ulTaskNotifyTake(int, uint32_t delayMs) {
    assert(t < (mode == "call-error" || mode == "apn-ppp-retry" ? 80000 : 40000));
    auto &m = *phone::theModem;
    assert(!m.dtrHigh());
    if (mode == "missing-xl") {
        assert(hasEvent(EventType::Diagnostics, 3, "XL9555 missing / ES8311 --"));
        assert(m.state() == ModemState::Off && Wire.bits == 0 && Serial1.tx.empty());
        throw Done{};
    }
    if (m.state() == ModemState::Off)
        framed = false;
    auto tx = std::move(Serial1.tx);
    Serial1.tx.clear();
    if (!tx.empty()) {
        if (framed)
            peer.parser.feed(tx.data(), tx.size());
        else
            peer.onCmuxData(1, tx.data(), tx.size());
    }
    assert(peer.parser.badFrames() == 0);
    t += Serial1.rx.empty() ? std::max(1u, std::min(delayMs, 50u)) : 1;
    const auto st = m.state();
    const bool awake = st == ModemState::Idle && !m.muxPending();
    if (st == ModemState::Booting) assert(m.autoNetworkPending());
    if (mode == "apn-recheck" || mode == "apn-manual") {
        if (!phase && awake && t > 5500 && Serial1.rx.empty()) {
            assert(hasEvent(EventType::Diagnostics, 12, "IPV4V6 / SAVED"));
            if (mode == "apn-manual") assert(phone::simService(modem::SimAction::SetApn, "data.example"));
            else assert(phone::simService(modem::SimAction::AutoApn));
            ++phase;
        } else if (phase && cfunVerified && awake && !m.autoNetworkPending()) {
            assert(!Wire.railOffs && !Wire.powerPulses && pdpWrites == int(mode == "apn-manual"));
            assert(std::count_if(phone::events.begin(), phone::events.end(), [](const auto &e) {
                return e.type == EventType::SimService && e.id == 10 && e.value == 1;
            }) == 1);
            throw Done{};
        }
        return;
    }
    if (mode == "sms-only") {
        if (!phase && awake && t > 5500) {
            assert(m.smsOnlyRegistration() && m.registered());
            assert(phone::dial(number));
            ++phase;
        } else if (phase && awake && t > 6000) {
            assert(!callAttempts && !Wire.railOffs);
            assert(hasEvent(EventType::Diagnostics, 2, "LOCAL / SMS only"));
            assert(!hasEvent(EventType::Diagnostics, 2, "AT queue full"));
            assert(std::count_if(phone::events.begin(), phone::events.end(), [](const auto& e) {
                return e.type == EventType::Warning && e.warning == modem::Warning::DialRefused &&
                       e.text == "LOCAL / SMS only";
            }) == 1);
            throw Done{};
        }
        return;
    }
    if (mode == "ims-no-call" || mode == "ims-csfb" || mode == "tx-reset-guard") {
        if (!phase && awake && t > 5500) {
            assert(phone::dial(number));
            ++phase;
        } else if (mode == "ims-no-call" && phase && awake && t > 7500) {
            assert(!callAttempts && !Wire.railOffs && !Wire.powerPulses);
            assert(hasEvent(EventType::Diagnostics, 2, "IMS not ready"));
            throw Done{};
        } else if (mode == "ims-csfb" && phase && st == ModemState::Active) {
            assert(callAttempts == 1 && !Wire.railOffs && !Wire.powerPulses);
            throw Done{};
        } else if (mode == "tx-reset-guard") {
            if (phase == 1 && awake && t > 15500) {
                assert(callAttempts == 1 && hasEvent(EventType::Diagnostics, 0, "RDY / modem reboot"));
                assert(phone::dial(number));
                ++phase;
            } else if (phase == 2 && awake && t > 17500) {
                assert(callAttempts == 1 && !Wire.railOffs && !Wire.powerPulses);
                assert(hasEvent(EventType::Diagnostics, 2, "IMS not ready"));
                rig.resp["AT+CIREG?"] = L("+CIREG: 2,1") + L("OK");
                assert(phone::dial(number));
                ++phase;
            } else if (phase == 3 && st == ModemState::Active) {
                assert(callAttempts == 2 && !Wire.railOffs && !Wire.powerPulses);
                throw Done{};
            }
        }
        return;
    }
    if (mode == "apn-ppp-retry") {
        if (!phase && awake && t > 5500) {
            assert(phone::dataUp());
            dataRequest = t;
            ++phase;
        } else if (phase == 1 && datalink::state() == datalink::State::Starting) {
            assert(datalink::resolver[0] == 0x281e140a && datalink::resolver[1] == 0x291e140a);
            injected = t;
            ++phase;
        } else if (phase == 2 && datalink::state() == datalink::State::Down) {
            assert(t - injected >= 44950 && m.muxReady() && awake);
            assert(phone::dataUp());
            ++phase;
        } else if (phase == 3 && datalink::state() == datalink::State::Up) {
            assert(!datalink::resolver[0] && !datalink::resolver[1] && !Wire.railOffs);
            throw Done{};
        }
        return;
    }
    if (mode == "apn-dns-ring") {
        if (!phase && awake && t > 5500) {
            assert(phone::dataUp());
            dataRequest = t;
            ++phase;
        } else if (phase == 2 && st == ModemState::Incoming && Serial1.rx.empty()) {
            assert(!phone::dataStarting() && datalink::state() == datalink::State::Down);
            assert(phone::theUart->data() == phone::Uart::Data::Idle);
            throw Done{};
        }
        return;
    }
    if (mode == "apn-read") {
        if (!phase && awake && t > 5500) {
            assert(phone::pdp(""));
            dataRequest = t;
            ++phase;
        } else if (phase && consoleReads == 1 && Serial1.rx.empty() &&
                   phone::theUart->data() == phone::Uart::Data::Idle) {
            assert(framed && datalink::state() == datalink::State::Down);
            throw Done{};
        }
        return;
    }
    if (mode == "apn-auto-boot") {
        if (phase == 1) {
            assert(!framed && m.autoNetworkPending());
            if (t - dataRequest > 200) {
                assert(phone::dataStarting() && datalink::state() == datalink::State::Down);
                peer.send(rig.answerFor("AT+CGDCONT?"));
                ++phase;
            }
        } else if (phase == 2 && datalink::state() == datalink::State::Up) {
            assert(!m.autoNetworkPending() && framed && !Wire.railOffs);
            throw Done{};
        }
        return;
    }
    if (phase == 1 && mode == "tx-cms332") {
        if (t - injected < 8000) return;
        assert(sends == 1 && !Wire.railOffs && !Wire.powerPulses && awake);
        assert(hasEvent(EventType::SmsSendFailed, 37, "332"));
        assert(hasEvent(EventType::Diagnostics, 9, "SMS 4031/min 3759 mV / EN1 KEY0"));
        throw Done{};
    }
    if (phase == 1 && mode == "tx-reset") {
        if (t - injected < 10000) return;
        assert(callAttempts == 1 && !Wire.railOffs && !Wire.powerPulses && awake);
        assert(hasEvent(EventType::Diagnostics, 0, "RDY / modem reboot"));
        assert(hasEvent(EventType::Diagnostics, 9, "ATD 4031/min 3661 mV / EN1 KEY0"));
        assert(!(Wire.bits & (1u << XL9555_AMP_EN)));
        throw Done{};
    }
    if (phase == 1 && (mode == "tx-config" || mode == "tx-en" || mode == "tx-no-bat" ||
                       mode == "tx-gauge-fail" || mode == "tx-no-i2c")) {
        if (st != ModemState::Active) return;
        assert(hasEvent(EventType::Diagnostics, 9, "ATD 4031/min 4031 mV / EN1 KEY0"));
        if (mode == "tx-config") Wire.config = Wire.bits = 0xffff;
        if (mode == "tx-en") Wire.bits &= ~1u;
        if (mode == "tx-no-bat") Wire.flags = 0;
        if (mode == "tx-gauge-fail") Wire.gauge = false;
        if (mode == "tx-no-i2c") Wire.ack = false;
        if (mode != "tx-no-bat") Wire.mv = 3864;
        injected = t;
        phase = 17;
        return;
    }
    if (phase == 17) {
        if (t - injected < 1300) return;
        assert(st == ModemState::Active && callAttempts == 1 && !Wire.railOffs && !Wire.powerPulses);
        assert((Wire.bits & 0x541) == 0x441 && Wire.config == 0xf800);
        if (mode == "tx-config") {
            assert(hasEvent(EventType::Diagnostics, 9, "ATD 4031/min 3864 mV / EN1 KEY0 / IO restored"));
            assert(!((Wire.bits ^ io.outputs()) & 0x7ff));
        }
        if (mode == "tx-en")
            assert(hasEvent(EventType::Diagnostics, 9, "ATD 4031/min 3864 mV / EN1 KEY0 / EN restored"));
        if (mode == "tx-no-bat") assert(hasEvent(EventType::Diagnostics, 9, "ATD BAT_DET=0 / EN1 KEY0"));
        if (mode == "tx-gauge-fail")
            assert(hasEvent(EventType::Diagnostics, 9, "ATD 4031/min 4031 mV / EN1 KEY0 / BQ?"));
        if (mode == "tx-no-i2c") assert(hasEvent(EventType::Diagnostics, 9, "IO?"));
        Wire.gauge = Wire.ack = true;
        assert(phone::hangUp());
        phase = 16;
        return;
    }
    if (phase == 1 && mode == "power-health") {
        assert(!(Wire.bits & (1 << XL9555_MODEM_PWRKEY)));
        assert(hasEvent(EventType::Diagnostics, 0, "held PWRKEY released"));
        assert(hasEvent(EventType::Diagnostics, 3, "UART RX ovf 2 line 1 TX short 0"));
        if (hasEvent(EventType::SmsSent, 15, "")) {
            assert(sends == 1 && !Wire.railOffs);
            throw Done{};
        }
        return;
    }
    if (phase == 1 && mode == "registration-race") {
        assert(!sends && !Wire.railOffs);
        assert(hasEvent(EventType::Diagnostics, 1, "LOCAL / not registered"));
        assert(hasEvent(EventType::SmsSendFailed, 72, "LOCAL / not registered"));
        throw Done{};
    }
    if (phase == 1 && mode == "call-race") {
        assert(!callAttempts && !Wire.railOffs && st == ModemState::Incoming);
        assert(hasEvent(EventType::Diagnostics, 2, "LOCAL / call in progress"));
        throw Done{};
    }
    if (phase == 1 && mode == "call-error") {
        if (t > 70000) {
            assert(callAttempts == 1 && !Wire.railOffs && awake);
            throw Done{};
        }
        return;
    }
    if (phase == 1 && (mode == "audio-retry" || mode == "audio-fault")) {
        if (t - injected < 1000) return;
        assert(callAttempts == 1);
        assert(st == ModemState::Active && !Wire.railOffs);
        if (mode == "audio-retry") {
            assert(hasEvent(EventType::Diagnostics, 3, "XL9555 audio recovered"));
            assert(Wire.bits & (1u << XL9555_AUDIO_SEL));
            assert(Wire.bits & (1u << XL9555_AMP_EN));
            // An alert ending must not interrupt the modem.
            phone::speaker(io, false);
            assert(Wire.bits & (1u << XL9555_AUDIO_SEL));
            assert(Wire.bits & (1u << XL9555_AMP_EN));
        } else {
            assert(hasEvent(EventType::Diagnostics, 3, "XL9555 audio failed"));
            assert(Wire.failedAmpWrites == 9);
            assert(!(Wire.bits & (1u << XL9555_AUDIO_SEL)));
            Wire.failAmpMutes = 0;
        }
        assert(phone::hangUp());
        phase = 16;
        return;
    }
    if (phase == 16 && awake) {
        assert(!(Wire.bits & (1u << XL9555_AUDIO_SEL)));
        assert(bool(Wire.bits & (1u << XL9555_AMP_EN)) == (mode == "audio-fault"));
        assert(callAttempts == 1 && !Wire.railOffs);
        throw Done{};
    }
    if (phase == 0 && awake && t > 5500) {
        assert(!framed && disableSleep);
        if (mode == "cold-start" || mode == "release-retry" || mode == "slow-key") {
            assert(Wire.powerPulses == 1 && !Wire.railOffs);
            // The 43 ms I2C delay in slow-key exhausts the modem work slice.
            // Its one-tick pause follows the actual key assertion.
            const uint32_t pulseMs = mode == "slow-key" ? 51u : 50u;
            assert(Wire.pressAt >= 3100 && Wire.releaseAt - Wire.pressAt == pulseMs);
            if (mode == "release-retry") assert(Wire.failedKeyWrites == 3);
            assert(t - Wire.releaseAt >= 8000);
            assert(!(Wire.bits & (1u << XL9555_MODEM_PWRKEY)));
            throw Done{};
        }
        assert(Wire.powerPulses == 0);
        assert(hasEvent(EventType::Diagnostics, 3, "XL9555 OK / ES8311 ACK"));
        assert(Wire.bits & (1 << XL9555_MODEM_EN));
        assert(!(Wire.bits & (1 << XL9555_MODEM_PWRKEY)));
        injected = t;
        if (mode == "tx-cms332") {
            assert(phone::sendSms(number, std::string(135, 'x'), 37));
        } else if (mode.find("tx-") == 0) {
            assert(phone::dial(number));
        } else if (mode == "audio-retry" || mode == "audio-fault") {
            phone::speaker(io, true);
            Wire.failAmpMutes = mode == "audio-retry" ? 3 : 100;
            assert(phone::dial(number));
        } else if (mode == "power-health") {
            Wire.bits |= 1u << XL9555_MODEM_PWRKEY;
            phone::rxOverruns = 2;
            phone::rxLineErrors = 1;
            assert(phone::sendSms(number, std::string(135, 'a'), 15));
        } else if (mode == "registration-race") {
            peer.send(L("+CREG: 0") + L("+CEREG: 0"));
            assert(phone::sendSms(number, "dummy", 72));
        } else if (mode == "call-error") {
            assert(phone::dial(number));
        } else if (mode != "no-ri") {
            if (mode == "call-race") {
                assert(phone::dataDown());
                assert(phone::dial(number));
            } else
                phone::onRi();
            peer.send(L("RING") + L("+CLIP: \"" + number + "\",145"));
        }
        ++phase;
    } else if (phase == 1 && st == ModemState::Incoming) {
        assert(t - injected < 3300);
        assert(phone::simService(modem::SimAction::AutoNetwork));
        assert(phone::simService(modem::SimAction::EnableIms));
        assert(phone::simService(modem::SimAction::SetApn, "web.example"));
        assert(phone::simService(modem::SimAction::AutoApn));
        assert(phone::answer());
        ++phase;
    } else if (phase == 2 && st == ModemState::Active) {
        assert(rejectedRAT());
        assert(rejectedIms());
        assert(rejectedBothApns());
        assert(hasEvent(EventType::Diagnostics, 9, "ATA 4031/min 4031 mV / EN1 KEY0"));
        assert(Wire.bits & (1 << XL9555_AUDIO_SEL));
        assert(Wire.bits & (1 << XL9555_AMP_EN));
        assert(phone::hangUp());
        ++phase;
    } else if (phase == 3 && awake) {
        assert(!(Wire.bits & (1 << XL9555_AMP_EN)));
        assert(phone::sendSms(number, std::string(135, 'x'), 1));
        ++phase;
    } else if (phase == 4 && sends == 1 && awake) {
        dataRequest = t;
        assert(phone::dataUp());
        ++phase;
    } else if (phase == 5 && awake &&
               ((usesData() && datalink::state() == datalink::State::Up) ||
                (mode == "fail-data" && phone::theUart->dataUnavailable()) ||
                ((mode == "fail-at" || mode == "fail-control") && probes >= 2 && !framed) ||
                (refused && !phone::dataStarting()) ||
                (cancelled && m.muxReady() && !phone::dataStarting()))) {
        assert(m.muxReady() == framed);
        if (mode == "rat-data" || mode == "ims-data") {
            assert(cancelled && datalink::state() == datalink::State::Down);
            if (mode == "ims-data") rig.resp["AT+CIREG?"] = L("+CIREG: 2,0") + L("OK");
            assert(phone::simService(modem::SimAction::Info));
            injected = t;
            phase = 12;
            return;
        }
        if (usesData()) {
            phone::events.erase(
                std::remove_if(phone::events.begin(), phone::events.end(),
                               [](const auto &e) { return e.type == EventType::SimService && (e.id == 8 || e.id == 9 || e.id == 10); }),
                phone::events.end());
            assert(phone::simService(modem::SimAction::AutoNetwork));
            assert(phone::simService(modem::SimAction::EnableIms));
            assert(phone::simService(modem::SimAction::SetApn, "web.example"));
            assert(phone::simService(modem::SimAction::AutoApn));
        }
        assert(phone::dial(number));
        ++phase;
    } else if (phase == 6 && st == ModemState::Active) {
        assert(Wire.bits & (1 << XL9555_AUDIO_SEL));
        assert(phone::hangUp());
        ++phase;
    } else if (phase == 7 && awake) {
        assert(phone::sendSms(number, std::string(135, 'y'), 2));
        ++phase;
    } else if (phase == 8 && sends == 2 && awake && Serial1.rx.empty()) {
        unsigned successes = 0;
        for (const auto &e : phone::events)
            if (e.type == modem::ModemEvent::Type::SmsSent)
                ++successes;
        assert(successes == 2);
        assert(callAttempts == 2);
        assert(refused ? probes == 0 : probes >= 2);
        if (usesData())
            assert(datalink::state() == datalink::State::Up);
        else
            assert(datalink::state() == datalink::State::Down);
        phone::onRi();
        peer.send(L("RING") + L("+CLIP: \"" + number + "\",145"));
        ++phase;
    } else if (phase == 9 && st == ModemState::Incoming) {
        assert(phone::answer());
        ++phase;
    } else if (phase == 10 && st == ModemState::Active) {
        assert(Wire.bits & (1 << XL9555_AUDIO_SEL));
        assert(Wire.bits & (1 << XL9555_AMP_EN));
        assert(phone::hangUp());
        ++phase;
    } else if (phase == 11 && awake) {
        assert(callAttempts == 3);
        assert(Wire.railOffs == ((mode == "fail-control" || mode == "fail-at") ? 1u : 0u));
        if (usesData()) assert(rejectedRAT() && rejectedIms() && rejectedBothApns());
        assert(!(Wire.bits & (1 << XL9555_AMP_EN)));
        if (mode != "mux-powerdown") throw Done{};
        assert(framed);
        // Power cut in the middle of one borrowed CMUX data frame.
        peer.send(L("UNDER-VOLTAGE WARNNING / POWER DOWN") + L("RDY") + L("RING"));
        peer.send(L("RING"));
        phase = 15;
    } else if (phase == 15 && Serial1.rx.empty()) {
        assert(st == ModemState::Off && Wire.railOffs == 1);
        assert(hasEvent(EventType::Diagnostics, 0, "VBAT LOW / POWER DOWN"));
        throw Done{};
    } else if (phase == 12 && t - injected > 500 && Serial1.rx.empty() && awake) {
        assert(phone::simService(mode == "ims-data" ? modem::SimAction::EnableIms : modem::SimAction::AutoNetwork));
        assert(phone::dataUp());
        injected = t;
        ++phase;
    } else if (phase == 13) {
        assert(modeChanges == 1 && m.autoNetworkPending());
        assert(phone::dataStarting() && datalink::state() == datalink::State::Down);
        if (t - injected > 5000) {
            peer.send(L("OK"));
            ++phase;
        }
    } else if (phase == 14 && datalink::state() == datalink::State::Up) {
        assert(modeChanges == 1 && !m.autoNetworkPending() && !Wire.railOffs);
        assert(std::any_of(phone::events.begin(), phone::events.end(), [](const auto &e) {
            return e.type == EventType::SimService && e.id == (mode == "ims-data" ? 9u : 8u) && e.flag;
        }));
        throw Done{};
    }
}
int main(int argc, char **argv) {
    assert(argc == 2);
    mode = argv[1];
    std::cout.setf(std::ios::unitbuf);
    rig.board.rail = true;
    rig.resp["AT+CGMM"] = L("A7682E") + L("OK");
    const bool imsOff = mode == "ims-no-call" || mode == "ims-csfb" || mode == "tx-reset-guard" ||
                        mode == "apn-recheck" || mode == "apn-manual";
    rig.resp["AT+CIREG?"] = L(imsOff ? "+CIREG: 2,0" : "+CIREG: 2,1") + L("OK");
    if (mode == "ims-csfb" || mode == "tx-reset-guard") rig.resp["AT+CNMP?"] = L("+CNMP: 2") + L("OK");
    if (mode == "ims-no-call") rig.resp["AT+CREG?"] = L("+CREG: 0,2") + L("OK");
    if (mode == "sms-only") {
        rig.resp["AT+CREG?"] = L("+CREG: 1,0") + L("OK");
        rig.resp["AT+CEREG?"] = L("+CEREG: 1,6") + L("OK");
        rig.resp["AT+CIREG?"] = L("+CIREG: 2,0,0") + L("OK");
    }
    rig.resp["AT+CGDCONT?"] = L("+CGDCONT: 1,\"IPV4V6\",\"web.example\"") + L("OK");
    phone::task = &io;
    Wire.ack = phone::startAtBoot = mode != "missing-xl";
    if (mode == "release-retry") Wire.failKeyReleases = 3;
    if (mode == "slow-key") Wire.pressLatency = 43;
    try {
        if (mode == "status-backlog") {
            phone::Sink sink;
            modem::ModemEvent e;
            e.type = EventType::SmsReceived;
            for (size_t i = 0; i < phone::kLimitEvents; ++i) {
                e.id = i;
                sink.onModemEvent(e);
            }
            e.type = EventType::Diagnostics;
            e.id = 18;
            sink.onModemEvent(e);
            assert(phone::events.size() == phone::kLimitEvents);
            for (size_t i = 0; i < phone::kLimitEvents; ++i)
                assert(phone::events[i].type == EventType::SmsReceived && phone::events[i].id == i);
            phone::events.pop_back();
            sink.onModemEvent(e);
            e.type = EventType::Call;
            e.call_phase = modem::CallPhase::Incoming;
            sink.onModemEvent(e);
            assert(phone::events.back().type == EventType::Call);
            for (size_t i = 0; i < phone::kLimitEvents - 1; ++i)
                assert(phone::events[i].type == EventType::SmsReceived && phone::events[i].id == i);
            throw Done{};
        }
        if (mode == "warm-boot") {
            // P00, P10 are expander outputs. ESP GPIO8 is a different net.
            static_assert(XL9555_MODEM_EN == 0 && XL9555_MODEM_PWRKEY == 8 && MODEM_DTR == 8);
            assert(!phone::wantedAtBoot(false));
            Preferences::values["jacce_ui/modem"] = {1};
            assert(phone::wantedAtBoot(false) && !phone::wantedAtBoot(true));
            Preferences::values["jacce_ui/silence"] = {1};
            assert(!phone::wantedAtBoot(false));
            for (auto scenario : {"normal", "held", "off", "reset", "low", "disabled"}) {
                Wire = FakeWire{};
                Wire.bits = 0x02bb;
                const std::string test = scenario;
                if (test == "held") Wire.bits |= 0x0100;
                if (test == "reset") Wire.config = Wire.bits = 0xffff;
                if (test == "off") Wire.bits &= ~1u;
                if (test == "low") Wire.forcedLow = 1;
                const bool keep = test == "normal" || test == "held";
                assert(hal::expanderSafeDefaults(io, test != "disabled"));
                assert(Wire.bits == (keep ? 0x029f : 0x029e));
                assert(io.outputs() == Wire.bits && !Wire.powerPulses);
                assert(!keep || !Wire.railOffs);
                assert(io.set(XL9555_AUDIO_SEL, true));
                assert((Wire.bits & 0x101) == unsigned(keep));
            }
            // Run the production Board adapter with the real expander code.
            Wire = FakeWire{};
            assert(hal::expanderSafeDefaults(io, false));
            phone::Uart uart;
            phone::Board board(io, uart);
            board.setPowerRail(true);
            board.checkPhonePower();
            const uint32_t ri = pads.ri, rx = pads.rx;
            for (auto driven : {0u, 1u << 7, 1u << 11, (1u << 7) | (1u << 11)}) {
                pads.driven = driven;
                assert(board.modemInputsReleased() == (driven == 0));
                assert(!pads.locked && pads.ri == ri && pads.rx == rx);
            }
            pads.driven = 0;
            pads.enabled = 1u << 11;
            assert(!board.modemInputsReleased());
            pads.enabled = 0;
            Serial1.rx.push_back('R');
            assert(!board.modemInputsReleased() && Serial1.rx.front() == 'R');
            assert(pads.windows == 4 && !Wire.powerPulses && !Wire.railOffs);
            throw Done{};
        }
        if (mode == "pdp-owner") {
            phone::NvsSimStore store;
            modem::SimDigest a{}, b{}, out{};
            a.bytes[0] = 9;
            b.bytes[0] = 17;
            assert(store.save(a) && !store.loadPdpOwner(out));
            assert(store.savePdpOwner(b) && store.load(out) && out.bytes[0] == 9);
            assert(store.save(a) && store.loadPdpOwner(out) && out.bytes[0] == 17);
            Preferences::values.at("jacce_sim/pdp_owner").pop_back();
            assert(!store.loadPdpOwner(out) && store.load(out) && out.bytes[0] == 9);
            assert(!phone::pdp("web.example"));
            assert(!phone::simService(modem::SimAction::AutoApn, "web.example"));
            assert(!phone::simService(modem::SimAction::SetApn, "web.example", "extra"));
            assert(!phone::simService(modem::SimAction::SetApn, std::string(63, 'a')));
            assert(!phone::simService(modem::SimAction::SetApn, "ims"));
            assert(!phone::simService(modem::SimAction::SetApn, "web\rATD"));
            assert(phone::requests.empty());
            throw Done{};
        }
        phone::taskMain(&io);
    } catch (const Done &) {
        std::cout << "simulated board PASS " << mode << " " << t << "ms\n";
        return 0;
    }
    return 1;
}

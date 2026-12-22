#pragma once

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "ModemCore.h"

namespace fake {

using namespace jacce::modem;

inline std::string L(const std::string& line) { return "\r\n" + line + "\r\n"; }

struct Trace {
    std::vector<std::string> ev;
    long find(const std::string& s, size_t from = 0) const {
        for (size_t i = from; i < ev.size(); ++i)
            if (ev[i] == s) return static_cast<long>(i);
        return -1;
    }
};

struct Clock : ModemClock {
    uint32_t t = 0;
    uint32_t nowMs() override { return t; }
};

struct Uart : ModemTransport {
    Trace* tr = nullptr;
    Clock* clk = nullptr;
    std::vector<std::string> cmds;
    std::string partial;
    bool dtr = false;
    bool in_write = false;
    int mux_entered = 0;
    bool mux_ok = true;
    bool retained = false;
    bool retainedMux() const override { return retained; }
    bool enterMux() override {
        ++mux_entered;
        return mux_ok;
    }
    void write(const uint8_t* d, size_t n) override {
        in_write = true;
        for (size_t i = 0; i < n; ++i) {
            const char c = static_cast<char>(d[i]);
            if (c == '\r' || c == 0x1A || c == 0x1B) {
                std::string line = partial + (c == 0x1A ? "^Z" : c == 0x1B ? "<ESC>" : "");
                partial.clear();
                cmds.push_back(line);
                if (tr) tr->ev.push_back("TX " + line);
            } else {
                partial += c;
            }
        }
        in_write = false;
    }
    void setDtr(bool high) override {
        dtr = high;
        if (tr) tr->ev.push_back(high ? "DTR HIGH" : "DTR LOW");
    }
};

struct Board : ModemBoard {
    Trace* tr = nullptr;
    Clock* clk = nullptr;
    bool rail = false, key = false, audio = false;
    bool lines_low = false;
    mutable int sense_count = 0;
    bool maySenseModem() const override { return lines_low; }
    bool modemInputsReleased() const override { ++sense_count; return lines_low; }
    int pulses = 0;
    uint32_t key_down_at = 0, last_pulse_ms = 0;
    void setPowerRail(bool on) override {
        rail = on;
        if (tr) tr->ev.push_back(on ? "RAIL ON" : "RAIL OFF");
    }
    void setPowerKey(bool pressed) override {
        if (pressed && !key) key_down_at = clk ? clk->t : 0;
        if (!pressed && key) {
            ++pulses;
            last_pulse_ms = (clk ? clk->t : 0) - key_down_at;
        }
        key = pressed;
        if (tr) tr->ev.push_back(pressed ? "KEY HIGH" : "KEY LOW");
    }
    void setCallAudio(bool on) override {
        audio = on;
        if (tr) tr->ev.push_back(on ? "AUDIO ON" : "AUDIO OFF");
    }
};

struct SmsDb : SmsStore {
    Trace* tr = nullptr;
    bool ok = true, release_slots = true;
    bool releaseStoredSlots() const override { return release_slots; }
    int calls = 0;
    std::vector<StoredSms> stored;
    bool store(const StoredSms& s) override {
        ++calls;
        if (tr) tr->ev.push_back(ok ? "STORE" : "STORE FAILED");
        if (!ok) return false;
        for (const StoredSms& e : stored)
            if (e.dedup_key == s.dedup_key) return true;
        stored.push_back(s);
        return true;
    }
};

struct SimDb : SimIdentityStore {
    bool has = false;
    SimDigest d;
    int saves = 0;
    bool load(SimDigest& out) override {
        if (!has) return false;
        out = d;
        return true;
    }
    bool save(const SimDigest& in) override {
        d = in;
        has = true;
        ++saves;
        return true;
    }
};

struct Events : ModemEventSink {
    std::vector<ModemEvent> ev;
    void onModemEvent(const ModemEvent& e) override { ev.push_back(e); }
    std::vector<ModemEvent> of(ModemEvent::Type t) const {
        std::vector<ModemEvent> r;
        for (const ModemEvent& e : ev)
            if (e.type == t) r.push_back(e);
        return r;
    }
    bool hasWarning(Warning w) const {
        for (const ModemEvent& e : ev)
            if (e.type == ModemEvent::Type::Warning && e.warning == w) return true;
        return false;
    }
};

struct Rig {
    Trace tr;
    Clock clock;
    Uart uart;
    Board board;
    SmsDb sms;
    SimDb own_sim;
    SimDb* sim = &own_sim;
    Events events;
    ModemConfig cfg;
    std::unique_ptr<Modem> m;
    std::map<std::string, std::string> resp;
    std::function<std::optional<std::string>(const std::string&)> hook;
    bool powered = true;
    bool needs_pwrkey = false;
    bool echo = false;
    size_t served = 0;

    explicit Rig(SimDb* shared_sim = nullptr, ModemConfig c = ModemConfig{}) : cfg(c) {
        if (shared_sim) sim = shared_sim;
        uart.tr = &tr;
        uart.clk = &clock;
        board.tr = &tr;
        board.clk = &clock;
        sms.tr = &tr;
        clock.t = 1000;
        resp = {
            {"AT", L("OK")},
            {"ATE0", L("OK")},
            {"AT+CMEE=1", L("OK")},
            {"AT+CGMM", L("A7600E") + L("OK")},
            {"AT+CPIN?", L("+CPIN: READY") + L("OK")},
            {"AT+CICCID", L("+ICCID: 89860318760238610932") + L("OK")},
            {"AT+CIMI", L("460010222028133") + L("OK")},
            {"AT+CMGF?", L("+CMGF: 0") + L("OK")},
            {"AT+CNMI?", L("+CNMI: 2,1,0,0,0") + L("OK")},
            {"AT+CLIP?", L("+CLIP: 1,1") + L("OK")},
            {"AT+CTZU?", L("+CTZU: 0") + L("OK")},
            {"AT+CSCB?", L("+CSCB: 1,\"\",\"\"") + L("OK")},
            {"AT+CPMS?", L("+CPMS: \"SM\", 0, 50,\"SM\", 0, 50,\"SM\", 0, 50") + L("OK")},
            {"AT+CLVL=?", L("+CLVL: (0-5)") + L("OK")},
            {"AT+CREG?", L("+CREG: 0,1") + L("OK")},
            {"AT+CEREG?", L("+CEREG: 0,1") + L("OK")},
            {"AT+COPS?", L("+COPS: 0,2,\"46001\",7") + L("OK")},
            {"AT+CSQ", L("+CSQ: 31,99") + L("OK")},
            {"AT+CCLK?", L("+CCLK: \"26/11/25,10:00:00+04\"") + L("OK")},
            {"AT+CMGL=4", L("OK")},
            {"AT+CLCC", L("OK")},
            {"AT+CPOF", L("OK")},
        };
        m = std::make_unique<Modem>(ModemDeps{uart, clock, board, sms, *sim, events, nullptr}, cfg);
    }

    void feed(const std::string& bytes) { m->onBytes(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()); }

    std::string answerFor(const std::string& cmd) {
        if (hook) {
            if (auto r = hook(cmd)) return *r;
        }
        if (!powered || !board.rail) return "";
        if (needs_pwrkey && board.pulses == 0) return "";
        auto it = resp.find(cmd);
        if (it != resp.end()) return it->second;
        if (cmd.size() >= 2 && cmd.compare(cmd.size() - 2, 2, "^Z") == 0) return "";
        return L("OK");
    }

    void serve() {
        while (served < uart.cmds.size()) {
            const std::string cmd = uart.cmds[served++];
            std::string r = answerFor(cmd);
            if (echo && !r.empty() && cmd.find("^Z") == std::string::npos && cmd != "<ESC>") r = cmd + "\r" + r;
            if (!r.empty()) feed(r);
        }
    }

    void step(uint32_t ms, uint32_t dt = 10) {
        for (uint32_t t = 0; t < ms; t += dt) {
            clock.t += dt;
            m->tick();
            serve();
        }
    }

    bool bootToIdle(uint32_t max_ms = 20000) {
        m->start();
        for (uint32_t t = 0; t < max_ms && m->state() != ModemState::Idle; t += 100) step(100);
        step(100);
        return m->state() == ModemState::Idle;
    }

    std::vector<std::string> cmdsFrom(size_t mark) const {
        return std::vector<std::string>(uart.cmds.begin() + static_cast<long>(mark), uart.cmds.end());
    }

    bool forbiddenSeen(std::string* which = nullptr) const {
        for (const std::string& c : uart.cmds) {
            const bool bad = (c.rfind("AT+CNMP", 0) == 0 && c != "AT+CNMP?") || c.rfind("AT+CPIN=", 0) == 0 || c.rfind("AT+CLCK", 0) == 0 ||
                             c.rfind("AT*PROD", 0) == 0 || c.rfind("AT+IPREX", 0) == 0 || c.rfind("AT+CPMS=", 0) == 0 ||
                             c.rfind("AT+CSCA=", 0) == 0 || c.rfind("AT+CCLK=", 0) == 0 ||
                             (c.rfind("AT+CMGD=", 0) == 0 && c.find(',') != std::string::npos);
            if (bad) {
                if (which) *which = c;
                return true;
            }
        }
        return false;
    }
};

}

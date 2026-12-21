#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace jacce::modem::fota {
namespace detail {

using View = std::string_view;

inline View trim(View s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    return s;
}

inline View field(View s) {
    s = trim(s);
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"')
        s = s.substr(1, s.size() - 2);
    return s;
}

inline bool boot(View s) {
    return s == "RDY" || s == "SYSSTART" || s == "^SYSSTART" ||
           (s.substr(0, 9) == "*ATREADY:" && trim(s.substr(9)) == "1");
}

inline bool capability(View s) {
    // Both separators appear in SIMCom's A76XX documentation.
    if (s.substr(0, 7) != "+LFOTA:" && s.substr(0, 7) != "+LFOTA=") return false;
    char normalized[24];
    size_t n = 0;
    for (char c : s.substr(7)) {
        if (c == ' ' || c == '\t') continue;
        if (n == sizeof normalized) return false;
        normalized[n++] = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    }
    const View v(normalized, n);
    return v == "<0-1>,<filesize>" || v == "(0-1),<filesize>";
}

enum class Want { Capability, Empty, Valid, Ack, Prompt };
enum class Event { None, Other, Ready, Error, Prompt, Ack, Fota, Model, Revision };

// Single UART owner, no dynamic allocation, no logging of SIMCOMATI / IMEI.
template<class Port>
class Link {
    Port& p;
    char buf[192];
    size_t len = 0;
    View line;

    Event readEvent() {
        for (;;) {
            const int c = p.read();
            if (c < 0) return Event::None;
            if (c == '\r' || c == '\n') {
                line = trim(View(buf, len));
                len = 0;
                if (line.empty()) return Event::Other;
                if (line == "OK") return Event::Ack;
                if (boot(line)) return Event::Ready;
                if (line == "RING" || line.substr(0,7) == "+CRING:" ||
                    line.substr(0,6) == "+CLCC:" || line.substr(0,6) == "+CLIP:" ||
                    line == "ERROR" || line.substr(0, 10) == "+CME ERROR" ||
                    line.substr(0, 10) == "+CMS ERROR" || line == "POWER DOWN" ||
                    line == "NORMAL POWER DOWN" || line.substr(0, 5) == "+CMT:" ||
                    line.substr(0, 5) == "+CBM:" || line.substr(0, 5) == "+CDS:")
                    return Event::Error;
                if (line.substr(0, 6) == "+LFOTA") return Event::Fota;
                if (line.substr(0, 6) == "Model:") return Event::Model;
                if (line.substr(0, 9) == "Revision:") return Event::Revision;
                return Event::Other;
            }
            if (c == '>' && trim(View(buf, len)).empty()) {
                len = 0;
                return Event::Prompt;
            }
            if ((c < 32 && c != '\t') || c > 126 || len == sizeof buf) {
                len = 0;
                return Event::Error;
            }
            buf[len++] = char(c);
        }
    }

public:
    explicit Link(Port& port) : p(port) {}

    // Never let an earlier result satisfy a new command. Routine URCs and
    // trailing CR/LF are harmless. Bound work even on a noisy UART.
    bool idle() {
        const uint32_t start = p.now();
        for (unsigned i = 0; i < 128; ++i) {
            const Event e = readEvent();
            if (e == Event::None) {
                if (trim(View(buf, len)).empty()) return true;
                // A registration URC may straddle a block boundary. Wait
                // briefly for its end instead of writing across a partial error.
                if (uint32_t(p.now() - start) >= 100u) return false;
                p.pause(5);
            } else if (e != Event::Other) return false;
        }
        return false;
    }

    bool send(View cmd) {
        return idle() && p.ok() &&
               p.write(reinterpret_cast<const uint8_t*>(cmd.data()), cmd.size());
    }

    bool wait(Want want, uint32_t timeout) {
        const uint32_t start = p.now();
        bool ack = false, result = false;
        unsigned events = 0;
        while (uint32_t(p.now() - start) < timeout) {
            const Event e = readEvent();
            if (e == Event::None || ++events >= 128) {
                events = 0;
                p.pause(5);
            }
            if (e == Event::None || e == Event::Other) continue;
            if (e == Event::Prompt) return want == Want::Prompt;
            if (e == Event::Ack) {
                if (ack || want == Want::Prompt) return false;
                ack = true;
            } else if (e == Event::Fota && !result) {
                if (want == Want::Capability) result = capability(line);
                else if (want == Want::Empty || want == Want::Valid)
                    result = line.substr(0, 7) == "+LFOTA:" &&
                             trim(line.substr(7)) == (want == Want::Empty ? "-1" : "1");
                if (!result) return false;
            } else return false;
            if (ack && (result || want == Want::Ack)) return true;
        }
        return false;
    }

    const char* confirm(View target) {
        // CRESET may reboot without a final OK. Do not query until a fresh
        // boot indication has settled. A second boot invalidates the probe.
        const uint32_t start = p.now();
        uint32_t readyAt = 0, probeAt = 0;
        bool ready = false, probed = false, active = false;
        bool model = false, revision = false;
        unsigned events = 0;
        while (uint32_t(p.now() - start) < 900000u) {
            const Event e = readEvent();
            const uint32_t now = p.now();
            if (e == Event::Ready) {
                readyAt = now;
                ready = true;
                probed = active = false;
            } else if (active) {
                if (e == Event::Model) {
                    if (model || field(line.substr(6)) != "A7682E") return "model";
                    model = true;
                } else if (e == Event::Revision) {
                    if (revision || field(line.substr(9)) != target) active = false;
                    else revision = true;
                } else if (e == Event::Ack) {
                    if (model && revision && p.ok() && idle()) return nullptr;
                    active = false;
                } else if (e != Event::Other && e != Event::None) active = false;
            }
            if (e == Event::None && ready && uint32_t(now - readyAt) >= 10000u &&
                (!probed || uint32_t(now - probeAt) >= 15000u) && len == 0) {
                if (!send("AT+SIMCOMATI\r")) return "probe";
                probeAt = now;
                probed = active = true;
                model = revision = false;
            }
            if (e == Event::None || ++events >= 128) {
                events = 0;
                p.pause(25);
            }
        }
        return ready ? "revision" : "boot";
    }
};

} // namespace detail

template<class Port>
bool supports(Port& p) {
    detail::Link<Port> link(p);
    return link.send("AT+LFOTA=?\r") && link.wait(detail::Want::Capability, 5000) && link.idle();
}

// Caller owns the UART exclusively, has checked supports(), the exact source
// revision and authenticated, immutable data, and has persisted a safety lock.
// On failure keep the lock. Never inject an escape, reset or AT retry into a
// possibly unfinished binary stream. Port::write must flush before returning.
template<class Port>
const char* transfer(Port& p, const uint8_t* data, size_t size, const char* target) {
    using detail::Want;
    if (!data || !size || size > UINT32_MAX || !target || !*target) return "input";
    const detail::View revision(target);
    if (revision.size() > 64 || revision.find_first_not_of(
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-") != revision.npos)
        return "target";
    detail::Link<Port> link(p);
    if (!link.send("AT+LFOTA?\r") || !link.wait(Want::Empty, 5000)) return "preflight";
    char cmd[40];
    std::snprintf(cmd, sizeof cmd, "AT+LFOTA=0,%lu\r", static_cast<unsigned long>(size));
    if (!link.send(cmd) || !link.wait(Want::Ack, 30000)) return "init";
    cmd[sizeof("AT+LFOTA=") - 1] = '1';
    if (!link.send(cmd) || !link.wait(Want::Prompt, 10000)) return "prompt";
    size_t sent = 0;
    while (sent < size) {
        if (sent) p.pause(60);
        const size_t n = size - sent > 256 ? 256 : size - sent;
        if (!link.idle() || !p.ok() || !p.write(data + sent, n)) return "stream";
        sent += n;
        if ((sent % 32768u) == 0 || sent == size) p.progress(sent);
    }
    if (!link.wait(Want::Ack, 120000)) return "receipt";
    if (!link.send("AT+LFOTA?\r") || !link.wait(Want::Valid, 120000)) return "verify";
    if (!link.send("AT+CRESET\r")) return "reset";
    return link.confirm(revision);
}

} // namespace jacce::modem::fota

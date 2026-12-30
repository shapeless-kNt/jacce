#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace jacce::modem::apn {
struct Context {
    int cid = -1;
    std::string type, name;
    bool simple = false;
    bool mayBeDynamic = false;
};

namespace detail {
using View = std::string_view;

inline bool digits(View s) {
    return !s.empty() && s.find_first_not_of("0123456789") == View::npos;
}
inline bool eq(View s, View lower) {
    if (s.size() != lower.size()) return false;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if ((c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c) != lower[i]) return false;
    }
    return true;
}
inline bool starts(View s, View lower) {
    return eq(s.substr(0, lower.size()), lower);
}
inline bool operatorLabel(View s) {
    return starts(s, "mnc") || starts(s, "mcc");
}
} // namespace detail

// TS 23.003 9.1: APN Network Identifier only. Each dot is replaced by a
// length octet and the first label needs one more, so 63 encoded = 62 text.
// Empty is a separate "network default" choice, never an APN to interpolate.
inline bool valid(std::string_view apn) {
    if (apn.empty() || apn.size() > 62 ||
        apn.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.") != apn.npos)
        return false;
    for (auto prefix : {"rac", "lac", "sgsn", "rnc"})
        if (detail::starts(apn, prefix)) return false;
    for (;;) {
        const auto dot = apn.find('.');
        const auto label = apn.substr(0, dot);
        if (label.empty() || label.front() == '-' || label.back() == '-') return false;
        if (dot == apn.npos) return !detail::eq(label, "gprs");
        apn.remove_prefix(dot + 1);
    }
}

// Conservative exclusion for automatic data selection. A name cannot prove
// entitlement or Internet reachability. Never synthesize an IMS APN here.
inline bool internet(std::string_view apn) {
    // "services" is also a label in documented Internet APNs such as
    // services.telenor.se. Reject the bare name, not every such subdomain.
    if (!valid(apn) || detail::eq(apn, "services")) return false;
    for (;;) {
        const auto pos = apn.find_first_of(".-");
        const auto token = apn.substr(0, pos);
        if (detail::operatorLabel(token)) return false;
        for (auto prefix : {"ims", "mms", "sos", "emerg", "xcap", "supl", "volte", "vowifi", "epdg"})
            if (detail::starts(token, prefix)) return false;
        for (detail::View suffix : {"ims", "mms", "xcap", "supl", "admin", "sos", "volte", "emergency"})
            if (token.size() >= suffix.size() && detail::eq(token.substr(token.size()-suffix.size()), suffix))
                return false;
        for (auto service : {"voice", "voip", "sms", "rcs", "vvm", "admin", "ota", "fota", "entitlement",
                             "dm", "provisioning", "service", "cbs", "ia", "dun", "bip", "mcx",
                             "m2m", "iot", "private", "corporate"})
            if (detail::eq(token, service)) return false;
        if (pos == apn.npos) return true;
        apn.remove_prefix(pos + 1);
    }
}

namespace detail {
inline bool number(View s, int low, int high, int& value) {
    if (s.size() > 3 || !digits(s) || (s.size() > 1 && s.front() == '0')) return false;
    int n = 0;
    for (char c : s) n = 10 * n + (c - '0');
    if (n < low || n > high) return false;
    value = n;
    return true;
}

inline bool quoted(View s) {
    return s.size() >= 2 && s.front() == '"' && s.back() == '"';
}
inline View unquote(View s) {
    return quoted(s) ? s.substr(1,s.size()-2) : s;
}

// One complete AT line, already stripped of CR/LF by the line reader.
// In this subset no quoted field can legally contain a comma or escape.
template<size_t N>
inline size_t fields(View line, View prefix, View (&f)[N]) {
    if (line.size() > 1024 || line.substr(0,prefix.size()) != prefix) return 0;
    line.remove_prefix(prefix.size());
    size_t n = 0;
    for (;;) {
        if (n == N) return 0;
        auto at = line.find(',');
        auto s = line.substr(0,at);
        while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
        while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
        for (char c : unquote(s))
            if (c < 32 || c > 126 || c == '"' || c == ';' || c == '\\') return 0;
        f[n++] = s;
        if (at == line.npos) return n;
        line.remove_prefix(at + 1);
    }
}

// TS 23.003 9.1.2: remove only a complete terminal operator identifier.
// Truncated or malformed suffixes must not become guessed network names.
inline bool network(View& s) {
    if (s.size() > 19) {
        const View tail = s.substr(s.size()-19);
        if (starts(tail,".mnc") && digits(tail.substr(4,3)) && starts(tail.substr(7),".mcc") &&
            digits(tail.substr(11,3)) && eq(tail.substr(14),".gprs"))
            s.remove_suffix(19);
    }
    if (!valid(s)) return false;
    for (auto rest = s;;) {
        const auto dot = rest.find('.');
        if (operatorLabel(rest.substr(0,dot))) return false;
        if (dot == rest.npos) return true;
        rest.remove_prefix(dot+1);
    }
}

// TS 27.007 permits textual IPv6 and decimal octets. Some responses
// concatenate the subnet mask as another 4 or 16 decimal octets.
inline int addressBits(View s, bool mask) {
    if (s.empty()) return 0;
    if (s.find(':') == s.npos) {
        int n = 0, byte;
        for (;;) {
            const auto dot = s.find('.');
            if (!number(s.substr(0,dot),0,255,byte)) return 0;
            ++n;
            if (dot == s.npos) break;
            s.remove_prefix(dot+1);
        }
        if (n == 4 || (mask && n == 8)) return 32;
        if (n == 16 || (mask && n == 32)) return 128;
        return 0;
    }
    const auto halves = s.find("::");
    int count = 0;
    for (View part : {s.substr(0,halves), halves == s.npos ? View{} : s.substr(halves+2)}) {
        if (part.empty()) continue;
        for (;;) {
            const auto colon = part.find(':');
            const auto word = part.substr(0,colon);
            if (word.empty() || word.size() > 4 ||
                word.find_first_not_of("0123456789abcdefABCDEF") != word.npos) return 0;
            ++count;
            if (colon == part.npos) break;
            part.remove_prefix(colon+1);
        }
    }
    return (halves == s.npos ? count == 8 : count < 8) ? 128 : 0;
}

inline bool addressField(View s, bool dynamic) {
    if (s.empty()) return true;
    if (s.size() > 160) return false;
    const auto sep = s.find_first_of(" /");
    const int bits = addressBits(s.substr(0,sep),dynamic && sep == s.npos);
    if (!bits) return false;
    if (sep == s.npos) return true;
    if (s[sep] == ' ') return addressBits(s.substr(sep+1),false) != 0;
    int prefix;
    return dynamic && number(s.substr(sep+1),0,bits,prefix);
}
} // namespace detail

// AT command manual V2.04 section 5.2.5. Only CID 1 can be considered for
// changing between IP and IPV4V6. Allocated and static addresses may look
// identical on some builds. Neither is safe to overwrite automatically.
inline bool parseContext(std::string_view line, Context& out) {
    out = {};
    detail::View f[10];
    const size_t n = detail::fields(line, "+CGDCONT:", f);
    int id;
    if (n < 3 || !detail::number(f[0],1,15,id) || !detail::quoted(f[1]) || !detail::quoted(f[2]))
        return false;
    const auto type = detail::unquote(f[1]);
    if (type != "IP" && type != "IPV4V6" && type != "IPV6") return false;
    auto name = detail::unquote(f[2]);
    const size_t originalSize = name.size();
    if (!name.empty() && !detail::network(name)) return false;
    bool defaults = id == 1 && type != "IPV6" && (name.empty() || internet(name));
    bool assigned = false;
    if (n >= 4 && !f[3].empty()) {
        const auto address = detail::unquote(f[3]);
        if (!detail::quoted(f[3]) || !detail::addressField(address,false)) return false;
        assigned = !address.empty() && address != "0.0.0.0";
    }
    // Compression, header compression, IPv4 control, request type,
    // P-CSCF discovery and IM CN signalling. Unknown extensions fail closed.
    constexpr int limits[] = {2,1,1,2,2,1};
    for (size_t i = 4; i < n; ++i) {
        if (f[i].empty()) continue;
        int flag;
        if (!detail::number(f[i],0,limits[i-4],flag)) return false;
        if (flag != 0) defaults = false;
    }
    out.cid = id;
    out.type.assign(type.data(), type.size());
    out.name.assign(name.data(), name.size());
    out.simple = defaults && !assigned && name.size() == originalSize;
    // This is a reason for a second, offline read, never permission to write.
    out.mayBeDynamic = defaults && !name.empty() && !out.simple;
    return true;
}

// TS 27.007 10.1.23. Some modems omit the APN's quotes. A PDP bearer
// can legitimately be IMS-only. Selection still requires cid==1 && internet().
inline bool parseDynamic(std::string_view line, int& cid, std::string& name) {
    cid = -1;
    name.clear();
    detail::View f[32];
    const size_t n = detail::fields(line, "+CGCONTRDP:", f);
    int id, bearer;
    if (n < 3 || !detail::number(f[0],1,15,id) || !detail::number(f[1],0,15,bearer)) return false;
    auto apn = detail::unquote(f[2]);
    if (!detail::network(apn)) return false;
    for (size_t i = 3; i < n; ++i) {
        if (i <= 8) {
            if (!detail::addressField(detail::unquote(f[i]),true)) return false;
        } else if (i == 9) {
            if (!f[i].empty() && f[i] != "0" && !(f[i] == "1" && !internet(apn))) return false;
        } else if (!f[i].empty() && !detail::digits(f[i])) return false;
    }
    cid = id;
    name.assign(apn.data(), apn.size());
    return true;
}

// READ BINARY EF_AD 6FAD, exactly the first four bytes. TS 102 221 10.2.1
// normal endings 9000 and 91xx. TS 31.102 4.2.18: low nibble of byte 4.
// 0 (service 130), legacy 3-byte files and RFU values cannot resolve an MNC.
inline bool parseMncLength(std::string_view crsm, int& digits) {
    digits = 0;
    detail::View f[3];
    int sw1, sw2;
    if (detail::fields(crsm,"+CRSM:",f) != 3 || !detail::number(f[0],0,255,sw1) ||
        !detail::number(f[1],0,255,sw2) || !((sw1 == 144 && sw2 == 0) || sw1 == 145)) return false;
    const auto bytes = detail::unquote(f[2]);
    if (bytes.size() != 8 || bytes.find_first_not_of("0123456789abcdefABCDEF") != bytes.npos ||
        (bytes[7] != '2' && bytes[7] != '3')) return false;
    digits = bytes[7] - '0';
    return true;
}

} // namespace jacce::modem::apn

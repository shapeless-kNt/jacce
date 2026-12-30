#include "ModemAtParse.h"

#include <cstring>

namespace jacce::modem::at {

namespace {

std::string_view trim(std::string_view s) {
    while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
    while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
    return s;
}

bool isDigit(char c) { return c >= '0' && c <= '9'; }

// Accept a numeric CMS result or a verbose final response.
// Match the entire ASCII description so unrelated errors stay unknown.
bool isCmsNetworkTimeout(std::string_view text) {
    constexpr std::string_view name = "network timeout";
    if (text.size() != name.size()) return false;
    for (size_t i = 0; i < name.size(); ++i) {
        const char c = text[i];
        if ((c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c) != name[i]) return false;
    }
    return true;
}

bool fieldsAfter(std::string_view line, std::string_view prefix, Field* f, size_t& n) {
    std::string_view rest;
    if (!afterPrefix(line, prefix, rest)) return false;
    return splitFields(rest, f, n);
}

bool parse3(std::string_view s, char sep, int32_t& a, int32_t& b, int32_t& c) {
    if (s.size() != 8 || s[2] != sep || s[5] != sep) return false;
    for (size_t i : {0u, 1u, 3u, 4u, 6u, 7u})
        if (!isDigit(s[i])) return false;
    a = (s[0] - '0') * 10 + (s[1] - '0');
    b = (s[3] - '0') * 10 + (s[4] - '0');
    c = (s[6] - '0') * 10 + (s[7] - '0');
    return true;
}

bool validDate(const DateTime& d) {
    return d.mon >= 1 && d.mon <= 12 && d.day >= 1 && d.day <= 31 && d.hh <= 23 && d.mm <= 59 && d.ss <= 60;
}

}

bool afterPrefix(std::string_view line, std::string_view prefix, std::string_view& rest) {
    if (line.size() < prefix.size() || line.compare(0, prefix.size(), prefix) != 0) return false;
    rest = line.substr(prefix.size());
    while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
    return true;
}

bool splitFields(std::string_view s, Field* out, size_t& count) {
    count = 0;
    size_t i = 0;
    const size_t n = s.size();
    if (trim(s).empty()) return true;
    while (true) {
        if (count == kLimitFields) return false;
        while (i < n && s[i] == ' ') ++i;
        Field f;
        if (i < n && s[i] == '"') {
            const size_t start = ++i;
            while (i < n && s[i] != '"') ++i;
            if (i == n) return false;
            f.text = s.substr(start, i - start);
            f.quoted = true;
            ++i;
            while (i < n && s[i] == ' ') ++i;
            if (i < n && s[i] != ',') return false;
        } else {
            const size_t start = i;
            while (i < n && s[i] != ',') {
                if (s[i] == '"') return false;
                ++i;
            }
            f.text = trim(s.substr(start, i - start));
        }
        out[count++] = f;
        if (i == n) return true;
        ++i;
        if (i == n) {
            if (count == kLimitFields) return false;
            out[count++] = Field{};
            return true;
        }
    }
}

bool parseInt(std::string_view s, int32_t& out) {
    if (s.empty()) return false;
    bool neg = false;
    size_t i = 0;
    if (s[0] == '+' || s[0] == '-') {
        neg = s[0] == '-';
        i = 1;
    }
    if (i == s.size() || s.size() - i > 9) return false;
    int32_t v = 0;
    for (; i < s.size(); ++i) {
        if (!isDigit(s[i])) return false;
        v = v * 10 + (s[i] - '0');
    }
    out = neg ? -v : v;
    return true;
}

bool parseIntRange(const Field& f, int32_t lo, int32_t hi, int32_t& out) {
    int32_t v;
    if (f.quoted || !parseInt(f.text, v) || v < lo || v > hi) return false;
    out = v;
    return true;
}

bool copyField(const Field& f, char* dst, size_t cap) {
    if (cap == 0 || f.text.size() >= cap) return false;

    if (!f.text.empty()) std::memcpy(dst, f.text.data(), f.text.size());
    dst[f.text.size()] = '\0';
    return true;
}

bool isHexString(std::string_view s) {
    if (s.empty()) return false;
    for (char c : s)
        if (!isDigit(c) && !((c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}

Final classifyFinal(std::string_view line, bool call_cmd, int32_t& code) {
    code = -1;
    if (call_cmd) line = trim(line);
    if (line == "OK") return Final::Ok;
    if (line == "ERROR") return Final::Error;
    std::string_view rest;
    if (afterPrefix(line, "+CME ERROR:", rest)) {
        int32_t v;
        if (parseInt(trim(rest), v)) code = v;
        return Final::CmeError;
    }
    if (afterPrefix(line, "+CMS ERROR:", rest)) {
        rest = trim(rest);
        int32_t v;
        if (parseInt(rest, v)) code = v;
        else if (isCmsNetworkTimeout(rest)) code = 332;
        return Final::CmsError;
    }
    if (call_cmd) {
        if (line == "NO CARRIER") return Final::NoCarrier;
        if (line == "BUSY") return Final::Busy;
        if (line == "NO ANSWER") return Final::NoAnswer;
        if (line == "NO DIALTONE" || line == "NO DIAL TONE") return Final::Error;
    }
    return Final::None;
}

bool parseClip(std::string_view line, Clip& out) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CLIP:", f, n) || n < 2 || !f[0].quoted) return false;
    Clip c;
    if (!copyField(f[0], c.number, sizeof c.number)) return false;
    if (!parseIntRange(f[1], 0, 255, c.type)) return false;

    if (n >= 3) {
        int32_t v;
        if (parseIntRange(f[n - 1], 0, 4, v)) c.validity = v;
    }
    out = c;
    return true;
}

bool parseClcc(std::string_view line, Clcc& out) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CLCC:", f, n) || n < 5) return false;
    Clcc c;
    if (!parseIntRange(f[0], 1, 255, c.id) || !parseIntRange(f[1], 0, 1, c.dir) || !parseIntRange(f[2], 0, 6, c.stat) ||
        !parseIntRange(f[3], 0, 9, c.mode) || !parseIntRange(f[4], 0, 1, c.mpty))
        return false;
    if (n >= 6) {
        if (!f[5].quoted && !f[5].empty()) return false;
        if (!copyField(f[5], c.number, sizeof c.number)) return false;
    }
    if (n >= 7 && !f[6].empty() && !parseIntRange(f[6], 0, 255, c.type)) return false;
    // Optional CLI validity follows alpha and priority on GSM (section 7.2.6).
    if (c.dir == 1 && n >= 10 && !f[9].empty())
        parseIntRange(f[9], 0, 4, c.validity);
    out = c;
    return true;
}

bool parseCmti(std::string_view line, Cmti& out) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CMTI:", f, n) || n != 2 || !f[0].quoted) return false;
    Cmti c;
    if (!copyField(f[0], c.mem, sizeof c.mem)) return false;
    if (!parseIntRange(f[1], 0, 65535, c.index)) return false;
    out = c;
    return true;
}

bool parseCmgrHeader(std::string_view line, SmsHeader& out) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CMGR:", f, n) || n != 3) return false;
    SmsHeader h;
    if (!parseIntRange(f[0], 0, 3, h.stat) || !parseIntRange(f[2], 1, 255, h.length)) return false;
    out = h;
    return true;
}

bool parseCmglHeader(std::string_view line, SmsHeader& out) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CMGL:", f, n) || n != 4) return false;
    SmsHeader h;
    if (!parseIntRange(f[0], 0, 65535, h.index) || !parseIntRange(f[1], 0, 3, h.stat) ||
        !parseIntRange(f[3], 1, 255, h.length))
        return false;
    out = h;
    return true;
}

bool parseCmgs(std::string_view line, int32_t& mr) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CMGS:", f, n) || n < 1 || n > 2) return false;
    // TS 27.005 also permits a hexadecimal acknowledgement PDU after <mr>.
    if (n == 2 && (f[1].text.size() % 2 || !isHexString(f[1].text))) return false;
    return parseIntRange(f[0], 0, 255, mr);
}

static bool parseRegCommon(std::string_view line, std::string_view prefix, Reg& out) {
    Field f[kLimitFields];
    size_t n;
    const bool eps = prefix == "+CEREG:";
    if (!fieldsAfter(line, prefix, f, n) || n < 1 || n > (eps ? 9u : 6u)) return false;
    int32_t a, b;
    if (!parseIntRange(f[0], 0, 11, a) || !isDigit(f[0].text.front())) return false;
    // The second field is a status in replies, a quoted location (or
    // empty) in URCs. A damaged status must never turn mode 1 into service.
    const bool reply = n >= 2 && !f[1].quoted && !f[1].empty();
    if (reply && (a > (eps ? 5 : 2) || !isDigit(f[1].text.front()) ||
                  !parseIntRange(f[1], 0, 11, b))) return false;
    if (!reply && n == 2) return false;
    out = {};
    out.unsolicited = !reply;
    out.stat = reply ? b : a;
    // TS 27.007 §10.1.22. Only a rejection with both cause fields is
    // attributable to EPS. Do not label a global packet error as IMS.
    const size_t i = reply ? 5 : 4;
    int32_t type, cause;
    if (eps && out.stat == 3 && n > i + 1 &&
        parseIntRange(f[i], 0, 1, type) && parseIntRange(f[i + 1], 0, 255, cause)) {
        out.cause_type = type;
        out.reject_cause = cause;
    }
    return true;
}

bool parseCreg(std::string_view line, Reg& out) { return parseRegCommon(line, "+CREG:", out); }
bool parseCereg(std::string_view line, Reg& out) { return parseRegCommon(line, "+CEREG:", out); }

bool parseCpsi(std::string_view line, ServingCell& out) {
    out = {};
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CPSI:", f, n) || n < 2 || f[0].quoted || f[1].quoted) return false;
    // An explicit absence of coverage is a valid observation, distinct
    // from a timeout, an unsupported query or malformed metrics.
    if (f[0].text=="NO SERVICE" && n==2 && !f[1].text.empty()) return true;
    if (f[1].text != "Online") return false;
    if (f[0].text == "GSM" && n == 9) {
        out.tech = "GSM";
        return true;
    }
    if (f[0].text != "LTE" || (n != 2 && n != 14)) return false;
    if (n == 14) {
        std::string_view band;
        if (f[6].quoted || !afterPrefix(f[6].text, "EUTRAN-BAND", band) ||
            band.empty() || !isDigit(band.front()) ||
            !parseIntRange(Field{band}, 1, 88, out.lte_band)) return false;
        // AT command manual V2.04 section 4.2.9. These are encoded reports,
        // not signed dBm/dB or RSSI. Ignore placeholders such as 255.
        int32_t value;
        if (parseIntRange(f[10], 0, 34, value)) out.rsrq_x2 = value - 40;
        if (parseIntRange(f[11], 0, 97, value)) out.rsrp = value - 140;
    }
    out.tech = "LTE";
    return true;
}

bool parseCpin(std::string_view line, PinState& out) {
    std::string_view rest;
    if (!afterPrefix(line, "+CPIN:", rest)) return false;
    rest = trim(rest);
    struct {
        const char* text;
        PinState st;
    } static const kTable[] = {
        {"READY", PinState::Ready},       {"SIM PIN", PinState::SimPin},   {"SIM PUK", PinState::SimPuk},
        {"PH-SIM PIN", PinState::PhSimPin}, {"SIM PIN2", PinState::SimPin2}, {"SIM PUK2", PinState::SimPuk2},
        {"PH-NET PIN", PinState::PhNetPin}, {"NOT READY", PinState::NotReady},
    };
    for (const auto& e : kTable) {
        if (rest == e.text) {
            out = e.st;
            return true;
        }
    }
    if (rest.empty()) return false;
    out = PinState::Other;
    return true;
}

bool parseCsq(std::string_view line, int32_t& rssi, int32_t& ber) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CSQ:", f, n) || n != 2) return false;
    int32_t r, b;
    if (!parseIntRange(f[0], 0, 99, r) || !parseIntRange(f[1], 0, 99, b)) return false;
    if ((r > 31 && r != 99) || (b > 7 && b != 99)) return false;
    rssi = r;
    ber = b;
    return true;
}

bool parseCops(std::string_view line, Cops& out) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+COPS:", f, n) || n < 1 || n > 4) return false;
    Cops c;
    if (!parseIntRange(f[0], 0, 4, c.mode)) return false;
    if (n >= 2 && !parseIntRange(f[1], 0, 2, c.format)) return false;
    if (n >= 3 && (!f[2].quoted || !copyField(f[2], c.oper, sizeof c.oper))) return false;
    if (n >= 4 && !parseIntRange(f[3], 0, 13, c.act)) return false;
    out = c;
    return true;
}

bool parseIccid(std::string_view line, char* out, size_t cap) {
    std::string_view rest;
    if (!afterPrefix(line, "+ICCID:", rest) && !afterPrefix(line, "+CICCID:", rest)) return false;
    rest = trim(rest);
    if (rest.size() >= 2 && rest.front() == '"' && rest.back() == '"') rest = rest.substr(1, rest.size() - 2);
    if (rest.size() < 18 || rest.size() > 22 || rest.size() >= cap || !isHexString(rest)) return false;
    std::memcpy(out, rest.data(), rest.size());
    out[rest.size()] = '\0';
    return true;
}

bool parseImsi(std::string_view line, char* out, size_t cap) {
    if (line.size() < 6 || line.size() > 15 || line.size() >= cap) return false;
    for (char c : line)
        if (!isDigit(c)) return false;
    std::memcpy(out, line.data(), line.size());
    out[line.size()] = '\0';
    return true;
}

bool parseCclk(std::string_view line, DateTime& out) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CCLK:", f, n) || n != 1 || !f[0].quoted) return false;
    const std::string_view s = f[0].text;
    if (s.size() != 20 || s[8] != ',' || (s[17] != '+' && s[17] != '-')) return false;
    DateTime d;
    if (!parse3(s.substr(0, 8), '/', d.yy, d.mon, d.day) || !parse3(s.substr(9, 8), ':', d.hh, d.mm, d.ss)) return false;
    if (!isDigit(s[18]) || !isDigit(s[19])) return false;
    const int32_t tz = (s[18] - '0') * 10 + (s[19] - '0');
    if (tz > 96) return false;
    d.tz_quarters = s[17] == '-' ? -tz : tz;
    if (!validDate(d)) return false;
    out = d;
    return true;
}

bool parseCtzv(std::string_view line, Ctzv& out) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CTZV:", f, n) || n < 1 || n > 4) return false;
    Ctzv c;
    if (!parseIntRange(f[0], -96, 96, c.tz_quarters)) return false;
    size_t i = 1;
    if (n >= 3 && parse3(f[1].text, '/', c.utc.yy, c.utc.mon, c.utc.day) &&
        parse3(f[2].text, ':', c.utc.hh, c.utc.mm, c.utc.ss)) {
        if (!validDate(c.utc)) return false;
        c.has_time = true;
        i = 3;
    }
    if (i < n) {
        if (i + 1 != n || !parseIntRange(f[i], 0, 2, c.dst)) return false;
    }
    out = c;
    return true;
}

VoiceCall parseVoiceCall(std::string_view line, int32_t& seconds) {
    seconds = -1;
    std::string_view rest;
    if (!afterPrefix(line, "VOICE CALL:", rest) && !afterPrefix(line, "VOICE CALL ", rest)) return VoiceCall::None;
    if (trim(rest) == "BEGIN") return VoiceCall::Begin;
    if (!afterPrefix(rest, "END", rest)) return VoiceCall::None;
    if (!rest.empty() && rest.front() == ':') rest.remove_prefix(1);
    else if (!rest.empty() && !isDigit(rest.front())) return VoiceCall::None;
    rest = trim(rest);
    if (rest.size() == 6) {
        int32_t v;
        if (parseInt(rest, v) && v >= 0) {
            const int32_t h = v / 10000, m = (v / 100) % 100, s = v % 100;
            if (m < 60 && s < 60) seconds = h * 3600 + m * 60 + s;
        }
    } else if (rest.size() == 8) {
        int32_t h, m, s;
        if (parse3(rest, ':', h, m, s) && m < 60 && s < 60) seconds = h * 3600 + m * 60 + s;
    } else {
        const size_t colon = rest.find(':');
        int32_t m, s;
        if (colon != std::string_view::npos && parseInt(rest.substr(0, colon), m) && parseInt(rest.substr(colon + 1), s) &&
            m >= 0 && s >= 0 && s < 60 && m < 100000)
            seconds = m * 60 + s;
    }
    return VoiceCall::End;
}

bool parseSingleInt(std::string_view line, std::string_view prefix, int32_t& out) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, prefix, f, n) || n < 1) return false;
    return parseIntRange(f[0], -99999, 99999, out);
}

bool parseCnmi(std::string_view line, int32_t v[5]) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CNMI:", f, n) || n != 5) return false;
    int32_t t[5];
    for (size_t i = 0; i < 5; ++i)
        if (!parseIntRange(f[i], 0, 3, t[i])) return false;
    for (size_t i = 0; i < 5; ++i) v[i] = t[i];
    return true;
}

bool parseCpms(std::string_view line, Cpms& out) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CPMS:", f, n) || n != 9) return false;
    Cpms c;
    if (!f[0].quoted || !f[6].quoted || !copyField(f[0], c.mem1, sizeof c.mem1) || !copyField(f[6], c.mem3, sizeof c.mem3))
        return false;
    if (!parseIntRange(f[1], 0, 65535, c.used1) || !parseIntRange(f[2], 0, 65535, c.total1)) return false;
    out = c;
    return true;
}

bool parseRange(std::string_view line, std::string_view prefix, int32_t& lo, int32_t& hi) {
    std::string_view rest;
    if (!afterPrefix(line, prefix, rest)) return false;
    rest = trim(rest);
    if (rest.size() < 5 || rest.front() != '(' || rest.back() != ')') return false;
    rest = rest.substr(1, rest.size() - 2);
    const size_t dash = rest.find('-');
    if (dash == std::string_view::npos) return false;
    int32_t a, b;
    if (!parseInt(rest.substr(0, dash), a) || !parseInt(rest.substr(dash + 1), b) || a < 0 || b < a || b > 100)
        return false;
    lo = a;
    hi = b;
    return true;
}

bool parseCbmHeader(std::string_view line, int32_t& length) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CBM:", f, n) || n != 1) return false;
    return parseIntRange(f[0], 1, 255, length);
}

bool parseCscb(std::string_view line, Cscb& out) {
    Field f[kLimitFields];
    size_t n;
    if (!fieldsAfter(line, "+CSCB:", f, n) || n != 3 || !f[1].quoted || !f[2].quoted) return false;
    Cscb c;
    if (!parseIntRange(f[0], 0, 1, c.mode) || !copyField(f[1], c.mids, sizeof c.mids) ||
        !copyField(f[2], c.dcss, sizeof c.dcss))
        return false;
    out = c;
    return true;
}

bool isBareInfo(std::string_view line) {
    if (line.empty() || line.size() > 64 || line.front() == '+') return false;
    for (char c : line)
        if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) > 0x7E) return false;
    return true;
}

}

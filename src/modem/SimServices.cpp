#include "SimServices.h"
#include "ModemAtParse.h"
#include "ModemGsm7.h"

namespace jacce::modem {
namespace {

struct Fields {
    at::Field f[at::kLimitFields];
    size_t n = 0;
    bool read(std::string_view s, std::string_view prefix) {
        std::string_view body;
        return at::afterPrefix(s, prefix, body) && at::splitFields(body, f, n);
    }
};

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return c - 'A' + 10;
}

}

bool parseAttempts(std::string_view s, int& pin, int& puk) {
    Fields a;
    if (!a.read(s, "+SPIC:") || a.n != 4) return false;
    int32_t counts[4] = {};
    for (size_t i = 0; i < 4; ++i) {
        if (!simDigits(a.f[i].text, 1, 2) ||
            !at::parseIntRange(a.f[i], 0, (i % 2) ? 20 : 10, counts[i])) return false;
    }
    pin = counts[0];
    puk = counts[1];
    return true;
}

bool parseUssd(std::string_view s, int& mode, std::string& value) {
    Fields a;
    int32_t m, dcs = -1;
    if (!a.read(s, "+CUSD:") || !a.n || a.n > 3 || !at::parseIntRange(a.f[0], 0, 5, m)) return false;
    if (a.n == 3 && !at::parseIntRange(a.f[2], 0, 255, dcs)) return false;
    mode = m;
    value.clear();
    if (a.n == 1) return true;
    const auto text = a.f[1].text;
    if (!a.f[1].quoted || text.size() > 400) return false;
    // Some releases convert to the terminal alphabet, others return big-endian UCS-2 hex.
    // Never reinterpret ordinary all-digit credit amounts with the default alphabet.
    if ((dcs == 72 || dcs == 8 || dcs == 17) && at::isHexString(text) && text.size() % 4 == 0) {
        uint8_t bytes[200];
        for (size_t i = 0; i < text.size(); i += 2)
            bytes[i / 2] = uint8_t(hexDigit(text[i]) * 16 + hexDigit(text[i + 1]));
        ucs2::decode(bytes, text.size() / 2, value);
    } else {
        value.assign(text.data(), text.size());
    }
    return true;
}

int imsSwitch(std::string_view line) {
    Fields a;
    const auto equals = [](std::string_view s, std::string_view expected) {
        if (s.size() != expected.size()) return false;
        for (size_t i = 0; i < s.size(); ++i) {
            const char c = s[i];
            if ((c >= 'A' && c <= 'Z' ? c + 32 : c) != expected[i]) return false;
        }
        return true;
    };
    if (!a.read(line, "*IMSRCFG:") || a.n != 2 || !equals(a.f[0].text, "switch")) return -1;
    if (equals(a.f[1].text, "on")) return 1;
    if (equals(a.f[1].text, "off")) return 0;
    return -1;
}

// TS 27.007 section 8.71. The optional hexadecimal capabilities field
// is distinct from registration. Absence of the field means unknown.
int imsCapabilities(std::string_view line) {
    if (imsRegistration(line) != 1) return -1;
    Fields a;
    if (!((a.read(line, "+CIREG:") && a.n == 3) ||
          (a.read(line, "+CIREGU:") && a.n == 2))) return -1;
    const auto bits = a.f[a.n - 1].text;
    if (bits.find_first_not_of('0') == bits.npos || bits.size() > 8 || bits.find_first_not_of("0123456789abcdefABCDEF") != bits.npos) return -1;
    const char last = bits.back();
    return last >= 'a' ? last - 'a' + 10 : hexDigit(last);
}

int imsRegistration(std::string_view line) {
    Fields a;
    // TS 27.007 §8.71. The reporting mode is present only on a read.
    // An unsolicited indication carries the registration flag first.
    const bool reply = a.read(line, "+CIREG:");
    if (!reply && !a.read(line, "+CIREGU:")) return -1;
    const size_t i = reply ? 1 : 0;
    if (a.n != i + 1 && a.n != i + 2) return -1;
    if (reply && (a.f[0].quoted || !simDigits(a.f[0].text, 1, 1) || a.f[0].text[0] > '2')) return -1;
    const auto& reg = a.f[i];
    if (reg.quoted || (reg.text != "0" && reg.text != "1")) return -1;
    if (a.n == i + 2) {
        const auto ext = a.f[i + 1].text;
        if (ext.empty() || ext.size() > 8 || ext.find_first_not_of("0123456789abcdefABCDEF") != ext.npos) return -1;
    }
    return reg.text == "1" ? 1 : 0;
}

}

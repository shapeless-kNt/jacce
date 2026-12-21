#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace jacce::modem::at {

struct Field {
    std::string_view text;
    bool quoted = false;
    bool empty() const { return !quoted && text.empty(); }
};

constexpr size_t kLimitFields = 16;

bool splitFields(std::string_view params, Field* out, size_t& count);

bool afterPrefix(std::string_view line, std::string_view prefix, std::string_view& rest);

bool parseInt(std::string_view s, int32_t& out);
bool parseIntRange(const Field& f, int32_t lo, int32_t hi, int32_t& out);

bool copyField(const Field& f, char* dst, size_t cap);

bool isHexString(std::string_view s);

enum class Final : uint8_t {
    None,
    Ok,
    Error,
    CmeError,
    CmsError,
    NoCarrier,
    Busy,
    NoAnswer,
};

Final classifyFinal(std::string_view line, bool call_cmd, int32_t& code);

constexpr size_t kLimitNumber = 33;

struct Clip {
    char number[kLimitNumber] = {};
    int32_t type = -1;
    int32_t validity = -1;
};
bool parseClip(std::string_view line, Clip& out);

struct Clcc {
    int32_t id = 0, dir = 0, stat = 0, mode = 0, mpty = 0;
    char number[kLimitNumber] = {};
    int32_t type = -1;
    int32_t validity = -1;
};
bool parseClcc(std::string_view line, Clcc& out);

struct Cmti {
    char mem[4] = {};
    int32_t index = 0;
};
bool parseCmti(std::string_view line, Cmti& out);

struct SmsHeader {
    int32_t index = 0;
    int32_t stat = 0;
    int32_t length = 0;
};
bool parseCmgrHeader(std::string_view line, SmsHeader& out);
bool parseCmglHeader(std::string_view line, SmsHeader& out);

bool parseCmgs(std::string_view line, int32_t& mr);

struct Reg {
    bool unsolicited = false;
    int32_t stat = 4;
    int32_t cause_type = -1, reject_cause = -1;
};
bool parseCreg(std::string_view line, Reg& out);
bool parseCereg(std::string_view line, Reg& out);

enum class PinState : uint8_t { Ready, SimPin, SimPuk, PhSimPin, SimPin2, SimPuk2, PhNetPin, NotReady, Other };
bool parseCpin(std::string_view line, PinState& out);

bool parseCsq(std::string_view line, int32_t& rssi, int32_t& ber);

// Keep only display-safe fields. Never forward the serving cell ID or TAC.
struct ServingCell {
    const char* tech = "";
    int32_t lte_band = -1, rsrp = -999, rsrq_x2 = -999;
};
bool parseCpsi(std::string_view line, ServingCell& out);

struct Cops {
    int32_t mode = 0;
    int32_t format = -1;
    char oper[33] = {};
    int32_t act = -1;
};
bool parseCops(std::string_view line, Cops& out);

bool parseIccid(std::string_view line, char* out, size_t cap);

bool parseImsi(std::string_view line, char* out, size_t cap);

struct DateTime {
    int32_t yy = 0, mon = 0, day = 0, hh = 0, mm = 0, ss = 0;
    int32_t tz_quarters = 0;
};

bool parseCclk(std::string_view line, DateTime& out);

struct Ctzv {
    int32_t tz_quarters = 0;
    bool has_time = false;
    DateTime utc;
    int32_t dst = -1;
};
bool parseCtzv(std::string_view line, Ctzv& out);

enum class VoiceCall : uint8_t { None, Begin, End };
VoiceCall parseVoiceCall(std::string_view line, int32_t& seconds);

bool parseSingleInt(std::string_view line, std::string_view prefix, int32_t& out);

bool parseCnmi(std::string_view line, int32_t v[5]);

struct Cpms {
    char mem1[4] = {};
    char mem3[4] = {};
    int32_t used1 = 0, total1 = 0;
};
bool parseCpms(std::string_view line, Cpms& out);

bool parseRange(std::string_view line, std::string_view prefix, int32_t& lo, int32_t& hi);

bool parseCbmHeader(std::string_view line, int32_t& length);

struct Cscb {
    int32_t mode = -1;
    char mids[65] = {};
    char dcss[33] = {};
};
bool parseCscb(std::string_view line, Cscb& out);

bool isBareInfo(std::string_view line);

}

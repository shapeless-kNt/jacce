#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace jacce::modem {

enum class PduError : uint8_t {
    None,
    BadHex,
    TooLong,
    LengthMismatch,
    BadSmscLength,
    UnsupportedType,
    BadAddressLength,
    Truncated,
    BadUdl,
    BadUdh,
};
const char* pduErrorName(PduError e);

enum class SmsAlphabet : uint8_t { Gsm7, Data8, Ucs2 };

struct SmsTimestamp {
    bool valid = false;
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
    int tz_quarters = 0;
    int64_t utc = 0;
};

struct SmsConcat {
    bool present = false;
    bool ref16 = false;
    uint16_t ref = 0;
    uint8_t total = 0;
    uint8_t seq = 0;
};

struct SmsPdu {
    enum class Type : uint8_t { Deliver, Submit } type = Type::Deliver;
    std::string smsc;
    std::string address;
    bool address_alnum = false;
    uint8_t address_toa = 0;
    uint8_t first_octet = 0;
    uint8_t mr = 0;
    uint8_t pid = 0;
    uint8_t dcs = 0;
    SmsAlphabet alphabet = SmsAlphabet::Gsm7;
    int8_t msg_class = -1;
    bool compressed = false;
    bool udhi = false;
    bool lang_shift = false;
    SmsTimestamp scts;
    SmsConcat concat;
    std::string text;
    std::string data;
    size_t replaced = 0;
};

constexpr size_t kLimitPduBytes = 12 + 164;

PduError decodePdu(std::string_view hex, int tpdu_len, SmsPdu& out);
PduError decodePduBytes(const uint8_t* bytes, size_t len, int tpdu_len, SmsPdu& out);

struct SubmitOptions {
    uint8_t max_parts = 8;
    uint8_t concat_ref = 0;
};

struct SubmitPart {
    std::string hex;
    int tpdu_len = 0;
};

enum class EncodeError : uint8_t { None, BadNumber, Empty, BadUtf8, TooLong };

EncodeError encodeSubmit(std::string_view number, std::string_view utf8, const SubmitOptions& opt,
                         std::vector<SubmitPart>& out);

// Only applies to a locally generated SMS-SUBMIT, after an explicit
// rejection for invalid PDU parameters. Does not change the message body.
bool alternateSubmit(std::string_view original, std::string_view smsc_hex, SubmitPart& out);

int64_t unixFromCivil(int year, int month, int day, int hour, int minute, int second);

uint64_t fnv1a64(const uint8_t* data, size_t len, uint64_t seed = 0xcbf29ce484222325ULL);

}

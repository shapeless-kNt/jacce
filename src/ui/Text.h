#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace jacce::text {

std::string sanitizeUntrusted(const std::string& in, size_t max_bytes = 4096);
// Bounded diagnostics only. Do not pass an SMS, raw AT command or SIM code.
std::string modemDetail(const std::string& input);

std::string foldForFont(std::string_view in);

struct SmsLength {
    bool gsm7 = true;
    int units = 0;
    int segments = 0;
    int per_segment = 160;
    int left = 160;
};
SmsLength smsLength(const std::string& utf8);
std::string mobileNumber(const std::string& input, bool sms);

int localDay(int64_t t);
std::string roomTime(int64_t t, int64_t now);
std::string shortTime(int64_t t, int64_t now);

std::string ago(int64_t t, int64_t now);

std::string duration(uint32_t seconds);

std::string shortHash(const std::string& hex, size_t n = 4);

}

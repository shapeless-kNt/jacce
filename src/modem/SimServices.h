#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace jacce::modem {

enum class SimAction : uint8_t {
    Info, Pin, Puk, Ussd, Cancel, AutoNetwork, EnableIms, SetApn, AutoApn, PppIpv4,
    RadioMode, ScanOperators, SelectOperator, AtCommand, RecoverNetwork
};

inline bool simDigits(std::string_view s, size_t lo, size_t hi) {
    return s.size() >= lo && s.size() <= hi && s.find_first_not_of("0123456789") == s.npos;
}

inline bool validUssd(std::string_view s) {
    return !s.empty() && s.size() <= 80 && s.find_first_not_of("0123456789*#") == s.npos;
}

bool parseAttempts(std::string_view s, int& pin, int& puk);
bool parseUssd(std::string_view s, int& mode, std::string& value);
int imsSwitch(std::string_view line);
int imsRegistration(std::string_view line);
int imsCapabilities(std::string_view line);

}

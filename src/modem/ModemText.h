#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace jacce::modem {

constexpr size_t kLimitDialLength = 32;

bool validateDialNumber(std::string_view in, std::string& out);

bool validDtmf(char c);

std::string displayNumber(std::string_view in);

std::string sanitizeForDisplay(std::string_view in, size_t max_bytes = 4096);

void sha256(const uint8_t* data, size_t len, uint8_t out[32]);

}

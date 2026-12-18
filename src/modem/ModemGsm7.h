#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace jacce::modem::gsm7 {

constexpr uint8_t kEscape = 0x1B;

int32_t defaultToUnicode(uint8_t septet);

int32_t extensionToUnicode(uint8_t septet);

int fromUnicode(int32_t cp, uint8_t out[2]);

bool unpack(const uint8_t* data, size_t len, size_t bit_offset, size_t count, uint8_t* out);

bool pack(const uint8_t* septets, size_t count, size_t bit_offset, uint8_t* out, size_t cap);

size_t decode(const uint8_t* septets, size_t count, std::string& out);

}

namespace jacce::modem::ucs2 {

size_t decode(const uint8_t* p, size_t len, std::string& out);

}

namespace jacce::modem::utf8 {

bool next(std::string_view s, size_t& i, int32_t& cp);
void append(std::string& out, int32_t cp);

}

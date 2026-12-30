#pragma once

// Offline internet APNs. Supply the SIM's home PLMN, never the serving PLMN.
// See docs/apn-directory.md and licenses/ApnDirectory.txt for sources and limits.
#include <cstdint>
#include <string>
#include <string_view>

namespace jacce::modem::apn {
namespace detail {

// One binary-search key per home network. The compiler builds and reads the
// bit fields in the same translation unit, with no wire-format dependency.
struct Home {
    std::uint32_t key : 21;
    std::uint32_t first : 10;
    std::uint32_t alsoPlain : 1;
};

struct Entry {
    std::uint16_t spnOffset;
    std::uint16_t internetOffset;
};
static_assert(sizeof(Home) == 4 && sizeof(Entry) == 4);

#include "ApnDirectoryData.inc"

inline bool equalSpn(std::string_view input, std::string_view folded) {
    if (input.size() != folded.size()) return false;
    for (std::size_t i = 0; i < input.size(); ++i) {
        char c = input[i];
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
        if (c != folded[i]) return false;
    }
    return true;
}

} // namespace detail

inline std::string lookup(std::string_view home, std::string_view spn) {
    if ((home.size() != 5 && home.size() != 6) || spn.size() > 64) return {};
    std::uint32_t key = 1; // Preserve all leading zeros and the exact MNC length.
    for (char c : home) {
        if (c < '0' || c > '9') return {};
        key = key * 10u + unsigned(c - '0');
    }
    if (!spn.empty()) {
        while (!spn.empty() && spn.front() == ' ') spn.remove_prefix(1);
        while (!spn.empty() && spn.back() == ' ') spn.remove_suffix(1);
        if (spn.empty()) return {};
    }
    constexpr auto count = sizeof(detail::homes) / sizeof(detail::Home) - 1; // final boundary
    std::size_t start = 0, end = count;
    while (start < end) {
        const auto middle = start + (end - start) / 2;
        if (detail::homes[middle].key < key) start = middle + 1;
        else end = middle;
    }
    if (start == count || detail::homes[start].key != key) return {};
    const auto& group = detail::homes[start];
    if (spn.empty() && group.alsoPlain)
        return detail::strings + detail::directory[group.first].internetOffset;
    for (std::size_t i = group.first; i < detail::homes[start+1].first; ++i) {
        const auto& row = detail::directory[i];
        if (detail::equalSpn(spn, detail::strings + row.spnOffset))
            return detail::strings + row.internetOffset;
    }
    // A nonempty, unknown SPN never falls back to the host operator.
    return {};
}

} // namespace jacce::modem::apn

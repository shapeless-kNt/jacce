#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace jacce::modem::package {
using View = std::string_view;
constexpr View madlRevision = "A011B18V03A7682M7_A7682E_V102210927";
// Technical identifiers only. A matching build does not identify a
// commercial part number or authorize an image for this hardware.
struct SplitRevision {
    View brief, build, canonical;
    bool matches(View report) const {
        return report == brief || report == canonical.substr(0,17);
    }
};
inline constexpr SplitRevision splitRevisions[] = {
    {"A011B15A7682M7", "A7682M7_B15V01_241119", "A011B15V01A7682M7_A7682E_V102210927"},
    {"A011B18A7682M7", "A7682M7_B18V03_260630", madlRevision}
};
constexpr size_t maxSize = 5 * 1024 * 1024;
inline bool digits(View s) { return !s.empty() && s.find_first_not_of("0123456789") == View::npos; }

struct Revision {
    View family, sku;
    unsigned build;
    bool parse(View v) {
        if (v.size() != 32 && v.size() != 35) return false;
        family = v.substr(0, 4);
        if ((family != "A011" && family != "A110" && family != "A124") ||
            v[4] != 'B' || !digits(v.substr(5, 2))) return false;
        build = unsigned(v[5]-'0')*10u + unsigned(v[6]-'0');
        if (family == "A011" && build < 10) return false;
        v.remove_prefix(7);
        if (v.size() == 28) {
            if (v[0] != 'V' || !digits(v.substr(1,2))) return false;
            v.remove_prefix(3);
        }
        sku = v;
        return v.substr(0,15) == (family == "A110" ? "A7682M6_A7682E_" : "A7682M7_A7682E_") &&
               v[15] == 'V' && digits(v.substr(16));
    }
};
// A revision match is necessary, never sufficient to establish delta provenance.
// The Vxx suffix distinguishes builds without defining their order.
inline View operation(View from, View to) {
    Revision a{}, b{};
    if (!a.parse(from) || !b.parse(to) || a.sku != b.sku || from == to) return {};
    if (a.family == b.family && a.build < b.build) return "UPGRADE";
    if (from.size()!=35 || to.size()!=35) return {};
    return a.family == b.family && a.build > b.build ? "DOWNGRADE" : "CROSSGRADE";
}
inline bool upgrade(View from, View to) { return operation(from,to)=="UPGRADE"; }
inline bool madlCandidate(View from) { return upgrade(from, madlRevision); }
} // namespace jacce::modem::package

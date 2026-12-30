#pragma once

#include <string_view>

namespace jacce::modem::emergency {

// Keep dial strings literal, including leading zeroes. The caller supplies
// the numeric serving network only while registered, never the SIM's home ID.
inline constexpr bool universal(std::string_view number) {
    return number == "112" || number == "911";
}

inline constexpr bool withoutSim(std::string_view number) {
    return number == "000" || number == "08" || number == "110" ||
           number == "999" || number == "118" || number == "119";
}

inline constexpr bool italian(std::string_view number) {
    return number == "113" || number == "115" || number == "118";
}

inline constexpr bool known(std::string_view number) {
    return universal(number) || withoutSim(number) || italian(number);
}

inline constexpr bool allowed(std::string_view number, bool noSim, std::string_view servingPlmn) {
    if (universal(number)) return true;
    if (noSim) return withoutSim(number);
    return italian(number) && (servingPlmn.size() == 5 || servingPlmn.size() == 6) &&
           servingPlmn.substr(0, 3) == "222" &&
           servingPlmn.find_first_not_of("0123456789") == std::string_view::npos;
}

} // namespace jacce::modem::emergency

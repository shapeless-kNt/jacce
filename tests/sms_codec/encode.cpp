#include "ModemPdu.h"
#include <iostream>
using namespace jacce::modem;
int main() {
    std::string number, utf8;
    std::vector<SubmitPart> encoded;
    while (std::cin >> number >> utf8) {
        if (encodeSubmit(number, utf8, {8,93}, encoded) != EncodeError::None) return 2;
        for (auto& e : encoded) {
            SubmitPart alt;
            if (!alternateSubmit(e.hex, "07919333133254F6", alt)) return 3;
            std::cout << e.hex << ' ' << e.tpdu_len << ' ' << alt.hex << ' ' << alt.tpdu_len << ' ';
        }
        std::cout << '\n';
    }
}

#pragma once
#include <cstdint>

struct UserSettings {
    uint32_t loraFrequency = 869475000, loraBW = 125000;
    uint8_t loraSF = 7, loraCR = 5;
    int loraTxPower = 18;
    long loraPreamble = 18;
    bool loraEnabled = true;
};

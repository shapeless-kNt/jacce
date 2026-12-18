#pragma once

#include <stdint.h>

namespace handheld::sx1262_timing {

constexpr uint32_t tcxoStartupTicks = 0x00A000;
constexpr uint32_t tcxoStartupMs = (tcxoStartupTicks + 63) / 64;

constexpr uint32_t tcxoTimeoutMs() {
    return tcxoStartupMs + 1000;
}

constexpr uint32_t calibrationTimeoutMs(bool usesTcxo) {
    return 500 + (usesTcxo ? tcxoTimeoutMs() : 0);
}

constexpr uint32_t bandwidthHz(uint8_t code) {
    switch (code) {
        case 0x00: return 7812;
        case 0x08: return 10416;
        case 0x01: return 15625;
        case 0x09: return 20833;
        case 0x02: return 31250;
        case 0x0A: return 41666;
        case 0x03: return 62500;
        case 0x04: return 125000;
        case 0x05: return 250000;
        case 0x06: return 500000;
        default: return 0;
    }
}

constexpr uint32_t rnodeBandwidthHz(uint8_t code) {
    switch (code) {
        case 0x00: return 7800;
        case 0x08: return 10400;
        case 0x01: return 15600;
        case 0x09: return 20800;
        case 0x02: return 31250;
        case 0x0A: return 41700;
        case 0x03: return 62500;
        case 0x04: return 125000;
        case 0x05: return 250000;
        case 0x06: return 500000;
        default: return 0;
    }
}

constexpr bool lowDataRateOptimize(uint8_t sf, uint8_t bandwidthCode) {
    const uint32_t khz = rnodeBandwidthHz(bandwidthCode) / 1000;
    return sf >= 5 && sf <= 12 && khz != 0 && (uint32_t{1} << sf) / khz > 16;
}

constexpr uint32_t bitrate(uint8_t sf, uint8_t bandwidthCode, uint8_t codingRateDenominator) {
    const uint32_t bw = bandwidthHz(bandwidthCode);
    if (sf < 5 || sf > 12 || !bw || codingRateDenominator < 5 || codingRateDenominator > 8)
        return 0;

    return static_cast<uint32_t>(uint64_t{sf} * 4 * bw /
                                ((uint64_t{1} << sf) * codingRateDenominator));
}

struct Modem {
    uint8_t spreadingFactor;
    uint8_t bandwidthCode;
    uint8_t codingRateDenominator;
    uint16_t preambleSymbols;
    bool implicitHeader;
    bool crc;
    bool lowDataRateOptimize;
};

constexpr uint32_t airtimeMs(uint16_t physicalBytes, Modem modem) {
    const uint8_t sf = modem.spreadingFactor;
    const uint32_t bw = bandwidthHz(modem.bandwidthCode);
    const uint8_t cr = modem.codingRateDenominator;
    if (physicalBytes > 255 || sf < 5 || sf > 12 || !bw || cr < 5 || cr > 8)
        return 0;

    int32_t numerator = 8 * static_cast<int32_t>(physicalBytes) + (modem.crc ? 16 : 0) -
                        4 * sf + (modem.implicitHeader ? 0 : 20) + (sf > 6 ? 8 : 0);
    if (numerator < 0) numerator = 0;
    const uint32_t denominator = 4 * (sf - (sf > 6 && modem.lowDataRateOptimize ? 2 : 0));
    const uint32_t groups = (static_cast<uint32_t>(numerator) + denominator - 1) / denominator;
    const uint64_t quarterSymbols =
        uint64_t{4} * (uint32_t{modem.preambleSymbols} + groups * cr + (sf <= 6 ? 14 : 12)) + 1;
    const uint64_t numeratorMs = quarterSymbols * (uint64_t{1} << sf) * 1000;
    const uint64_t denominatorMs = uint64_t{4} * bw;

    return static_cast<uint32_t>((numeratorMs + denominatorMs - 1) / denominatorMs);
}

constexpr uint32_t MAX_SUPPORTED_FRAME_AIRTIME_MS =
    airtimeMs(255, {12, 0x00, 8, 65, false, true, true});
static_assert(MAX_SUPPORTED_FRAME_AIRTIME_MS == 254428, "update timing envelope evidence");

}

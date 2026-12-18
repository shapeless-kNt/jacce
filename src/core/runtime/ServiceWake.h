#pragma once

#include <cstdint>

namespace handheld {
void serviceWake();
void serviceWakeFromIsr();

void serviceQuietMs(uint32_t ms, uint16_t why = 0);

struct ServicePace {
    uint32_t passes = 0;
    uint32_t long_passes = 0;
    uint32_t max_ms = 0;
    uint32_t quiet_ms = 0;
    uint16_t quiet_why = 0;
    uint32_t busy_us = 0;
    uint32_t net_us = 0;
    uint32_t proto_us = 0;
    uint32_t proto_passes = 0;
};

void servicePaceNet(uint32_t net_us, uint32_t proto_us, bool proto_ran);
ServicePace servicePace();
}

#pragma once

#include <stddef.h>
#include <stdint.h>

namespace RustAutoWire {

constexpr uint16_t DISCOVERY_PORT = 29716;
constexpr uint16_t DATA_PORT = 42671;
constexpr uint16_t UNICAST_DISCOVERY_PORT = 29717;
constexpr uint32_t BEACON_INTERVAL_MS = 1600;
constexpr uint32_t REVERSE_PEERING_INTERVAL_MS = 5200;
constexpr uint32_t PEER_JOB_INTERVAL_MS = 4000;
constexpr uint32_t PEER_EXPIRY_MS = 22000;
constexpr uint32_t MCAST_ECHO_TIMEOUT_MS = 6500;
constexpr size_t BEACON_LEN = 32;
constexpr uint32_t HW_MTU = 1196;

}

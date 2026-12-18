#pragma once
#include <stdint.h>

namespace handheld::network_timing {

constexpr uint32_t WifiConnectMs = 30000;
constexpr uint32_t WifiScanMs = 15000;
constexpr uint32_t ReconnectLimitMs = 60000;
constexpr uint32_t AutoInitialMs = 1500;
constexpr uint32_t AutoPollMs = 2000;
constexpr uint32_t AutoRetryMs = 5000;
constexpr uint32_t AutoRetryLimitMs = 30000;
constexpr uint32_t AutoNoticeMs = 10000;

constexpr int TcpKeepIdleSeconds = 60;
constexpr int TcpKeepIntervalSeconds = 15;
constexpr int TcpKeepCount = 4;
}

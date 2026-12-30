#pragma once

#include <cstdint>
#include "power/EnergyPolicy.h"
#include <string>
#include <vector>
#include "../../../net/NetworkConfig.h"

struct esp_netif_obj;

namespace jacce::fw::wifi {

enum class State : uint8_t { Off, Connecting, Connected, NoNetwork };

struct Network {
    std::string ssid;
    std::string password;
    net::IPv4Config ip;
};
struct ScanResult {
    std::string ssid;
    int8_t rssi = 0;
    bool secure = true;
};

void setNetworks(const std::vector<Network>& nets);
void setAllowed(bool on);
void setEnergyPolicy(power::EnergyPolicy policy);
bool requiresAwake();
void poll(uint32_t now_ms);

State state();
// UI task only. Copy the strings before the next poll.
const std::string& displaySsid();
int8_t rssi();
const std::string& address();
esp_netif_obj* netif();
bool dns(uint32_t out[2]);

bool cancelScan();
bool startScan();
bool scanResult(std::vector<ScanResult>& out);

}

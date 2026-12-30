#pragma once
#include <Arduino.h>
#include "hal/ClockConfidence.h"
#include <esp_netif_sntp.h>
#include <atomic>
namespace handheld {

inline std::atomic<bool> ntpSynced{false};
inline bool configureNetworkTime(const char* server) {
    ntpSynced.store(false);
    esp_sntp_config_t config=ESP_NETIF_SNTP_DEFAULT_CONFIG(server);
    config.wait_for_sync=false;
    config.sync_cb=[](struct timeval* value){
        if (value && ClockConfidence::networkSyncCompleted(value->tv_sec)) ntpSynced.store(true);
    };
    ClockConfidence::networkSyncStarted();
    return esp_netif_sntp_init(&config)==ESP_OK;
}
inline void stopNetworkTime() { esp_netif_sntp_deinit();ntpSynced.store(false); }
}

#pragma once
#include "ui/Model.h"
#include "power/StandbyMeter.h"

namespace jacce::fw {
inline power::StandbyEnvironment standbyEnvironment(const model::Model& m, bool modemOn,
                                                    uint8_t phase, power::LoRaRest radio, bool rawMotion=false) {
    power::StandbyEnvironment e;
    if (modemOn) {
        e.registration = m.status.registration;
        e.ims = m.status.ims_registered;
        e.band = m.status.lte_band;
        // Band -1 can mean either LTE without band data or a different RAT.
        const auto& tech = m.status.radio_tech;
        e.access = tech == "LTE" ? 1 : tech == "GSM" ? 2 : tech == "GPRS" ? 3 :
                   tech == "EDGE" ? 4 : tech == "3G" ? 5 : 0;
    }
    e.bluetooth = phase;
    e.devices = unsigned(m.status.storage_ok) | (m.motion.available << 1) |
        (m.motion.counting << 2) | (m.motion.waking << 3) | (m.motion.fall_ready << 4) |
        (rawMotion << 5);
    e.radio = radio;
    return e;
}

// Volatile grouping key only. Never persist as a settings ABI.
inline uint32_t standbySignature(const model::Model& m, bool gnss, bool espNow,
                                 bool lightSleep, bool bluetooth) {
    const auto& cfg = m.settings;
    const auto& st = m.status;
    // Keep distinct configurations separate, even when their measured rates
    // are close. Use actual link states as well as requested radio modes.
    return uint32_t(cfg.energy_profile) | (uint32_t(cfg.lte_watchdog) << 2) |
        (uint32_t(st.modem) << 4) | (uint32_t(st.data) << 7) | (uint32_t(st.wifi) << 9) |
        (st.lora_ok << 11) | (gnss << 12) | (cfg.bluetooth_on << 13) |
        (cfg.motion_wake << 14) | (cfg.step_counter << 15) | (cfg.fall_detection << 16) |
        (cfg.power_log << 17) | (cfg.radio_silence << 18) | (st.onNetwork() << 19) |
        (cfg.lte_voice << 20) | (uint32_t(cfg.lte_data) << 21) | (cfg.wifi_on << 23) |
        (cfg.gnss_on << 24) | (cfg.lora_power << 25) | (st.hub_up << 26) |
        (espNow << 27) | (lightSleep << 28) |
        (bluetooth << 29) | (cfg.modem_power << 30) |
        (uint32_t(cfg.lora_tx) << 31);
}
}

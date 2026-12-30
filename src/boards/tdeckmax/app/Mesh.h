#pragma once

#include <cstdint>
#include "power/EnergyPolicy.h"
#include "motion/MotionPolicy.h"
#include "net/LinkPolicy.h"
#include <string>

namespace handheld {
class ServiceClient;
}

namespace jacce::fw::mesh {

bool begin(void (*historyWake)() = nullptr);

void loop();
bool running();
uint32_t transmittedMs();
uint32_t rrcCostMs(unsigned envelope);
void setLoraTxAllowed(bool allowed);
void setEnergyPolicy(power::EnergyPolicy policy);
void setRadioAvailability(bool lora,bool gnss);
handheld::ServiceClient& client();

struct NetSettings {
    std::string hub_host;
    uint16_t hub_port = 0;
    std::string lora_ifac_name, lora_ifac_pass;
    std::string hub_ifac_name, hub_ifac_pass;
    int32_t gravity_lora = 0, gravity_wifi = 0, gravity_lte = 0;
    bool stamps_enforced = false;
    bool ratchets_enforced = true;
    bool operator==(const NetSettings& o) const {
        return hub_host == o.hub_host && hub_port == o.hub_port && lora_ifac_name == o.lora_ifac_name &&
               lora_ifac_pass == o.lora_ifac_pass && hub_ifac_name == o.hub_ifac_name &&
               hub_ifac_pass == o.hub_ifac_pass && stamps_enforced == o.stamps_enforced &&
               ratchets_enforced == o.ratchets_enforced && gravity_lora == o.gravity_lora &&
               gravity_wifi == o.gravity_wifi && gravity_lte == o.gravity_lte;
    }
    bool operator!=(const NetSettings& o) const { return !(*this == o); }
};
const char* posixTimezone();
NetSettings netSettings();
bool networkSaved();
void setNetSettings(const NetSettings& ns);
bool hubConfigured();

struct Gnss {
    int8_t sats = -1;
    bool fix = false;
    bool powered = false;
};
Gnss gnss();
void fallLocation(bool enabled);
void navigationLocation(bool enabled);
jacce::motion::Fix navigationFix();
jacce::motion::Fix lastFallFix();
bool hubConnected();

bool needsRrcImport();
void setUplink(net::Uplink uplink, bool newAddress = false);

bool command(const char* line);

}

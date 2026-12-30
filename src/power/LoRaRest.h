#pragma once
#include <atomic>
#include <cstdint>

namespace jacce::power {
// Only the mesh owner samples BUSY. Never send GetStatus to a sleeping
// SX1262, since the falling NSS edge would wake it.
enum class LoRaRest : uint8_t { Unknown, Active, High, Low };
inline std::atomic<LoRaRest> loraRest{LoRaRest::Unknown};

template<class Radio, class Owner>
void sampleLoRa(Radio& radio, Owner& owner) {
    const auto state = !radio.isRadioOnline() ? LoRaRest::Unknown :
        owner.isOnline() ? LoRaRest::Active :
        !radio.sleepRequested() ? LoRaRest::Unknown :
        radio.sleepBusyHigh() ? LoRaRest::High : LoRaRest::Low;
    if (loraRest.load() != state) loraRest.store(state);
}

// Until the service takes ownership, all failed exits must leave RX off.
template<class Radio, class Owner>
struct LoRaBoot {
    Radio& radio;
    Owner& owner;
    bool released = false;
    ~LoRaBoot() {
        if (released) return;
        if (owner.isOnline()) owner.stop();
        if (radio.isRadioOnline()) radio.sleep();
        sampleLoRa(radio, owner);
    }
};
}

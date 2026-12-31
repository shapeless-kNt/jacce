#pragma once

#include "power/HoldTimes.h"
#include <cstddef>
#include <cstdint>

namespace jacce::fw::pm {

using Hold = power::SleepHold;
power::HoldTimes holdTimes();

void init();

void begin();

void hold(Hold why, bool on);
// Exclusive worker holds only. The caller must own the hold on entry.
void networkWait(Hold owner, uint32_t ms);
void setReceiveInterval(uint16_t ms);
void receiveWait(Hold owner, uint32_t activeMs);
uint16_t holds();
uint16_t holdsSeen();
bool lightSleep();
uint16_t cpuFloorMhz();
void setStandbyFloor(uint16_t mhz);
uint32_t sleptMs();
bool wakeAttach(uint8_t pin, bool active_high, void (*handler)());
void maskFromIsr(uint8_t pin);
bool wakeArmed(uint8_t pin, bool active_high);
bool rearm(uint8_t pin, bool active_high);
void wakeDetach(uint8_t pin);

void keepInSleep(uint8_t pin, bool keep);

}

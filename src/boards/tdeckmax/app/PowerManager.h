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
uint16_t holds();
uint16_t holdsSeen();
const char* names(uint16_t mask, char* buf, size_t size);

void setLightSleep(bool on, bool save);
bool lightSleep();
uint16_t cpuFloorMhz();
void setCpuFloor(uint16_t mhz);
void setStandbyFloor(bool enabled);
uint32_t sleptMs();
uint32_t sleeps();

void printWhyAwake();

void printTasks(uint32_t window_ms);

void trySleep(uint32_t ms);

bool wakeAttach(uint8_t pin, bool active_high, void (*handler)());
void maskFromIsr(uint8_t pin);
bool wakeArmed(uint8_t pin, bool active_high);
bool rearm(uint8_t pin, bool active_high);
void wakeDetach(uint8_t pin);

void keepInSleep(uint8_t pin, bool keep);

}

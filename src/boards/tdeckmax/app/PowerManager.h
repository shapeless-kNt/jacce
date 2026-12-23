#pragma once

#include <cstddef>
#include <cstdint>

namespace jacce::fw::pm {

enum class Hold : uint8_t { Boot, Usb, Modem, Gnss, Panel, Light, Audio, Wifi, Game, Bluetooth, Alert, Utility, Ssh, Irc, Irc2, Count };

void init();

void begin();

void hold(Hold why, bool on);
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

void wakeAttach(uint8_t pin, bool active_high, void (*handler)());
void maskFromIsr(uint8_t pin);
void rearm(uint8_t pin);
void wakeDetach(uint8_t pin);

void keepInSleep(uint8_t pin, bool keep);

}

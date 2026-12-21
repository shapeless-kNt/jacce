#pragma once
#include <cstdint>
namespace jacce::fw::usbnet {
enum Mode : uint8_t { Off, Rndis, Ecm };
enum class Status : uint8_t { Off, Starting, Waiting, Sharing, Stopped, Failed };
uint8_t mode();
Status status();
bool start(uint8_t requested);
void observe(bool onLte, bool cable);
void stop();
}

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include "ui/DataUsage.h"

struct esp_netif_obj;

namespace jacce::fw::datalink {

enum class State : uint8_t { Down, Starting, Up, Failed };

using Writer = std::function<void(const uint8_t*, size_t)>;

utility::Bytes takeTraffic();
bool init(void (*notifyOwner)() = nullptr);
void start(Writer toModem);
void input(const uint8_t* data, size_t len);
bool stop(bool onlyIfStarting = false);

bool closing();
void closeDone();
State state();
uint32_t ipv4();

void setModemDns(uint32_t primary, uint32_t secondary);

bool dns(uint32_t out[2]);
::esp_netif_obj* pppNetif();

}

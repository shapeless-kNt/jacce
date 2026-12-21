#pragma once
#include <cstdint>
#include <string>
#include "modem/BasebandUsb.h"

namespace jacce::fw::baseband::ota {
enum class State : uint8_t { Idle, Downloading, Ready, Manifest, Clock, Network, Storage, Digest, Memory };
// UI thread only. Download never requests a restart or reserves the modem.
bool start(const std::string& source, const std::string& interfaceName);
State state();
std::string target();
bool select();
// One-shot handoff to the service on a controlled software restart.
std::string takePin();
struct Staged {
    std::string pin;
    bool prepare(const std::string& source, modem::package::Upload& upload);
    bool read(uint8_t* data, size_t size);
};
} // namespace jacce::fw::baseband::ota

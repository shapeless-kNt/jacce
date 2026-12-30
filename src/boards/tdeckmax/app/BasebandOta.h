#pragma once
#include <cstdint>
#include <string>
#include "modem/BasebandUsb.h"

namespace jacce::fw::baseband::ota {
enum class State : uint8_t { Idle, Downloading, Ready, Manifest, Clock, Network, Storage, Digest, Memory };
// UI thread only. Empty interface selects local SD verification exclusively.
// Neither path requests a restart or reserves the modem.
bool start(const std::string& source, const std::string& interfaceName);
void cancelDownload();
State state();
std::string target();
bool select();
// One-shot handoff to the service on the UI thread.
std::string takePin();
std::string hashPages(const modem::package::Pages& data);
struct Staged {
    std::string pin;
    bool local = false;
    bool prepare(const std::string& source, modem::package::Upload& upload);
    bool read(modem::package::Pages& data);
};
} // namespace jacce::fw::baseband::ota

#pragma once
#include "modem/ModemPlatform.h"

namespace jacce::fw::profiles {
// Initialization precedes the phone task. The phone task is the sole
// subsequent writer. UI polling only reads the published state.
void begin(bool restored);
modem::ProfileState state();
bool hasCache();
bool capture(const modem::NetworkProfile& profile);
bool canRecord(const modem::SimDigest& owner);
std::string savedGsm(const modem::SimDigest& owner);
modem::ProfileState pending(modem::NetworkProfile& profile);
void deferGsmForCheck(bool enabled);
void progress(modem::ProfileState value);
void observe(const modem::NetworkProfile& profile);
void chosen(const modem::NetworkProfile& profile);
void incomplete(const modem::SimDigest& owner,uint8_t fields);
}

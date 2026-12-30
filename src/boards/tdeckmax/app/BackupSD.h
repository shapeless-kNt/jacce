#pragma once

#include "BackupStream.h"
#include <string>

namespace jacce::fw::backup::sd {

// Offline only. The caller owns the mounted card and the SPI bus until reboot.
// The archive itself and all transaction files live outside the managed roots.
// alarms, when supplied, has one nullable user-selected path for each of the
// eight slots. External audio is streamed into the managed tree in the archive.
bool save(Writer&, const char* const* alarms = nullptr);

// For alarm playback only, after validating the selection and taking the SD
// lock. Keep the original NVS path intact even when using a restored copy.
std::string alarmPath(unsigned slot, const char* original);

// With stage=false this only consumes and validates the SD section. Otherwise,
// build private trees. Persist the transaction ID (16 bytes) and expected
// SHA-256 (32 bytes) in the internal journal, never trust the card for these.
bool restore(Reader&, bool stage, const uint8_t* id, uint8_t* digest);

// Verify the staged bytes before publishing the journal and on each recovery.
// Each root may be on either side of its rename when power was interrupted.
bool ready(const uint8_t* id, const uint8_t* digest);
bool commit(const uint8_t* id);

// Only call finish once the journal records completion of the internal and SD
// changes. Recheck live files before removing the old trees, including when
// retrying a cleanup whose marker has already been removed.
bool finish(const uint8_t* id, const uint8_t* digest);
// Only call discard before a commit has been authorized.
bool discard();

} // namespace jacce::fw::backup::sd

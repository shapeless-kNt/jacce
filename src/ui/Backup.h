#pragma once

#include "I18n.h"

namespace jacce::ui {

// Shared by the settings page and the offline operation at boot.
enum class BackupResult : uint8_t {
    Idle, Pending, Saved, Restored, Busy, NoCard, NoFile, WrongCode,
    InvalidArchive, NoSpace, IoError, LowBattery, CheckpointError, ConversionFailed, Interrupted,
    ReadingModem, ModemError
};

inline const char* backupMessage(BackupResult status) {
    switch (status) {
        case BackupResult::Idle: return "";
        case BackupResult::Pending: return TR("Keep the device on and the microSD inserted.");
        case BackupResult::Saved: return TR("Backup saved to /jacce.txt.");
        case BackupResult::Restored: return TR("Backup restored. Unlock with the backup passcode.");
        case BackupResult::Busy: return TR("Device busy. Finish calls and transfers first.");
        case BackupResult::NoCard: return TR("Insert a writable microSD and restart.");
        case BackupResult::NoFile: return TR("No /jacce.txt or /jacce.jbk on this microSD.");
        case BackupResult::WrongCode: return TR("Check your current device passcode.");
        case BackupResult::InvalidArchive: return TR("Wrong backup passcode or damaged file.");
        case BackupResult::NoSpace: return TR("Not enough free space on the microSD card.");
        case BackupResult::IoError: return TR("Storage error. Check the microSD and try again.");
        case BackupResult::LowBattery: return TR("Charge the device before continuing.");
        case BackupResult::CheckpointError: return TR("Restore incomplete. Restart to reload drafts and call history.");
        case BackupResult::ConversionFailed: return TR("Migration stopped. Check internal capacity and microSD space.");
        case BackupResult::Interrupted: return TR("Operation interrupted. Keep the microSD inserted.");
        case BackupResult::ReadingModem: return TR("Reading modem profile and call volume. Keep the device unlocked.");
        case BackupResult::ModemError: return TR("Backup stopped. Check the modem and original SIM, then retry.");
    }
    return TR("Storage error. Check the microSD and try again.");
}

} // namespace jacce::ui

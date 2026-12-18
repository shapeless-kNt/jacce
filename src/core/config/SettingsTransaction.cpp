#include "SettingsTransaction.h"
#include "util/DisplayName.h"
#include "runtime/TaskOwner.h"
#include "storage/StorageLease.h"
#include <cstring>

namespace {
using State = SettingsTransaction::State;
constexpr SettingsTransaction::Result Complete{State::Complete, "Settings saved"};
constexpr SettingsTransaction::Result Pending{State::Pending, "Settings committed; recovery pending"};
constexpr SettingsTransaction::Result Recovery{State::RecoveryRequired, "Settings recovery required"};
constexpr SettingsTransaction::Result NoMemory{State::Invalid, "Settings memory unavailable; retry"};
constexpr SettingsTransaction::Result Busy{State::Busy, "Storage busy; try again"};

bool sameBytes(const String& left, const String& right) {
    return left.length() == right.length() && (!left.length() ||
        memcmp(left.c_str(), right.c_str(), left.length()) == 0);
}

bool fitsWiFiString(const String& value, size_t maximum) {

    return value.length() <= maximum && (!value.length() || !memchr(value.c_str(), 0, value.length()));
}

bool validAPPassword(const String& value) {
    const size_t length = value.length();
    if (!length) return true;
    if (length < 8 || !fitsWiFiString(value, 64)) return false;
    if (length < 64) return true;

    for (size_t i = 0; i < length; ++i) {
        const char c = value[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
            return false;
    }
    return true;
}

const char* changedCredentialError(const UserSettings& saved, const UserSettings& edited) {
    if (!sameBytes(saved.wifiAPSSID, edited.wifiAPSSID) && !fitsWiFiString(edited.wifiAPSSID, 32))
        return "AP SSID: 0-32 bytes; no NUL";
    if (!sameBytes(saved.wifiAPPassword, edited.wifiAPPassword) && !validAPPassword(edited.wifiAPPassword))
        return "AP key: empty/8-63 bytes/64 hex";
    for (const auto& network : edited.wifiSTANetworks) {
        bool knownSSID = false, unchanged = false;

        for (const auto& old : saved.wifiSTANetworks) {
            if (!sameBytes(old.ssid, network.ssid)) continue;
            knownSSID = true;
            unchanged = unchanged || sameBytes(old.password, network.password);
        }
        if (!knownSSID && !fitsWiFiString(network.ssid, 32)) return "STA SSID: 0-32 bytes; no NUL";

        if (!unchanged && !fitsWiFiString(network.password, 64)) return "STA key: 0-64 bytes; no NUL";
    }
    return nullptr;
}
}

bool SettingsTransaction::bind(UserConfig& config, const std::string& hash) {
    if (hash.size() != 32) return false;
    memset(config._nameIdentity, 0, sizeof config._nameIdentity);
    for (size_t i = 0; i < hash.size(); ++i) {
        const char c = hash[i];
        const int n = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (n < 0) return false;
        config._nameIdentity[i / 2] |= uint8_t(n << (i % 2 ? 0 : 4));
    }
    config._nameBound = true;
    return true;
}

bool SettingsTransaction::matches(const UserConfig& config, const std::string& hash) {
    if (!config._nameBound || hash.size() != 32) return false;
    static constexpr char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < 16; ++i)
        if (hash[2*i] != digits[config._nameIdentity[i] >> 4] || hash[2*i+1] != digits[config._nameIdentity[i] & 15]) return false;
    return true;
}

SettingsTransaction::Result SettingsTransaction::apply(UserConfig& effective, UserConfig& candidate,
        IdentityManager& identities, SDStore& sd, FlashStore& flash) {
    handheld::assertDeviceOwner();

    handheld::storage::StorageLease lease;
    if (!lease.held()) return Busy;
    if (&effective == &candidate) return {State::Invalid, "Settings candidate must be separate"};
    if (effective._recoveryRequired) return Recovery;
    if (effective._namePending) return Pending;
    if (!candidate.settings().propagation.valid())
        return {State::Invalid, "Invalid propagation settings"};
    if (const char* error = changedCredentialError(effective.settings(), candidate.settings()))
        return {State::Invalid, error};
    const int index = identities.activeIndex();
    if (!identities.validateSlot(index)) return Recovery;
    const auto& slot = identities.identities()[index];
    if (candidate.settings().displayName != slot.displayName &&
        !handheld::validNewDisplayName(candidate.settings().displayName.c_str(), candidate.settings().displayName.length()))
        return {State::Invalid, "Name must contain at most 16 valid characters"};
    candidate._recoveryRequired = false;
    if (!bind(candidate, slot.hash)) return Recovery;

    candidate.settings().nameComplete = candidate.settings().nameComplete || slot.nameComplete || !candidate.settings().displayName.isEmpty();
    candidate._namePending = candidate.settings().displayName != slot.displayName ||
        candidate.settings().nameComplete != slot.nameComplete;
    size_t length = 0;
    const auto prepared = candidate.prepareJson(true, PersistedLimit, length);
    if (prepared == UserConfig::SaveResult::NoMemory) {
        UserConfig::saveMemoryFailure("prepare", length);
        return NoMemory;
    }
    if (prepared != UserConfig::SaveResult::Complete)
        return {State::Invalid, "Settings exceed saved record capacity"};
    const auto saved = candidate.savePrepared(flash, length);
    if (saved == UserConfig::SaveResult::NoMemory) return NoMemory;
    if (saved != UserConfig::SaveResult::Complete)
        return {State::Invalid, "Save failed; settings unchanged"};
    if (candidate._namePending) {

        effective._namePending = true;
        memcpy(effective._nameIdentity, candidate._nameIdentity, sizeof effective._nameIdentity);
        effective._nameBound = true;
        return settle(effective, candidate, identities, sd, flash);
    }

    effective.swap(candidate);
    return Complete;
}

SettingsTransaction::Result SettingsTransaction::applyScalars(UserConfig& effective, UserScalars scalars,
        IdentityManager& identities, SDStore& sd, FlashStore& flash) {
    handheld::assertDeviceOwner();
    handheld::storage::StorageLease lease;
    if (!lease.held()) return Busy;
    if (effective._recoveryRequired) return Recovery;
    if (effective._namePending) return Pending;
    if (!scalars.propagation.valid()) return {State::Invalid, "Invalid propagation settings"};
    const int index = identities.activeIndex();
    if (!identities.validateSlot(index)) return Recovery;
    const auto& slot = identities.identities()[index];
    const String& name = effective.settings().displayName;
    scalars.nameComplete = scalars.nameComplete || slot.nameComplete || !name.isEmpty();

    if (!matches(effective, slot.hash) || !sameBytes(name, slot.displayName) ||
        scalars.nameComplete != slot.nameComplete) {
        UserConfig candidate;
        if (!candidate.tryAssign(effective)) return NoMemory;
        static_cast<UserScalars&>(candidate.settings()) = scalars;
        return apply(effective, candidate, identities, sd, flash);
    }
    UserConfig::sanitizeScalars(scalars);
    size_t length = 0;
    const auto prepared = effective.measureJson(true, PersistedLimit, scalars, length);
    if (prepared == UserConfig::SaveResult::NoMemory) {
        UserConfig::saveMemoryFailure("prepare", length);
        return NoMemory;
    }
    if (prepared != UserConfig::SaveResult::Complete)
        return {State::Invalid, "Settings exceed saved record capacity"};
    const auto saved = effective.savePrepared(flash, length, scalars);
    if (saved == UserConfig::SaveResult::NoMemory) return NoMemory;
    if (saved != UserConfig::SaveResult::Complete)
        return {State::Invalid, "Save failed; settings unchanged"};
    static_cast<UserScalars&>(effective._settings) = scalars;
    return Complete;
}

SettingsTransaction::Result SettingsTransaction::settle(UserConfig& effective, UserConfig& candidate,
        IdentityManager& identities, SDStore&, FlashStore& flash) {
    const int index = identities.activeIndex();
    if (!identities.validateSlot(index) || !matches(candidate, identities.identities()[index].hash)) return Recovery;
    const auto& slot = identities.identities()[index];
    if ((slot.displayName != candidate.settings().displayName || slot.nameComplete != candidate.settings().nameComplete) &&
        !identities.setDisplayName(index, candidate.settings().displayName, candidate.settings().nameComplete)) return Pending;
    candidate._namePending = false;
    if (!candidate.saveRequired(flash)) { candidate._namePending = true; return Pending; }
    effective.swap(candidate);
    return Complete;
}

SettingsTransaction::Result SettingsTransaction::recover(UserConfig& effective, IdentityManager& identities,
        SDStore& sd, FlashStore& flash) {
    handheld::assertDeviceOwner();
    handheld::storage::StorageLease lease;
    if (!lease.held()) return Busy;
    if (effective._recoveryRequired) return Recovery;
    const int index = identities.activeIndex();
    if (!identities.validateSlot(index)) return Recovery;
    if (effective._namePending) {
        UserConfig candidate;
        if (!candidate.load(flash) || !candidate._namePending ||
            (candidate._source != UserConfig::Source::Flash && candidate._source != UserConfig::Source::FlashBackup)) return Recovery;
        return settle(effective, candidate, identities, sd, flash);
    }
    const auto& slot = identities.identities()[index];
    if (matches(effective, slot.hash) && effective.settings().displayName == slot.displayName &&
        effective.settings().nameComplete == slot.nameComplete && effective._source == UserConfig::Source::Flash) return Complete;

    UserConfig candidate;
    if (!candidate.tryAssign(effective) || !UserConfig::trySetString(candidate.settings().displayName,
            slot.displayName.c_str(), slot.displayName.length())) return NoMemory;
    candidate.settings().nameComplete = slot.nameComplete;
    if (!bind(candidate, slot.hash)) return Recovery;
    candidate._namePending = false;
    UserConfig::sanitizeSettings(candidate._settings);

    if (!candidate.saveRequired(flash)) return {State::Invalid, "Name mirror save failed"};
    effective.swap(candidate);
    return Complete;
}

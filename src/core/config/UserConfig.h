#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <vector>
#include <cstring>
#include <new>
#include <type_traits>
#include <utility>
#include "storage/FlashStore.h"
#include "storage/SDStore.h"
#include "config/Config.h"
#include "config/BoardConfig.h"
#include "config/ConfigMemory.h"
#include "config/PropagationSettings.h"
#include "voice/VoiceTypes.h"

namespace handheld::config { class JsonWriter; }

enum RatWiFiMode : uint8_t { RAT_WIFI_OFF = 0, RAT_WIFI_AP = 1, RAT_WIFI_STA = 2 };

struct WiFiNetwork {
    String ssid;
    String password;
};

constexpr size_t WIFI_STA_MAX_NETWORKS = 3;

inline constexpr int keyboardBacklightChoice(int percent) {
    return percent <= 0 ? 0 : percent <= 5 ? 1 : 2;
}
inline constexpr uint8_t keyboardBacklightPercent(int choice) {
    return choice <= 0 ? 0 : choice == 1 ? 5 : 100;
}
inline constexpr const char* keyboardBacklightLabel(int percent) {
    return percent <= 0 ? "OFF" : percent <= 5 ? "LOW" : "HIGH";
}

constexpr uint8_t BATTERY_DISPLAY_PERCENT = 0;
constexpr uint8_t BATTERY_DISPLAY_BAR = 1;
constexpr uint8_t BATTERY_MODEL_LIPO = 0;
constexpr uint8_t BATTERY_MODEL_LINEAR = 1;
constexpr float BATTERY_CHARGE_THRESHOLD_DEFAULT = 4.0f;
constexpr float BATTERY_FULL_VOLTAGE_DEFAULT = 3.9f;
constexpr float BATTERY_CHARGE_THRESHOLD_MIN = 3.80f;
constexpr float BATTERY_CHARGE_THRESHOLD_MAX = 4.30f;
constexpr float BATTERY_FULL_VOLTAGE_MIN = 3.50f;
constexpr float BATTERY_FULL_VOLTAGE_MAX = 4.20f;

struct TCPEndpoint {
    String host;
    uint16_t port = TCP_DEFAULT_PORT;
    bool autoConnect = true;
};

struct UserScalars {

    uint8_t radioRegion = REGION_AMERICAS;
    uint32_t loraFrequency = LORA_DEFAULT_FREQ;
    uint8_t loraSF = LORA_DEFAULT_SF;
    uint32_t loraBW = LORA_DEFAULT_BW;
    uint8_t loraCR = LORA_DEFAULT_CR;
    int8_t loraTxPower = LORA_DEFAULT_TX_POWER;
    long loraPreamble = LORA_DEFAULT_PREAMBLE;
    bool loraEnabled = true;

    RatWiFiMode wifiMode = BOARD_DEFAULT_WIFI_MODE;
    RatWiFiMode wifiRestoreMode = RAT_WIFI_STA;
    uint8_t wifiSTASelected = 0;

    bool   autoIfaceEnabled  = false;
    uint8_t autoIfaceLimitPeers = BOARD_DEFAULT_AUTOIFACE_MAX_PEERS;

    handheld::propagation::Settings propagation;
    handheld::voice::Settings voice;

    uint16_t screenDimTimeout = 30;
    uint16_t screenOffTimeout = 60;
    uint8_t brightness = BOARD_DEFAULT_BRIGHTNESS;
    bool denseFontMode = false;
    bool themeLight = false;

    uint8_t batteryDisplay = BATTERY_DISPLAY_BAR;
    uint8_t batteryModel = BATTERY_MODEL_LIPO;
    float chargeThresholdV = BATTERY_CHARGE_THRESHOLD_DEFAULT;
    float fullBatteryV = BATTERY_FULL_VOLTAGE_DEFAULT;

    uint8_t keyboardBrightness = 0;
    bool keyboardAutoOn = false;
    bool keyboardAutoOff = false;

    uint8_t trackballSpeed = 3;

    uint8_t touchSensitivity = 3;

    bool bleEnabled = false;

    bool gpsTimeEnabled = true;
    bool gpsLocationEnabled = false;
    uint8_t timezoneIdx = 6;
    bool timezoneSet = false;
    bool use24HourTime = false;

    bool audioEnabled = true;
    uint8_t audioVolume = 80;

    bool nameComplete = false;

    bool sdStorageEnabled = BOARD_DEFAULT_SD_STORAGE;

    uint16_t announceInterval = 30;

    bool devMode = false;
};
static_assert(std::is_trivially_copyable<UserScalars>::value, "Scalar settings must copy without allocation");

struct UserSettings : UserScalars {
    String wifiAPSSID;
    String wifiAPPassword = WIFI_AP_PASSWORD;
    std::vector<WiFiNetwork> wifiSTANetworks;
    String autoIfaceGroupId  = "reticulum";

    std::vector<TCPEndpoint> tcpConnections;
    String displayName;
};

class UserConfig {
public:
    UserConfig() = default;
    UserConfig(const UserConfig&) = delete;
    UserConfig& operator=(const UserConfig&) = delete;
    UserConfig(UserConfig&&) noexcept = default;
    UserConfig& operator=(UserConfig&&) noexcept = default;

    bool tryAssign(const UserConfig& source);
    void swap(UserConfig& other) noexcept;
    static bool trySetString(String& target, const char* bytes, size_t length) {
        if ((!bytes && length) || length > StoredLimit) return false;
        try {
            String prepared;
            if (length && (!handheld::config::Memory::reserveString(prepared, length) ||
                           !prepared.concat(bytes, length))) return false;
            if (prepared.length() != length || (length && std::memcmp(prepared.c_str(), bytes, length)) ||
                !handheld::config::Memory::admits(0)) return false;
            std::swap(target, prepared);
            return true;
        } catch (const std::bad_alloc&) { return false; }
    }

    bool load(FlashStore& flash);
    bool save(FlashStore& flash);

    bool load(SDStore& sd, FlashStore& flash);
    bool save(SDStore& sd, FlashStore& flash);
    bool recoveryRequired() const { return _recoveryRequired; }
    bool settingsPending() const { return _namePending; }
    enum class Source : uint8_t { Absent, Flash, FlashBackup, Nvs, Sd, Unavailable, Invalid };
    Source source() const { return _source; }

    UserSettings& settings() { return _settings; }
    const UserSettings& settings() const { return _settings; }

    String encode() { return serializeToJson(false, SnapshotLimit); }

    size_t snapshotLength() {
        size_t length = 0;
        return prepareJson(false, SnapshotLimit, length) == SaveResult::Complete ? length : 0;
    }
    bool decode(const String& json) { return parseJson(json, false); }
    bool decode(const char* json, size_t length) { return parseJson(json, length, false); }
    static constexpr size_t StoredLimit = 32768;
    static constexpr size_t NvsStringLimit = 4000;
    static constexpr size_t SnapshotLimit = 4096;
    static constexpr size_t JsonAllocationLimit = 2 * StoredLimit;

private:
    friend class SettingsTransaction;
    bool parseJson(const String& json, bool persisted = true, bool* unavailable = nullptr);
    bool parseJson(const char* json, size_t length, bool persisted = true, bool* unavailable = nullptr);
    String serializeToJson(bool persisted = true, size_t limit = StoredLimit, bool* unavailable = nullptr);

    void writeJson(handheld::config::JsonWriter&, bool persisted, const UserScalars& scalars) const;
    enum class SaveResult : uint8_t { Complete, Invalid, NoMemory, StorageError };
    static SaveResult saveMemoryFailure(const char* phase, size_t length);
    SaveResult prepareJson(bool persisted, size_t limit, size_t& length);
    SaveResult measureJson(bool persisted, size_t limit, const UserScalars& scalars, size_t& length) const;
    class JsonSource;
    bool saveRequired(FlashStore& flash);
    SaveResult savePrepared(FlashStore& flash, size_t length) { return savePrepared(flash, length, _settings); }
    SaveResult savePrepared(FlashStore& flash, size_t length, const UserScalars& scalars);
    void copyStateFrom(const UserConfig& source) noexcept;
    uint8_t _nameIdentity[16]{};
    bool _nameBound = false;
    bool _namePending = false;
    Source _source = Source::Absent;
    static void sanitizeScalars(UserScalars& settings);
    static void sanitizeSettings(UserSettings& settings);

    UserSettings _settings;
    bool _recoveryRequired = false;
};

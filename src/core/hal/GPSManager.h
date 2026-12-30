#pragma once

#include <Arduino.h>
#include <atomic>
#include "config/Config.h"

#if HAS_GPS

#include <HardwareSerial.h>
#include <Preferences.h>
#include "hal/NMEAParser.h"
#include "hal/UbxTime.h"
#include "config/BoardConfig.h"

class GPSManager {
public:
    void setPowerControl(bool (*control)(bool)) { _powerControl = control; }
    void begin();
    bool loop(); // true if the UART needs a prompt follow-up
    bool stop();

    bool hasTimeFix() const { return _timeValid; }

    bool hasLocationFix() const { return _locationValid; }
    double latitude() const { return _parser.data().latitude; }
    double longitude() const { return _parser.data().longitude; }
    double altitude() const { return _parser.data().altitude; }
    int satellites() const { return _parser.data().satellites; }
    double hdop() const { return _parser.data().hdop; }
    uint8_t fixQuality() const { return _parser.data().fixQuality; }

    uint32_t charsProcessed() const { return _parser.charsProcessed(); }
    uint32_t sentencesParsed() const { return _parser.sentencesParsed(); }
    uint32_t fixAgeMs() const;
    uint32_t timeSyncCount() const { return _timeSyncCount; }
    bool isRunning() const { return _running; }
    uint32_t baudRate() const { return _running ? BAUD_RATES[_baudAttemptIdx] : 0; }
    bool baudDetected() const { return _baudDetected; }
    void printDiagnostics() const;

    uint32_t ubxAnswers() const { return _ubxAnswers; }
    const handheld::gnss::UbxUtc& ubxLast() const { return _ubx.utc(); }
    void requestUbxTime() { _ubxRequested.store(true); }

    void setPosixTZ(const char* tz);
    void setTimeEnabled(bool enable) {
        if (enable && !_timeEnabled) _lastTimeSyncMs = millis() - TIME_SYNC_INTERVAL_MS;
        _timeEnabled = enable;
        if (!enable) _timeValid = false;
    }
    void setLocationEnabled(bool enable) {
        _parser.setParseLocation(enable);
        if (!enable) { _locationValid = false; _parser.data().locationValid = false; }
    }

private:
    bool syncSystemTime();
    bool setClock(int year, int month, int day, int hour, int minute, int second, bool trusted, const char* source);
    void pollUbxTime();
    void onUbxTime();
    uint32_t _ubxAnswers = 0;
    std::atomic<bool> _ubxRequested{false};
    handheld::gnss::UbxReader _ubx;
    unsigned long _lastUbxPollMs = 0;
    static constexpr unsigned long UBX_POLL_INTERVAL_MS = 5000;
    void restoreTimeFromNVS();
    void persistToNVS();

    bool (*_powerControl)(bool) = nullptr;
    NMEAParser _parser;
    HardwareSerial _serial{2};
    bool _running = false;
    bool _timeEnabled = true;
    bool _nvsRestored = false;
    bool _timeValid = false;
    bool _locationValid = false;
    unsigned long _lastTimeSyncMs = 0;
    unsigned long _lastFixMs = 0;
    // Values confirmed by Preferences in this receiver session only.
    int64_t _savedEpoch = 0;
    int32_t _savedFix[3]{};
    uint8_t _savedMask = 0;
    uint32_t _timeSyncCount = 0;
    char _posixTZ[48] = "EST5EDT,M3.2.0,M11.1.0";

    bool _baudDetected = false;

    bool _hadLocationFix = false;
    int _baudAttemptIdx = 0;
    unsigned long _baudAttemptStart = 0;
    static constexpr uint32_t BAUD_RATES[] = {38400, 115200, 9600};
    static constexpr int BAUD_RATE_COUNT = 3;
    static constexpr unsigned long BAUD_DETECT_TIMEOUT_MS = 3000;

    static constexpr unsigned long TIME_SYNC_INTERVAL_MS = 60000;
    static constexpr unsigned long FIX_TIMEOUT_MS = 10000;

    static constexpr const char* NVS_NAMESPACE = "jacce_gps";
};

#endif

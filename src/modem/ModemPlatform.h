#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace jacce::modem {

class ModemTransport {
public:
    virtual ~ModemTransport() = default;

    virtual void write(const uint8_t* data, size_t len) = 0;

    virtual void setDtr(bool high) = 0;

    virtual bool enterMux() { return false; }
    virtual bool retainedMux() const { return false; }

    // Include every non-NUL receive burst, even outside the decoded AT
    // channel. Only detach a proven lost transport once all writers stop.
    virtual uint32_t muxRxEpoch() const { return 0; }
    virtual bool leaveMuxAfterLoss() { return false; }
};

class ModemClock {
public:
    virtual ~ModemClock() = default;
    virtual uint32_t nowMs() = 0;
};

class ModemBoard {
public:
    virtual ~ModemBoard() = default;
    virtual void setPowerRail(bool on) = 0;
    virtual void setPowerKey(bool pressed) = 0;

    virtual void setCallAudio(bool on) = 0;
    // MAX only. A passive veto is separate from the bounded weak-bias
    // measurement. Unknown or unsupported never advances a restart.
    virtual bool maySenseModem() const { return false; }
    virtual bool modemInputsReleased() const { return false; }
};

struct StoredSms {
    std::string sender;
    bool sender_alnum = false;
    std::string text;
    int64_t sent_utc = 0;
    int16_t tz_quarters = 0;
    uint8_t parts_total = 1;
    uint8_t parts_present = 1;
    bool incomplete = false;
    bool binary = false;
    bool undecodable = false;
    bool flash = false;
    std::string data;
    std::string raw_pdu_hex;
    uint64_t dedup_key = 0;
};

class SmsStore {
public:
    virtual ~SmsStore() = default;
    virtual bool store(const StoredSms& sms) = 0;
    // A verified local copy can coexist with the original on the SIM.
    virtual bool releaseStoredSlots() const { return true; }
};

struct SimDigest {
    uint8_t bytes[32] = {};
};
class SimIdentityStore {
public:
    virtual ~SimIdentityStore() = default;
    virtual bool load(SimDigest& out) = 0;
    virtual bool save(const SimDigest& d) = 0;
    // Independent of the owner's acknowledgement of SIM changes.
    virtual bool loadPdpOwner(SimDigest&) { return false; }
    virtual bool savePdpOwner(const SimDigest&) { return false; }
    // Permission to keep an existing IPv4 PDP for one SIM, never to force it.
    virtual bool loadPppPreference(SimDigest&) { return false; }
    virtual bool savePppPreference(const SimDigest&) { return false; }
};

class ModemLogger {
public:
    virtual ~ModemLogger() = default;
    virtual void log(const char* tag, const char* message) = 0;
};

}

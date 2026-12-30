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
    // A passive veto is separate from the bounded weak-bias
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
// No raw SIM identifiers. Empty APN and -1 denote fields not observed in
// this sample. The family is meaningful only together with a nonempty APN.
struct NetworkProfile {
    SimDigest owner{};
    std::string apn;
    bool ipv4=false;
    int8_t ims=-1, mode=-1;
    // Not sampled, automatic (an empty PLMN), or a confirmed manual choice.
    bool operator_set=false;
    std::string operator_plmn;
    int8_t operator_act=-1;
};
enum class ProfileState : uint8_t { None, Waiting, Applying, Applied, Failed, Unavailable, Incomplete, Mismatch };
enum class SnapshotState : uint8_t { Ready, NoSim, Busy, Failed, Locked };
enum class GsmTrial : uint8_t { None, Owned, Other, Error, DcsOwned };

class SimIdentityStore {
public:
    virtual ~SimIdentityStore() = default;
    virtual bool load(SimDigest& out) = 0;
    virtual bool save(const SimDigest& d) = 0;
    // Separate from portable preferences. Only the SIM that started the
    // temporary change may acknowledge the return to automatic selection.
    virtual GsmTrial gsmTrial(const SimDigest&) { return GsmTrial::None; }
    virtual bool setGsmTrial(const SimDigest&,bool) { return false; }
    virtual bool setDcsTrial(const SimDigest&,bool) { return false; }
    virtual std::string savedGsm(const SimDigest&) { return {}; }
    // Independent of the owner's acknowledgement of SIM changes.
    virtual bool loadPdpOwner(SimDigest&) { return false; }
    virtual bool savePdpOwner(const SimDigest&) { return false; }
    // Permission to keep an existing IPv4 PDP for one SIM, never to force it.
    virtual bool loadPppPreference(SimDigest&) { return false; }
    virtual bool savePppPreference(const SimDigest&) { return false; }
    // Called on the modem task only. The caller supplies the current SIM
    // digest and independently verifies the owner of the returned profile.
    virtual ProfileState pendingProfile(NetworkProfile&) { return ProfileState::None; }
    virtual bool canRecordProfile(const SimDigest&) { return true; }
    virtual void profileState(ProfileState) {}
    // Bits 0, 1, 2, 3 track unverified PDP, IMS switch, CNMP and COPS.
    virtual void profileIncomplete(const SimDigest&,uint8_t) { profileState(ProfileState::Incomplete); }
    virtual void observeProfile(const NetworkProfile&) {}
    // Only an explicit user command, followed by verified readback, may
    // supersede a failed import. Diagnostics and PPP repair never do so.
    virtual void chosenProfile(const NetworkProfile& value) { observeProfile(value); }
    // Exactly one result per accepted request. Volume is a UI step 0..5,
    // or 255 when unsupported. Only Ready contains a SIM-bound profile.
    virtual void backupSnapshot(SnapshotState,const NetworkProfile&,uint8_t) {}
};

class ModemLogger {
public:
    virtual ~ModemLogger() = default;
    virtual void log(const char* tag, const char* message) = 0;
};

}

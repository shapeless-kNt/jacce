#pragma once

#include <cstdint>
#include <string>

namespace jacce::modem {

enum class ModemState : uint8_t {
    Off,
    Booting,
    Registering,
    Idle,
    Incoming,
    Outgoing,
    Active,
    NoSim,
    Error,

};

enum class ErrorReason : uint8_t {
    None,
    BootTimeout,
    SimPinRequired,
    SimPukRequired,
    SimFailure,
    InitFailed,
    Unresponsive,
};

enum class CallPhase : uint8_t { Incoming, Dialing, Alerting, Active, Held, Ended };

enum class CallEndReason : uint8_t {
    None,
    LocalHangup,
    Rejected,
    Remote,
    Busy,
    NoAnswer,
    Missed,
    Failed,
};

enum class TimeSource : uint8_t { Cclk, Ctzv };

enum class Warning : uint8_t {
    None,
    SmsStorageMismatch,
    SmsDeleteFailed,
    SmsReadFailed,
    SmsUndecodable,
    SimIdentityUnavailable,
    QueueFull,
    VolumeUnsupported,
    ClockImplausible,
    CommandTimeout,
    RiStorm,
    CbmUndecodable,
    CmuxRefused,
    DialRefused,
    CallError,
    HangupFailed,
    DtmfFailed,
    MuteFailed,
    MuteApplied,
    VolumeApplied,
    VolumeReadUnavailable,

};

struct ModemEvent {
    enum class Type : uint8_t {
        State,
        ModemInfo,
        Registration,
        VoiceService,
        Diagnostics,
        Signal,
        Operator,
        NetworkTime,
        SimService,
        SimChecked,
        SmsReceived,

        SmsStoreFailed,
        SmsSent,
        SmsSendFailed,
        Call,
        Warning,
        CellBroadcast,

        CellBroadcastConfig,
    };
    Type type = Type::State;
    ModemState state = ModemState::Off;
    ErrorReason error = ErrorReason::None;
    CallPhase call_phase = CallPhase::Ended;
    CallEndReason end_reason = CallEndReason::None;
    TimeSource time_source = TimeSource::Cclk;
    Warning warning = Warning::None;
    bool registered = false;
    bool roaming = false;
    bool sender_alnum = false;
    bool flag = false;
    bool sim_first_seen = false;
    bool sim_changed = false;
    int32_t value = 0;
    int32_t value2 = 0;
    uint32_t id = 0;
    bool sms_durable = true;
    uint64_t sms_dedup_key = 0;
    int64_t utc = 0;
    int16_t tz_quarters = 0;
    std::string number;
    std::string text;

    uint16_t cb_message_id = 0;
    uint16_t cb_serial = 0;
    uint8_t cb_dcs = 0;
    uint8_t cb_pages_present = 0;
    uint8_t cb_pages_total = 0;
    bool cb_binary = false;
    bool cb_public_warning = false;
    uint8_t cb_warning_class = 0;
    bool cb_additional_language = false;
    std::string language;
};

class ModemEventSink {
public:
    virtual ~ModemEventSink() = default;
    virtual void onModemEvent(const ModemEvent& e) = 0;
};

const char* stateName(ModemState s);

}

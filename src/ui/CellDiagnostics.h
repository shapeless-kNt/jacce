#pragma once

#include "Model.h"

namespace jacce::ui::cellular {

// Translate the cause reported by the radio or host. A malformed
// COPS reply is different from a valid reply interrupted by another event.
inline const char* scanFailure(const std::string& reason) {
    if (reason=="Invalid operator list" || reason=="Incomplete response")
        return TR("Incomplete network list. Scan again.");
    if (reason=="Network restore failed")
        return TR("Reconnection failed. Check coverage or choose Automatic.");
    if (reason=="Network status unknown" || reason=="Detach failed")
        return TR("Could not start scanning. Check SIM and registration.");
    if (reason=="Timeout" || reason=="LOCAL / modem timeout")
        return TR("Network search timed out. Wait for the modem before retrying.");
    if (reason=="XL9555 EN/KEY unconfirmed")
        return TR("Could not verify modem power controls.");
    if (reason=="Voltage alarm")
        return TR("Modem voltage alert. Check battery and power.");
    if (reason=="Incoming call" || reason=="Emergency call")
        return TR("Call interrupted the scan. Retry after the call.");
    if (reason=="SIM removed" || reason=="LOCAL / SIM changed")
        return TR("SIM changed. Wait for registration before scanning.");
    if (reason=="Modem powered down" || reason=="Power off requested")
        return TR("The modem powered down during the scan.");
    if (reason=="Modem restarted" || reason=="UART lost" || reason=="LOCAL / modem unavailable")
        return TR("Modem link lost. Wait for reconnection.");
    if (reason=="LOCAL / radio busy" || reason=="LOCAL / request refused")
        return TR("Finish calls and modem operations, then retry.");
    if (reason=="Operator scan failed") return TR("The modem could not complete the network search.");
    return TR("Network search interrupted.");
}

// Keep observation, configuration and service availability separate. In
// particular, the IMS switch is not a registration or a voice indication.
inline const char* observed(int value) {
    switch (value) {
        case -2: return TR("Not supported");
        case 0: return TR("No");
        case 1: return TR("Yes");
        default: return TR("Unknown");
    }
}

inline const char* simState(const model::Status& st) {
    using M = model::ModemState;
    if (st.sim_lock == 1) return TR("SIM PIN required");
    if (st.sim_lock == 2) return TR("SIM PUK required");
    if (st.sim_lock == 3) return TR("SIM error");
    switch (st.modem) {
        case M::Idle:
        case M::Registering: return TR("SIM ready");
        case M::NoSim: return TR("No SIM");
        case M::Off: return TR("Unavailable");
        default: return TR("Unknown");
    }
}

// nullptr means measurements can be shown. A missing command or empty
// response on an otherwise healthy modem is not a negative observation.
inline const char* unavailable(const model::Status& st) {
    using M = model::ModemState;
    if (st.sim_lock || st.modem == M::Off || st.modem == M::NoSim) return TR("Unavailable");
    if (st.modem == M::Error) return TR("Error");
    if (st.modem == M::Booting) return TR("Unknown");
    return nullptr;
}

inline const char* networkRegistration(int stat) {
    switch (stat) {
        case 0: return TR("No");
        case 1: return TR("Yes");
        case 2: return TR("Registering");
        case 3: return TR("Denied");
        case 5: return TR("Roaming");
        case 6:
        case 7: return TR("SMS only");
        case 8: return TR("Emergency only");
        case 9:
        case 10: return TR("CSFB not preferred");
        default: return TR("Unknown");
    }
}

inline bool gsmFamily(const model::Status& st) {
    return st.radio_tech == "GSM" || st.radio_tech == "GPRS" || st.radio_tech == "EDGE";
}

inline const char* gsmFallback(const model::Status& st) {
    if (auto* why = unavailable(st)) return why;
    if (st.radio_mode.find(" / LTE only / ") != std::string::npos) return TR("No");
    if (gsmFamily(st) || st.radio_mode.find(" / GSM only / ") != std::string::npos)
        return TR("Unavailable");
    // CREG may be backed by SGs while on LTE. Neither CREG=1, CEREG=1
    // nor automatic selection proves a successful switch to GSM.
    return TR("Unknown");
}

inline const char* dataLink(model::DataLink state) {
    switch (state) {
        case model::DataLink::Up: return TR("Connected");
        case model::DataLink::Starting: return TR("Connecting");
        case model::DataLink::Failed: return TR("Error");
        case model::DataLink::Down: return TR("Disconnected");
    }
    return TR("Unknown");
}

inline const char* smsSending(const model::Status& st) {
    if (auto* why = unavailable(st)) return why;
    // The existing modem summary contains the validated CSMS MO flag.
    // It describes the selected service, independently of delivery or IMS.
    if (st.sim_services.find(" MO=0 ") != std::string::npos) return TR("No");
    if (st.sim_services.find(" MO=1 ") != std::string::npos) return TR("Yes");
    return TR("Unknown");
}

inline std::string signalStrength(const model::Status& st) {
    if (auto* why = unavailable(st)) return why;
    if (st.rsrp != -999 && st.radio_tech == "LTE") return std::to_string(st.rsrp) + " dBm";
    if (st.csq >= 0 && st.csq <= 31) return "CSQ " + std::to_string(st.csq) + "/31";
    if (st.signal_bars >= 0 && st.signal_bars <= 4) return std::to_string(st.signal_bars) + "/4";
    return TR("Unknown");
}

inline std::string signalQuality(const model::Status& st) {
    if (auto* why = unavailable(st)) return why;
    if (gsmFamily(st)) return TR("Unavailable");
    if (st.rsrq_x2 == -999 || st.radio_tech != "LTE") return TR("Unknown");
    const int v = st.rsrq_x2 < 0 ? -st.rsrq_x2 : st.rsrq_x2;
    return (st.rsrq_x2 < 0 ? "-" : "") + std::to_string(v / 2) +
           (v % 2 ? (i18n::current() == i18n::Language::English ? ".5" : ",5") : "") + " dB";
}

}  // namespace jacce::ui::cellular

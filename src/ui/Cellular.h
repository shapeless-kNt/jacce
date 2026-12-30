#pragma once

#include "../modem/ModemEvents.h"
#include "../modem/PdpContext.h"
#include "CellDiagnostics.h"
#include "Model.h"
#include "Text.h"

namespace jacce::ui::cellular {

// CNMP preferences. GPRS and EDGE are negotiated on a GSM cell.
inline constexpr int technologies[] = {2,38,13};

inline bool circuitRegistered(int state) {
    return state==1 || state==5 || state==9 || state==10;
}

inline bool epsRegistered(int state) {
    return state==1 || state==5 || state==6 || state==7;
}

inline bool serving(const model::Status& st) {
    // Access reports and registration arrive independently. During a
    // handover keep the early report but suppress contradictory badges.
    if (!st.onNetwork() || st.registration!=1 || st.radio_tech.empty()) return false;
    if (gsmFamily(st) || st.radio_tech=="2G")
        return circuitRegistered(st.creg) && !epsRegistered(st.cereg);
    if (st.radio_tech=="LTE" || st.radio_tech=="4G") return epsRegistered(st.cereg);
    return true;
}

inline int technology(const model::Status& st) {
    // The compact diagnostic format is "<serving> / <CNMP> / <voltage>".
    if (st.radio_selection>0) return st.radio_selection;
    if (st.radio_mode.find(" / LTE only / ")!=std::string::npos) return 38;
    if (st.radio_mode.find(" / GSM only / ")!=std::string::npos) return 13;
    return st.radio_mode.find(" / AUTO / ")!=std::string::npos ? 2 : -1;
}

inline bool offerRecovery(const model::Status& st) {
    using M = model::ModemState;
    return st.radio_unresponsive && !st.sim_lock && !st.modem_voltage_alarm &&
           (st.modem==M::Error || st.modem==M::Booting || st.modem==M::Registering);
}

inline const char* gsmWarning() {
    return TR("On 2G the modem may shut down or stop responding. If so, the phone will try to switch back to Automatic.");
}

inline const char* technologyLabel(int code) {
    switch (code) {
        case 2: return TR("Automatic");
        case 38: return TR("4G LTE only");
        case 13: return TR("2G GSM only");
        default: return TR("Unknown");
    }
}

inline const char* serviceLabel(model::LteMode mode) {
    switch (mode) {
        case model::LteMode::Voice: return TR("Voice and SMS");
        case model::LteMode::Data: return TR("Data only");
        case model::LteMode::Both: return TR("Voice, SMS and data");
        default: return TR("Modem off");
    }
}

inline model::ModemState uiState(modem::ModemState s) {
    switch (s) {
        case modem::ModemState::Off: return model::ModemState::Off;
        case modem::ModemState::Booting: return model::ModemState::Booting;
        case modem::ModemState::Registering: return model::ModemState::Registering;
        case modem::ModemState::NoSim: return model::ModemState::NoSim;
        case modem::ModemState::Error: return model::ModemState::Error;
        // Call phase does not imply a registration change. Registration
        // notifications remain authoritative during voice calls.
        case modem::ModemState::Incoming:
        case modem::ModemState::Outgoing:
        case modem::ModemState::Active:
        case modem::ModemState::Idle: return model::ModemState::Idle;
    }
    return model::ModemState::Error;
}

inline int8_t bars(int32_t csq) {
    if (csq < 0 || csq > 31) return -1;
    return csq < 2 ? 0 : csq < 10 ? 1 : csq < 15 ? 2 : csq < 20 ? 3 : 4;
}

inline void clearServingCell(model::Status& st, bool keepTechnology=false) {
    if (!keepTechnology) st.radio_tech.clear();
    st.lte_band = st.csq = st.signal_bars = st.volte_available = -1;
    st.rsrp = st.rsrq_x2 = -999;
}

inline std::string smsFailure(const modem::ModemEvent& e) {
    std::string result;
    if (e.value >= 0) result = "CMS " + std::to_string(e.value);
    else if (e.value == -5 && e.value2 >= 0) result = "CME " + std::to_string(e.value2);
    else if (e.value == -2) result = TR("No SMS prompt");
    else if (e.value == -3) result = TR("No SMS confirmation");
    else if (e.value == -4) result = TR("SMS interrupted");
    else result = TR("SMS not sent");
    const auto detail = text::modemDetail(e.text);
    if (!detail.empty()) {
        // Keep a numeric cause even if a particular modem returned only a
        // stage string. Never borrow the error from a different SMS.
        if ((e.value >= 0 || e.value == -5) && detail.find(result) == std::string::npos)
            result += " · " + detail;
        else result = detail;
    }
    if (e.flag) result += std::string(" · ") + TR("Check before resending.");
    return result;
}

inline void state(model::Status& st, const modem::ModemEvent& e) {
    using M = model::ModemState;
    using R = modem::ErrorReason;
    st.modem = uiState(e.state);
    // Retain the recovery choice through repeated startup attempts. A
    // successful registration or a deliberate power cycle ends this episode.
    if (st.modem==M::Error) {
        st.radio_unresponsive=e.error==R::Unresponsive || e.error==R::BootTimeout;
        st.radio_mode.clear();
        st.radio_selection=-1;
    } else if (st.modem!=M::Booting && st.modem!=M::Registering) st.radio_unresponsive=false;
    if (e.state == modem::ModemState::Idle) st.registration = 1;
    else if (st.modem != M::Idle) st.registration = 0;
    st.sim_lock = e.error == R::SimPinRequired ? 1 : e.error == R::SimPukRequired ? 2 : e.error == R::SimFailure ? 3 : 0;
    if (st.modem == M::Error) {
        switch (e.error) {
            case R::BootTimeout: st.last_error = TR("Modem startup timed out"); break;
            case R::InitFailed: st.last_error = TR("Modem setup failed"); break;
            case R::Unresponsive: st.last_error = TR("Modem not responding"); break;
            case R::SimFailure: st.last_error = TR("SIM error"); break;
            default: break;
        }
        clearServingCell(st);
    }
    if (st.modem == M::Off || st.modem == M::NoSim || st.modem == M::Booting) {
        // A CFUN cycle returns to CPIN without polling the modem model again.
        // State events retain their flag even when diagnostics are coalesced.
        const bool radioRestart = st.modem == M::Booting && (e.flag || st.radio_ims == "RESTART");
        st.sim_busy = radioRestart && st.apn_request == model::Status::ApnRequest::Requested;
        st.ussd_busy = false;
        st.sim_pin_left = st.sim_puk_left = st.ussd_mode = -1;
        st.sim_result = 0;
        st.creg = st.cereg = st.ims_registered = st.ims_switch = st.smsc = -1;
        st.ims_voice = st.ims_sms = -1;
        clearServingCell(st);
        st.ims_supported = -1;
        if (st.modem != M::Booting) {
            st.call_volte = -1;
            st.last_call_csfb = false;
        }
        if (st.modem==M::Booting && !radioRestart) {
            st.modem_voltage_alarm=false;
            // Do not offer networks discovered with a previous SIM/session.
            if (st.tool_id==12 && !st.tool_busy) {
                st.tool_id=0;
                st.tool_ok=false;
                st.scan_rejoin_failed=false;
                st.tool_text.clear();
            }
        }
        if (!radioRestart) st.internet_apn.clear();
        st.ims_request = model::Status::ImsRequest::Idle;
        st.voice_diag.clear();
        if (radioRestart) {
            st.radio_ims = "RESTART";
        } else {
            st.ims_profile.clear();
            st.pdp1.clear();
            st.radio_ims.clear();
            st.apn_error.clear();
            st.apn_request = model::Status::ApnRequest::Idle;
        }
        // Keep the last call failure visible across a spontaneous modem reboot.
        if (st.modem != M::Booting) st.eps_loss.clear();
        st.plmn.clear();
        st.sim_provider.clear();
        st.ussd_text.clear();
        st.operator_name.clear();
        st.rat.clear();
        st.radio_mode.clear();
        st.radio_selection=-1;
        st.sim_services.clear();
        st.auto_network = model::Status::AutoNetwork::Idle;
        st.auto_network_error.clear();
        if (st.modem != M::NoSim && !radioRestart) {
            st.baseband.clear();
            st.modem_model.clear();
        }
    }
    if (st.modem != M::Idle) st.signal_bars = -1;
}

inline void registration(model::Status& st, const modem::ModemEvent& e) {
    if (!e.registered && st.registration == 1) {
        auto code = [](int v) { return v < 0 ? std::string("?") : std::to_string(v); };
        st.last_detach = code(e.value) + " / " + code(e.value2);
    }
    // At LTE fallback, the packet indication can precede EPS detach in
    // the same event batch. Subsequent queries may report only generic
    // GSM. Keep the specific bearer while discarding all LTE measurements.
    const bool oldEps=epsRegistered(st.cereg);
    const bool newEps=epsRegistered(e.value2);
    const bool cs=circuitRegistered(e.value);
    if (!e.registered || (oldEps && st.cereg!=e.value2) ||
        (!oldEps && newEps && gsmFamily(st))) {
        clearServingCell(st,e.registered && cs && !newEps && gsmFamily(st));
        st.ims_registered = st.ims_voice = st.ims_sms = -1;
    }
    st.registration = e.registered;
    st.creg = e.value;
    st.cereg = e.value2;
    st.rat = (e.value2 == 1 || e.value2 == 5) ? "4G" :
             (e.value2 == 6 || e.value2 == 7) ? "4G SMS" :
             (e.value == 6 || e.value == 7) ? "SMS" : e.registered ? "CS" : "";
    if (!e.registered) {
        st.signal_bars = -1;
        if (st.radio_ims == "IMS YES" || st.radio_ims == "IMS NO") st.radio_ims.clear();
        st.voice_diag.clear();
        st.plmn.clear();
        st.operator_name.clear();
    }
}

inline bool searching(const model::Status& st) {
    using M = model::ModemState;
    if (st.modem == M::Booting) return true;
    if (st.modem != M::Registering && st.modem != M::Idle) return false;
    if (st.onNetwork()) return false;
    // Code 2 is an explicit scan. Zero, denied and unknown service stay still.
    return st.creg == 2 || st.cereg == 2 ||
           (st.modem == M::Registering && st.creg < 0 && st.cereg < 0);
}

// First glyph in the five-level run for each observed access technology.
// The card indicator occupies U+E169, immediately before the EDGE run.
inline unsigned radioBadge(const std::string& rat) {
    if (rat == "LTE" || rat == "4G") return 0xe15f;
    if (rat == "GSM" || rat == "2G") return 0xe155;
    if (rat == "GPRS") return 0xe150;
    if (rat == "EDGE") return 0xe16a;
    if (rat == "3G" || rat == "UMTS" || rat == "WCDMA" || rat == "HSPA") return 0xe15a;
    if (rat == "NR" || rat == "NR5G" || rat == "5G") return 0xe164;
    return 0;
}

inline int measuredBars(const model::Status& st) {
    // LTE reference signal power is more informative than wide-band RSSI.
    // These are display thresholds in dBm, independent of registration.
    const int dbm = st.rsrp;
    if (st.radio_tech == "LTE" && epsRegistered(st.cereg) && dbm >= -140 && dbm <= -43)
        return dbm >= -90 ? 4 : dbm >= -100 ? 3 : dbm >= -110 ? 2 : 1;
    return st.signal_bars >= 1 && st.signal_bars <= 4 ? st.signal_bars : 0;
}

inline unsigned servingBadge(const model::Status& st) {
    return serving(st) ? radioBadge(st.radio_tech) : 0;
}

inline unsigned signalIcon(const model::Status& st, bool blinkOff = false) {
    if (st.modem == model::ModemState::Off) return 0xe121;
    if (searching(st)) return blinkOff ? 0xe135 : 0xe134;
    if (!st.onNetwork()) return 0xe134;
    const int n = measuredBars(st);
    // Registration and preferred mode alone cannot identify the serving RAT.
    const unsigned badge=servingBadge(st);
    if (badge) return badge + n;
    return n == 4 ? 0xe120 : n == 0 ? 0xe134 : 0xe130 + n;
}

inline void diagnostics(model::Status& st, const modem::ModemEvent& e) {
    const auto detail = text::modemDetail(e.text);
    switch (e.id) {
        case 0:
            st.modem_event=detail;
            if (e.text.compare(0,5,"VBAT ")==0) st.modem_voltage_alarm=true;
            break;
        case 1: st.sms_stage = detail; break;
        case 2: st.call_stage = detail; break;
        case 3: st.transport = detail; break;
        case 4: st.radio_mode = detail; break;
        case 5: st.sim_services = detail; break;
        // Only these two typed fields may carry long digit strings. The
        // general-purpose redactor would hide six-digit PLMNs and dates.
        case 6: st.ims_profile = text::sanitizeUntrusted(e.text, 64); break;
        case 7: st.plmn = modem::simDigits(e.text, 5, 6) ? e.text : "?"; break;
        case 8: st.sms_path = detail; break;
        case 9: st.tx_power = detail; break;
        case 10: st.voice_diag = detail; break;
        case 11: st.eps_loss = detail; break;
        case 12:
            st.pdp1 = detail;
            if (detail == "CHECKING" && st.apn_request != model::Status::ApnRequest::Requested) {
                st.apn_request = model::Status::ApnRequest::Idle;
                st.apn_error.clear();
            }
            break;
        case 13: st.radio_ims = detail; break;
        case 14:
            if (detail.empty() || (!st.radio_tech.empty() && st.radio_tech != detail)) {
                st.csq = st.signal_bars = -1;
                st.rsrp = st.rsrq_x2 = -999;
            }
            st.radio_tech = detail;
            st.lte_band = detail == "LTE" && e.value > 0 && e.value <= 256 ? e.value : -1;
            if (detail != "LTE") st.rsrp = st.rsrq_x2 = -999;
            break;
        case 15:
            // Only a validated public Internet APN. Never display raw PDP
            // output, service contexts, credentials or long digit strings.
            st.internet_apn = detail == e.text && modem::apn::internet(detail) ? detail : "";
            break;
        case 16:
            st.ims_supported = e.value >= -2 && e.value <= 1 ? e.value : -1;
            st.volte_available = e.value2 >= -2 && e.value2 <= 1 ? e.value2 : -1;
            break;
        case 17:
            if (!detail.empty() && detail != "?") st.last_error = st.reg_error = detail;
            break;
        case 18:
            st.rsrp = e.value >= -160 && e.value <= -20 ? e.value : -999;
            st.rsrq_x2 = e.value2 >= -80 && e.value2 <= 40 ? e.value2 : -999;
            break;
        case 19:
            // 2 = LTE and IMS observed during a call. This is not a
            // confirmation of the media bearer; observed(2) stays unknown.
            st.call_volte = e.value >= 0 && e.value <= 2 ? e.value : -1;
            st.last_call_csfb = e.value == 0 && e.value2 == 1;
            break;
    }
}

}  // namespace jacce::ui::cellular

#pragma once
#include "ModemCore.h"

namespace jacce::modem {
// Regression scenarios run synchronously on the simulated modem owner.
struct ModemRegression {
    Modem& m;

    bool trialGsm(bool manual=false) {
        m.now_=m.d_.clock.nowMs();
        return m.state_==ModemState::Idle && m.registered_ && m.creg_==1 && m.cereg_==1 &&
            m.a7682e_ && m.qualifiedAudio_ && m.radio_tech_=="LTE" && !m.powering_off_ && !m.recovery_mode_ &&
            !m.pdp_.busy && !m.queued(Modem::Cmd::Tool) && !m.queued(Modem::Cmd::RadioMode) &&
            m.radio_mode_=="AUTO" && m.trial_==GsmTrial::None &&
            m.startTool(SimAction::RadioMode,manual ? "2" : "13",{},true,manual);
    }
    void cancelTrialGsm() {
        if (m.pdp_.startingTrial()) m.pdpInterrupt();
    }
    uint32_t trialGsmFlags() const {
        if (!(m.trial_flags_&Modem::PacketHome)) return m.trial_flags_;
        const auto now=m.d_.clock.nowMs();
        return m.packetSampleReady() && uint32_t(now-m.packet_sample_.last_ok)<Modem::PacketSample::valid &&
            int32_t(now-m.packet_sample_.end)<0 ? m.trial_flags_ : m.trial_flags_&~Modem::PacketHome;
    }
    int trialCme() const { return m.trial_cme_; }
    uint32_t radioTimeouts() const { return m.radio_timeouts_; }
};
}

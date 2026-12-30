#pragma once

#include <cstdint>

namespace jacce::fw {

// CLVL and COUTGAIN ranges vary across modems. Persist the UI step only.
// Existing installations may have their only saved level in the modem.
class CallVolume {
public:
    static constexpr uint8_t unset = 0xff;

    template<class Preferences>
    void load(Preferences& p) {
        if (dirty_) return;
        const uint8_t saved = p.getUChar("call_vol", unset);
        preferred_ = saved <= 5 ? saved : unset;
        // An unreadable key is not a blank installation.
        mayLearn_ = !hasPreference() && !p.isKey("call_vol");
    }

    bool hasPreference() const { return preferred_ != unset; }

    // Only the dedicated, successful read from an idle modem can supply
    // a missing level. A target modem may still report its factory value
    // until the first normal call following a restore.
    bool observedIdle(int32_t step) {
        if (step < 0 || step > 5 || !mayLearn_ || hasPreference() || !initial_) return false;
        preferred_ = uint8_t(step);
        dirty_ = true;
        return true;
    }

    void requested(uint8_t step) {
        if (step > 5) return;
        initial_ = false;
        requested_ |= uint8_t(1u << step);
    }

    void rejected(int32_t step) {
        if (step >= 0 && step <= 5) requested_ &= uint8_t(~(1u << step));
    }

    // The modem advertised a valid write scale but explicitly rejected
    // reading the current level. A stored choice may still be applied once.
    uint8_t unreported(bool active) {
        if (!active || !initial_) return unset;
        initial_ = false;
        return preferred_;
    }

    // Both the initial read and a successful change generate VolumeApplied.
    // Never override a user request, even one made while the call was ringing.
    uint8_t reported(uint8_t step, bool active) {
        if (step > 5) return unset;
        if (requested_ & (1u << step)) {
            rejected(step);
            mayLearn_ = false;
            if (preferred_ != step) {
                preferred_ = step;
                dirty_ = true;
            }
        } else if (active && initial_) {
            initial_ = false;
            if (step != preferred_) return preferred_;
        }
        return unset;
    }

    void endCall() {
        initial_ = true;
        requested_ = 0;
    }

    bool dirty() const { return dirty_; }

    template<class Preferences>
    bool sync(Preferences& p) {
        if (preferred_ == unset) return !p.isKey("call_vol");
        if (dirty_ && mayLearn_ && p.isKey("call_vol")) {
            // A key may have appeared since load(), including a write
            // whose immediate read-back failed. Preserve the stored choice.
            const uint8_t saved = p.getUChar("call_vol", unset);
            if (saved > 5) return false;
            preferred_ = saved;
        } else if (dirty_ && p.putUChar("call_vol", preferred_) != 1) return false;
        if (p.getUChar("call_vol", unset) != preferred_) return false;
        mayLearn_ = dirty_ = false;
        return true;
    }

private:
    uint8_t preferred_ = unset;
    uint8_t requested_ = 0;
    bool initial_ = true;
    bool dirty_ = false;
    bool mayLearn_ = false;
};

} // namespace jacce::fw

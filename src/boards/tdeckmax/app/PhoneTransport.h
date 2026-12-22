#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace jacce::fw::phone {

// ESP32-S3 MAX, GPIO7 (RI) and GPIO11 (RX). Only change the two weak
// bias bits on pads already configured as inputs with pull-ups. The board
// adapter supplies the volatile IO_MUX registers and a single GPIO snapshot.
struct MaxModemInputs {
    static constexpr uint32_t mask = (1u << 7) | (1u << 11);
    volatile uint32_t& ri;
    volatile uint32_t& rx;
    uint32_t pu, pd, ie;

    template<class Read, class Delay>
    inline bool released(Read read, Delay waitUs) const {
        const uint32_t a = ri, b = rx, bias = pu | pd;
        if ((a & (bias | ie)) != (pu | ie) || (b & (bias | ie)) != (pu | ie) ||
            read() != mask) return false;
        const uint32_t downRi = (a & ~bias) | pd, downRx = (b & ~bias) | pd;
        ri = downRi;
        rx = downRx;
        waitUs(80);
        const uint32_t first = read();
        waitUs(120);
        const uint32_t second = read();
        // Always restore immediately, including failures. Do not write
        // stale values back over unrelated configuration changes.
        const uint32_t sensedRi = ri, sensedRx = rx;
        ri = (sensedRi & ~bias) | (a & bias);
        rx = (sensedRx & ~bias) | (b & bias);
        return first == 0 && second == 0 && sensedRi == downRi && sensedRx == downRx &&
               ri == a && rx == b;
    }
};

// Negotiate control, AT and data in order. Never retry a payload (especially
// an SMS), only the SABM that opens a channel.
class MuxOpening {
public:
    static constexpr uint8_t at = 1, data = 2;
    static constexpr uint32_t retryMs = 500;
    static constexpr uint8_t maxAttempts = 3;

    int next(uint32_t now) {
        if (parked_ || failed_ || channel_ > data) return -1;
        if (attempts_ && uint32_t(now - sentAt_) < retryMs) return -1;
        if (attempts_ >= maxAttempts) {
            failed_ = true;
            return -1;
        }
        ++attempts_;
        sentAt_ = now;
        return channel_;
    }

    // TS 27.010 DISC on DLCI 2 only. Never close DLCI 0 (the whole
    // multiplexer) or 1 (AT, including voice and SMS indications).
    static constexpr uint32_t closeWaitMs = 2000;
    bool parkData(uint32_t now, bool idle, bool safeToSend, uint32_t idleMs) {
        if (!idle || !hasData()) {
            timingIdle_ = false;
            return false;
        }
        if (!timingIdle_) { timingIdle_ = true; idleAt_ = now; }
        // Periodic CLCC queries on DLCI 1 must not restart the idle
        // timer on DLCI 2, but let in-flight commands finish before DISC.
        if (!safeToSend || uint32_t(now - idleAt_) < idleMs) return false;
        timingIdle_ = false;
        parked_ = closing_ = true;
        sentAt_ = now;
        channel_ = data;
        attempts_ = 0;
        return true;
    }

    bool closedData(uint8_t dlci) {
        if (dlci != data || !closing_) return false;
        closing_ = false;
        return true;
    }

    bool expireClose(uint32_t now) {
        if (!closing_ || uint32_t(now - sentAt_) < closeWaitMs) return false;
        // A missing UA does not prove that the DLC is open. Do not retry
        // DISC or restart the modem. Require a fresh SABM/UA on demand.
        closing_ = false;
        return true;
    }

    bool resumeData() {
        if (!parked_ || closing_) return false;
        parked_ = false;
        return true;
    }
    void deferDataRetry() {
        // An unsuccessful data-only SABM ends this request. A future
        // request can retry without rebuilding the AT or control channels.
        if (!failed_ || !hasAt()) return;
        failed_ = false;
        attempts_ = 0;
        parked_ = true;
    }
    bool parked() const { return parked_; }
    bool closing() const { return closing_; }

    bool acknowledge(uint8_t dlci) {
        if (failed_ || !attempts_ || dlci != channel_) return false;
        ++channel_;
        attempts_ = 0;
        return true;
    }

    bool hasAt() const { return channel_ > at; }
    bool hasData() const { return channel_ > data; }
    bool failed() const { return failed_; }
    uint8_t mask() const { return uint8_t((1u << channel_) - 1); }

private:
    uint32_t sentAt_ = 0, idleAt_ = 0;
    bool timingIdle_ = false, parked_ = false, closing_ = false;
    uint8_t channel_ = 0, attempts_ = 0;
    bool failed_ = false;
};

// A data request can trigger a UART mode change, then a power cycle if
// negotiation fails. Let foreground telephony settle first. Existing PPP
// sessions and their traffic are unaffected.
class TelephonyActivity {
public:
    void note(uint32_t now) { seen_ = true; last_ = now; }
    bool recent(uint32_t now) {
        if (uint32_t(now - last_) >= 3000) seen_ = false;
        return seen_;
    }

private:
    uint32_t last_ = 0;
    bool seen_ = false;
};

// Only the modem task touches this state. A policy change can cancel a dial
// while the radio wakes, another AT command runs, or CMUX is being configured.
class DeferredData {
public:
    enum class Action : uint8_t { Wait, Negotiate, Dial, Configure, Cancel };
    static constexpr uint32_t timeoutMs = 30000;

    void requestUp(uint32_t now) {
        if (!pending()) startedAt_ = now;
        dial_ = true;
    }
    void requestPdp(uint32_t now, const std::string& value) {
        if (!pending()) startedAt_ = now;
        configure_ = true;
        apn_ = value;
    }
    bool wantsUp() const { return dial_; }
    bool pending() const { return configure_ || dial_; }
    const std::string& apn() const { return apn_; }
    void cancelUp() {
        dial_ = false;
        if (!configure_) clear();
    }
    void clear() { *this = DeferredData{}; }
    void negotiated() { requestedMux_ = true; }
    void submitted(Action action) {
        if (action == Action::Configure) {
            configure_ = false;
            apn_.clear();
        } else if (action == Action::Dial) {
            dial_ = false;
        }
        if (!pending()) clear();
    }

    Action next(uint32_t now, bool idle, bool settingUp, bool ready, bool dataOpen) const {
        if (!pending()) return Action::Wait;
        if (uint32_t(now - startedAt_) >= timeoutMs) return Action::Cancel;
        if (!idle || settingUp) return Action::Wait;
        if (!ready) return requestedMux_ ? Action::Cancel : Action::Negotiate;
        if (!dataOpen) return Action::Wait;
        return configure_ ? Action::Configure : Action::Dial;
    }

private:
    std::string apn_;
    uint32_t startedAt_ = 0;
    bool dial_ = false, configure_ = false, requestedMux_ = false;
};

// A binary payload can include zero bytes. Keep it losslessly in the
// encrypted JSON journal before permitting the modem to delete the SMS.
inline std::string binarySmsHex(std::string_view bytes) {
    constexpr char digits[] = "0123456789ABCDEF";
    std::string result;
    result.reserve(bytes.size() * 2);
    for (unsigned char byte : bytes) {
        result.push_back(digits[byte >> 4]);
        result.push_back(digits[byte & 15]);
    }
    return result;
}

// Verify only the bit owned by this driver. Other clients can update unrelated
// pins on the expander between the write and read-back.
template <class Expander>
bool setVerified(Expander& io, uint8_t pin, bool high) {
    for (unsigned attempt = 0; attempt < 3; ++attempt) {
        uint16_t outputs = 0;
        if (io.set(pin, high) && io.readOutputs(outputs) && bool(outputs & (1u << pin)) == high) return true;
    }
    return false;
}

}

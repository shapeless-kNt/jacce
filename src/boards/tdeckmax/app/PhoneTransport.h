#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace jacce::fw::phone {

// Keep the full post-RI guard. A stuck low line cannot signal a
// second falling edge, so UART notifications and CLCC stay armed.
// Only slow the GPIO release check after three continuous seconds.
class RingWindow {
public:
    void edge(uint32_t now) { at_ = now; seen_ = recent_ = true; }
    bool recent(uint32_t now) {
        if (recent_ && now - at_ >= 3000u) recent_ = false;
        return recent_;
    }
    uint32_t releasePollMs(uint32_t now, bool idleRx) {
        return idleRx && seen_ && !recent(now) ? 80u : 20u;
    }
private:
    uint32_t at_ = 0;
    bool seen_ = false, recent_ = false;
};

// A pending UART notification can make a timed wait return immediately.
// Limit continuous work without adding a periodic wakeup when idle.
class ModemWorkSlice {
public:
    explicit ModemWorkSlice(uint32_t now) : started_(now) {}
    void resumed(uint32_t before, uint32_t after) {
        if (after != before) started_ = after;
    }
    bool due(uint32_t now) {
        if (uint32_t(now - started_) < 16) return false;
        started_ = now;
        return true;
    }
private:
    uint32_t started_;
};

// GPIO7 (RI) and GPIO11 (RX). Only change the two weak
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

// A host reset can leave the modem in CMUX. Only try framed AT on
// a retained rail and within the first plain AT timeout. A regular AT
// reply, boot text or a new power-key pulse disarms the probe.
class RetainedProbe {
public:
    void arm() { framing_ = false; state_ = Armed; }
    void cancel() { state_ = Off; }
    void plainAt(uint32_t now) {
        if (state_ != Armed) return;
        sentAt_ = now;
        state_ = Waiting;
    }
    bool sendFramed(uint32_t now) {
        if (state_ != Waiting || uint32_t(now - sentAt_) < 500) return false;
        if (uint32_t(now - sentAt_) >= 1250) { cancel(); return false; }
        state_ = Probing;
        return true;
    }
    bool decode(uint8_t first) {
        if (state_ == Off) return false;
        if (first == 0xf9) framing_ = true;
        if (!framing_ && first != 0) cancel();
        return framing_;
    }
    bool enabled() const { return state_ != Off; }
private:
    enum State : uint8_t { Off, Armed, Waiting, Probing } state_ = Off;
    uint32_t sentAt_ = 0;
    bool framing_ = false;
};

// DISC closes the virtual channel, but the peer may keep the underlying
// PPP session. Only use this handshake on a confirmed inherited DLCI 2.
class InheritedPpp {
public:
    enum class Action : uint8_t { Wait, Probe, Terminate, Escape, Ready, Close, Refuse };
    // RFC 1661/1662, LCP Terminate-Request ID 71, no user data, escaped
    // control octets and FCS. No line terminator or AT command.
    static constexpr uint8_t terminate[] = {
        0x7e,0xff,0x7d,0x23,0xc0,0x21,0x7d,0x25,0x47,0x7d,0x20,0x7d,0x24,0x92,0x7d,0x37,0x7e
    };

    Action next(uint32_t now, bool safe, bool acknowledged = false) {
        if (!safe) return Action::Wait;
        const uint32_t elapsed = now - sent_;
        if (awaiting()) {
            if (ok_) return Action::Ready;
            if (elapsed < 1500) return Action::Wait;
            sent_ = now;
            if (state_ == State::Final || state_ == State::Escaped) {
                const bool final = state_ == State::Final;
                state_ = State::Reopen;
                return final ? Action::Refuse : Action::Close;
            }
            if (state_ == State::Recheck) {
                state_ = State::Guard;
                return Action::Escape;
            }
            state_ = State::Ending;
            return Action::Terminate;
        }
        // An ACK precedes the peer leaving LCP Stopping. The escape
        // sequence requires at least one second of silence on each side.
        if (state_ == State::Ending && elapsed < (acknowledged ? 4000u : 3000u)) return Action::Wait;
        if (state_ == State::Guard && elapsed < 1200) return Action::Wait;
        state_ = state_ == State::Ending ? State::Recheck :
                 state_ == State::Guard ? State::Escaped :
                 state_ == State::Reopen ? State::Final : State::First;
        sent_ = now;
        used_ = 0;
        return Action::Probe;
    }

    void receive(const uint8_t* bytes, size_t n) {
        if (!awaiting()) return;
        // Accept an isolated modem result with optional command echo.
        // A substring of a binary packet is never an AT confirmation.
        for (size_t i = 0; i < n; ++i) {
            uint8_t b = bytes[i];
            if (b == '\r' || b == '\n') {
                if (!used_) continue;
                const std::string_view line(line_,used_);
                if (line == "OK") { ok_ = true; return; }
                if (line != "AT" && line != "NO CARRIER" && line != "ERROR") return;
                used_ = 0;
            } else if (used_ < sizeof line_) line_[used_++] = char(b);
            else return;
        }
    }
private:
    enum class State : uint8_t { New, First, Ending, Recheck, Guard, Escaped, Reopen, Final } state_ = State::New;
    bool awaiting() const {
        return state_ == State::First || state_ == State::Recheck ||
               state_ == State::Escaped || state_ == State::Final;
    }
    uint32_t sent_ = 0;
    char line_[11]{};
    uint8_t used_ = 0;
    bool ok_ = false;
};

// Negotiate control, AT and data in order. Never retry a payload (especially
// an SMS), only the SABM that opens a channel.
class MuxOpening {
public:
    static constexpr uint8_t at = 1, data = 2;
    static constexpr uint32_t retryMs = 500;
    static constexpr uint8_t maxAttempts = 3;

    // An FCS-checked AT frame confirms 0/1. DLCI 2 can still belong to
    // a PPP client that no longer exists. Never send ATD into that stream.
    void adoptAt() {
        *this = MuxOpening{};
        channel_ = data;
        parked_ = true;
        orphan_ = true;
    }
    // A resumed AT channel proves nothing about DLCI 2. Require an
    // inbound UIH or a response to our own SABM before sending DISC.
    bool orphan() const { return orphan_; }
    void verifiedDataPort() {
        if (hasData()) orphan_ = false;
    }
    void observeOldData() {
        if (!orphan_ || failed_ || closing_) return;
        channel_ = data + 1;
        attempts_ = 0;
        parked_ = false;
    }
    bool releaseOrphan(uint32_t now, bool safe) {
        if (!orphan_ || !hasData() || !safe) return false;
        // Even a fresh UA only verifies framing. Require a new AT reply.
        channel_ = data;
        parked_ = closing_ = true;
        sentAt_ = now;
        return true;
    }
    void refuseOrphan() {
        if (!orphan_ || !hasData()) return;
        channel_ = data;
        failed_ = true;
    }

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
        if (!idle || orphan_ || !hasData()) {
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
        confirmed_ = !orphan_;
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
        confirmed_ = false;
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
    bool confirmedPark() const { return parked_ && !closing_ && !orphan_ && confirmed_; }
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
    bool confirmed_ = false;
    bool timingIdle_ = false, parked_ = false, closing_ = false, orphan_ = false;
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
    bool readOnly() const { return configure_ && !dial_; }
    bool pending() const { return configure_ || dial_; }
    const std::string& apn() const { return apn_; }
    void cancelUp() {
        dial_ = false;
        // A pending diagnostic can still use plain AT if the unsent
        // CMUX command is withdrawn. In-flight changes gate next() via settingUp.
        requestedMux_ = false;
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

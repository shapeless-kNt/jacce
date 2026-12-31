#include "app/Telephony.h"
#include "app/ModemLease.h"
#include "app/GsmTrial.h"
#include "app/ModemBackup.h"
#include "power/WakeStats.h"
#include "power/PowerTransition.h"
#include "app/PhoneJournal.h"
#include "app/PhoneTransport.h"
#include "modem/CellularTools.h"
#include "modem/EmergencyNumbers.h"
#include "app/IpcpGuard.h"

#include <Arduino.h>
#include <esp_rom_sys.h>
#include <soc/gpio_reg.h>
#include <soc/gpio_sig_map.h>
#include <soc/io_mux_reg.h>
#include <soc/soc.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <SD.h>
#include <Wire.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <atomic>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "ModemCmux.h"
#include "ModemAtParse.h"
#include "app/DataLink.h"
#include "app/PowerManager.h"
#include "ModemCore.h"
#include "ModemText.h"
#include "modem/PdpContext.h"
#include "config/BoardConfig.h"
#include "hal/SharedSPIBus.h"
#include "hal/FuelGauge.h"
#include "hal/I2cBus.h"
#include "hal/Xl9555.h"

namespace jacce::fw::phone {
modem::NativeAudio nativeAudio;
namespace {

std::atomic<uint32_t> watchdogMs{3000};
std::atomic<power::ModemPath> transport{power::ModemPath::Unknown};
std::atomic<bool> standbyRequested{false}, dtrSleeping{false}, parkedUi{false};
bool dtrLevelMatches(bool high) {
    // GPIO8 uses push-pull output with the input buffer enabled.
    // The latch alone does not establish a retained, driven pad level.
    static_assert(MODEM_DTR == 8);
    constexpr uint32_t mask = 1u << MODEM_DTR;
    const auto mux = REG_READ(IO_MUX_GPIO8_REG);
    const auto route = REG_READ(GPIO_FUNC8_OUT_SEL_CFG_REG);
    return (mux & (MCU_SEL_M | SLP_SEL | FUN_IE)) == ((PIN_FUNC_GPIO << MCU_SEL_S) | FUN_IE) &&
           (route & (GPIO_FUNC8_OUT_SEL_M | GPIO_FUNC8_OUT_INV_SEL | GPIO_FUNC8_OEN_INV_SEL)) == SIG_GPIO_OUT_IDX &&
           (REG_READ(GPIO_ENABLE_REG) & mask) && bool(REG_READ(GPIO_OUT_REG) & mask) == high &&
           bool(REG_READ(GPIO_IN_REG) & mask) == high;
}
bool dtrOutputHigh() { return dtrLevelMatches(true); }
std::atomic<bool> dataRecoveryAllowed{false};
std::atomic<bool> networkConfigBusy{false};
std::atomic<bool> networkCommandBusy{false};
std::atomic<uint32_t> trialFlags{0};
std::atomic<int> selectionCme{-1};
// Cancellation cannot depend on finding a free slot in the request queue.
// A later request must never re-enable a cancelled one still in that queue.
std::atomic<uint32_t> trialEpoch{0};
uint32_t activeTrialEpoch=0; // modem task only

void checkTrialCancellation(modem::Modem& m) {
    const auto epoch=trialEpoch.load();
    if (activeTrialEpoch==epoch) return;
    activeTrialEpoch=epoch;
    m.cancelTrialGsm();
}

std::atomic<uint32_t> networkTimeouts{0};
std::atomic<uint32_t> rxOverruns{0}, rxLineErrors{0}, txShortWrites{0};
std::atomic<bool> senseFault{false}, offUnconfirmed{false};
std::atomic<bool> retryAvailable{false};
ModemLease maintenanceLease;
std::atomic<bool> maintenanceError{false}, resetWindow{false};
portMUX_TYPE senseLock = portMUX_INITIALIZER_UNLOCKED;
power::DtrClock dtrClock;
// One writer (phone task). Readers take the same lock only on gauge passes.
void trackDtr(bool eligible) {
    if (eligible == dtrClock.active) return;
    portENTER_CRITICAL(&senseLock);
    dtrClock.change(eligible, millis());
    portEXIT_CRITICAL(&senseLock);
}
constexpr uint32_t kModemStackBytes = 12 * 1024;

using namespace jacce::modem;

#ifndef JACCE_LTE_DATA
#define JACCE_LTE_DATA 1
#endif

constexpr uint8_t kAtDlci = MuxOpening::at, kDataDlci = MuxOpening::data;

Modem* theModem = nullptr;
ModemEventSink* theSink = nullptr;
void (*wakeUi)() = nullptr;
constexpr uint32_t kIdleCallCheckMs = 3000;
constexpr size_t kSimSweepLimit = 64;
constexpr uint8_t kSmsPartsLimit = 8;
constexpr uint8_t kTransportDiagnostic = 3;
TelephonyActivity foreground;
const char* boardProfile = nullptr;

void report(uint32_t channel, const char* text) {
    if (!theSink) return;
    ModemEvent event;
    event.type = ModemEvent::Type::Diagnostics;
    event.id = channel;
    event.text = text;
    theSink->onModemEvent(event);
}

void probeHardware(hal::Xl9555& io) {
    // Verify the configured layout without driving an alternative set of
    // GPIOs. A device ACK at 0x18 alone does not identify a codec revision.
    constexpr uint16_t phonePins = (1u << XL9555_MODEM_EN) | (1u << XL9555_MODEM_PWRKEY) |
                                   (1u << XL9555_AUDIO_SEL) | (1u << XL9555_AMP_EN);
    uint16_t config = 0;
    bool readable = false;
    for (unsigned i = 0; i < 3 && !readable; ++i) readable = io.readConfig(config);
    bool codec;
    {
        const hal::I2cGuard lock;
        Wire.beginTransmission(ES8311_I2C_ADDR);
        codec = Wire.endTransmission() == 0;
    }
    const bool ready = readable && (config & phonePins) == 0;
    if (!readable) boardProfile = codec ? "XL9555 missing / ES8311 ACK" : "XL9555 missing / ES8311 --";
    else if (!ready) boardProfile = codec ? "XL9555 config! / ES8311 ACK" : "XL9555 config! / ES8311 --";
    else boardProfile = codec ? "XL9555 OK / ES8311 ACK" : "XL9555 OK / ES8311 --";
    Serial.printf("[modem] I2C 0x20,0x18: %s\n", boardProfile);
    if (!ready) Serial.println("[modem] WARNING: expected XL9555 output pins unavailable, check board version");
    report(kTransportDiagnostic, "UART");
}

void writeSerial(const uint8_t* data, size_t len) {
    // Replaying a partial AT command or PDU can duplicate an operation.
    if (Serial1.write(data, len) != len) {
        senseFault = true;
        ++txShortWrites;
    }
}

std::mutex audioMtx;
bool callAudioOn = false, noteSpeakerOn = false;

bool drive(hal::Xl9555& io, uint8_t pin, bool high) {
    if (setVerified(io, pin, high)) return true;
    Serial.printf("[phone] XL9555 pin %u failed readback, requested %u\n", unsigned(pin), unsigned(high));
    return false;
}

// Only the fast pending check runs outside audioMtx.
std::atomic<bool> mutePending{false};
power::PowerTransition muteRetry;

bool routeSpeaker(hal::Xl9555& io) {
    // The audio codec and modem share the amplified speaker.
    // Never switch IO12 while IO06 might still be driving the speaker.
    uint16_t in;
    const bool muted = drive(io, XL9555_AMP_EN, false) && io.readInputs(in) &&
                       !(in & (1u << XL9555_AMP_EN));
    mutePending = !muted && !callAudioOn && !noteSpeakerOn;
    // Fast call retries must not stretch the background mute deadline.
    const auto now = millis();
    if (!mutePending.load()) muteRetry = {};
    else if (muteRetry.due(false, now)) muteRetry.record(false, false, now);
    if (!muted) return false;
    if (!drive(io, XL9555_AUDIO_SEL, callAudioOn)) return false;
    if (!(callAudioOn || noteSpeakerOn) || drive(io, XL9555_AMP_EN, true)) return true;
    // A write may have succeeded even if its verification failed.
    drive(io, XL9555_AMP_EN, false);
    return false;
}

// Keep a bounded, RAM-only record per transmitted command. Capture neither
// the dialled number nor the message. These are BQ27220 battery samples,
// *not* high speed measurements at the modem's 4.2 V converter output.
struct TxWindow {
    const char* name = nullptr;
    uint32_t started = 0, sampled = 0, limitMs = 90000;
    uint16_t first = 0, minimum = 0;
    bool missing = false, finish = false, fresh = false;
    uint8_t networkTool = 0;
    const char* correction = "";
    char published[80]{};

    void observe(const uint8_t* data, size_t len) {
        if (!len || data[len - 1] != '\r') return;
        std::string_view command(reinterpret_cast<const char*>(data), len);
        const char* kind = command.substr(0, 3) == "ATD" && len >= 5 && command[len - 2] == ';' ? "ATD" :
                           command == "ATA\r" ? "ATA" : command.substr(0, 8) == "AT+CMGS=" ? "SMS" : nullptr;
        if (!kind) return;
        *this = TxWindow{};
        name = kind;
        started = millis();
        fresh = true;
    }

    void complete(bool sms) {
        if (name && !network() && sms == (name[0] == 'S')) finish = true;
    }

    // Cover the complete network transaction without recording a PLMN.
    void beginNetwork(uint8_t tool,bool trial=false,bool manual=false) {
        *this=TxWindow{};
        networkTool=tool;
        const bool radio=tool==toolId(SimAction::RadioMode);
        name=radio ? "CNMP" : "COPS";
        // The one-shot scan can include detach, search, directed selection
        // and readback. A normal menu transaction keeps its own deadline.
        limitMs=trial && manual ? 380000u : radio && !trial ? 45000u : 260000u;
        started=millis();
        fresh=true;
    }
    bool network() const { return name && networkTool; }
    void completeNetwork(const ModemEvent& e) {
        if (!network() || e.id!=networkTool) return;
        if (e.flag && networkTool==toolId(SimAction::RadioMode)) {
            // CNMP readback can precede the first access burst. Keep PPP
            // deferred and keep sampling during the initial registration.
            started=millis();
            limitMs=5000u;
        } else finish=true;
    }

    void sample(hal::Xl9555::ModemRail rail) {
        using Rail = hal::Xl9555::ModemRail;
        fresh = false;
        if (rail == Rail::Enabled) correction = " / EN restored";
        if (rail == Rail::Released) correction = " / KEY released";
        if (rail == Rail::Reconfigured) correction = " / IO restored";
        if (rail == Rail::RestoreFailed) correction = " / IO fault";
        const char* state = rail == Rail::Unknown || rail == Rail::RestoreFailed ? "IO?" : "EN1 KEY0";
        hal::FuelGauge gauge;
        bool detected = false;
        uint16_t mv = 0;
        const bool valid = gauge.batteryVoltage(mv, detected) && mv <= 6000;
        sampled = millis();
        if (valid) {
            if (!detected) missing = true;
            else if (mv) {
                if (!first) first = mv;
                if (!minimum || mv < minimum) minimum = mv;
            }
        }
        char detail[sizeof published];
        if (!first || missing)
            std::snprintf(detail, sizeof detail, "%s %s / %s%s", name,
                          missing ? "BAT_DET=0" : "mV?", state, correction);
        else
            std::snprintf(detail, sizeof detail, "%s %u/min %u mV / %s%s%s", name,
                          unsigned(first), unsigned(minimum), state, correction, valid && mv ? "" : " / BQ?");
        if (std::strcmp(published, detail) != 0) {
            std::snprintf(published, sizeof published, "%s", detail);
            report(9, detail);
        }
        if (finish || uint32_t(sampled - started) >= limitMs) name = nullptr;
    }
};

// All reads and writes are on the modem task, including Sink callbacks.
TxWindow txWindow;

class Uart final : public ModemTransport, public Cmux::Sink {
public:
    enum class Data : uint8_t { Idle, Dialing, Ppp, Command, Dns, Closing };

    void checkRetainedRail(hal::Xl9555& io) {
        constexpr uint16_t en = 1u << XL9555_MODEM_EN;
        constexpr uint16_t mask = en | (1u << XL9555_MODEM_PWRKEY);
        uint16_t out, cfg, in;
        if (io.readConfig(cfg) && !(cfg & mask) && io.readOutputs(out) &&
            (out & mask) == en && io.readInputs(in) && (in & mask) == en)
            probe_.arm();
    }
    void cancelProbe() { probe_.cancel(); }
    bool retainedMux() const override { return mux_ && opening_.hasAt(); }
    uint32_t muxRxEpoch() const override { return muxRxEpoch_; }
    bool leaveMuxAfterLoss() override {
        if (!mux_ || !opening_.hasAt() || opening() || opening_.closing() ||
            !pending_.empty() || Serial1.available() || senseFault.load() ||
            (data_ != Data::Idle && data_ != Data::Ppp && data_ != Data::Closing)) return false;
        // Both sense lines confirm link loss. Stop the network stack outside
        // tx_ (its callbacks also take tx_), then fence the last writer.
        if (data_ == Data::Ppp) dataDown();
        {
            std::lock_guard<std::mutex> g(tx_);
            if (Serial1.available() || senseFault.load()) return false;
            pppTx_ = false;
        }
        leaveMux();
        Serial.println("[modem] CMUX lost / UART probe without rail cut");
        return true;
    }

    void write(const uint8_t* data, size_t len) override {
        txWindow.observe(data, len);
        if (!mux_) {
            if (len == 3 && !std::memcmp(data, "AT\r", 3)) probe_.plainAt(millis());
            else probe_.cancel();
            writeSerial(data, len);
        } else if (opening_.hasAt()) {
            std::lock_guard<std::mutex> g(tx_);
            cmux_.send(kAtDlci, data, len);
        } else if (pending_.empty() && !opening_.failed()) {
            // At most the first initialization command may wait for DLCI 1.
            pending_.assign(data, data + len);
        } else {
            senseFault = true;
            ++txShortWrites;
        }
    }
    void setDtr(bool high) override {
        pm::hold(pm::Hold::Modem, true);
        if (!high) trackDtr(false);
        digitalWrite(MODEM_DTR, high ? HIGH : LOW);
        dtrSleeping.store(high);
    }
    bool enterMux() override {
        probe_.cancel();
        mux_ = true;
        opening_ = MuxOpening{};
        pending_.clear();
        cmux_.reset();
        muxAt_ = millis();
        report(kTransportDiagnostic, "CMUX opening for data");
        Serial.println("[modem] CMUX requested for data, opening control then AT then PPP");
        return true;
    }
    void manageDataChannel(uint32_t now, bool mayPark, bool needData, bool standby) {
        if (!mux_) return;
        if (opening_.expireClose(now))
            report(kTransportDiagnostic, "CMUX data close unconfirmed / AT active");
        // Allow the rest of the last AT reply to drain before changing
        // the state of an inherited virtual port. Ignore old PPP traffic.
        const bool reclaim = mayPark && uint32_t(now - lastAtRx_) >= 120;
        if (opening_.orphan() && opening_.hasData()) {
            using Step = InheritedPpp::Action;
            const auto step = inherited_.next(now, reclaim, ipcp_.terminated());
            if (step == Step::Probe) {
                static constexpr uint8_t at[] = {'\r','A','T','\r'};
                std::lock_guard<std::mutex> g(tx_);
                cmux_.send(kDataDlci, at, sizeof at);
                Serial.println("[modem] checking inherited data port");
            } else if (step == Step::Ready) {
                opening_.verifiedDataPort();
                Serial.println("[modem] data port ready");
            } else if (step == Step::Terminate) {
                ipcp_ = IpcpGuard{};
                std::lock_guard<std::mutex> g(tx_);
                cmux_.send(kDataDlci, InheritedPpp::terminate, sizeof InheritedPpp::terminate);
                Serial.println("[modem] retiring previous PPP session");
            } else if (step == Step::Escape) {
                static constexpr uint8_t escape[] = {'+','+','+'};
                std::lock_guard<std::mutex> g(tx_);
                cmux_.send(kDataDlci, escape, sizeof escape);
                Serial.println("[modem] leaving previous data mode");
            } else if (step == Step::Refuse) {
                opening_.refuseOrphan();
                Serial.println("[modem] data port silent / AT active");
            } else if (step == Step::Close && opening_.releaseOrphan(now, reclaim)) {
                std::lock_guard<std::mutex> g(tx_);
                cmux_.disc(kDataDlci);
                Serial.println("[modem] CMUX clearing inherited DLCI 2");
            }
        }
        if (needData && (!opening_.orphan() || reclaim)) opening_.resumeData();
        if (opening_.parkData(now, !needData && data_ == Data::Idle && !redial_ &&
                              !datalink::closing(), mayPark, standby ? 10000u : 30000u)) {
            line_.clear();
            {
                std::lock_guard<std::mutex> g(tx_);
                cmux_.disc(kDataDlci);
            }
            Serial.println("[modem] CMUX releasing idle data DLCI 2");
        }
    }

    void openTick() {
        if (!mux_ && probe_.enabled() && !Serial1.available() && probe_.sendFramed(millis())) {
            // Only a harmless AT. No SABM on the live AT channel, no
            // disconnect of DLCI 0 and no modem power key.
            static constexpr uint8_t at[] = {'A', 'T', '\r'};
            cmux_.send(kAtDlci, at, sizeof at);
            Serial.println("[modem] checking retained CMUX");
        }
        if (!mux_ || opening_.parked() || opening_.failed() || opening_.hasData()) return;
        // The text reader accepts CR as a terminator. Let the final LF and
        // the modem's own transition to framed mode finish before SABM.
        const uint32_t now = millis();
        if (uint32_t(now - muxAt_) < 40) return;
        const int dlci = opening_.next(now);
        if (dlci >= 0) {
            std::lock_guard<std::mutex> g(tx_);
            cmux_.sabm(uint8_t(dlci));
        } else if (opening_.failed()) {
            report(kTransportDiagnostic, opening_.hasAt() ? "CMUX data timeout / AT available" :
                                                            "CMUX AT timeout / restoring UART");
            Serial.printf("[modem] CMUX handshake timed out, mask 0x%02x\n", unsigned(opening_.mask()));
        }
    }
    bool needRecovery() const { return mux_ && opening_.failed() && !opening_.hasAt(); }
    void deferDataRetry() { opening_.deferDataRetry(); }
    bool dataUnavailable() const { return mux_ && opening_.failed(); }
    bool multiplexed() const { return mux_; }
    bool confirmedPark() const { return mux_ && opening_.confirmedPark(); }
    bool dataOpen() const { return mux_ && opening_.hasData() && !opening_.orphan(); }
    bool opening() const { return mux_ && !opening_.parked() && !opening_.failed() && !opening_.hasData(); }
    void leaveMux() {
        probe_.cancel();
        if (mux_) Serial.println("[modem] CMUX detached");
        if (data_ == Data::Ppp) datalink::stop();
        datalink::closeDone();
        {
            std::lock_guard<std::mutex> g(tx_);
            pppTx_ = false;
        }
        data_ = Data::Idle;
        redial_ = cancelledDial_ = false;
        mux_ = false;
        opening_ = MuxOpening{};
        pending_.clear();
        // A modem power-down URC can arrive inside onCmuxData(). Its frame
        // belongs to Cmux::finish() until the callback returns. enterMux()
        // resets the decoder before reuse. Ignore trailing frames meanwhile.
    }
    void rx(const uint8_t* data, size_t len) {
        if (!len) return;
        if (!mux_ && !probe_.decode(data[0])) {
            if (theModem) theModem->onBytes(data, len);
            return;
        }
        if (std::any_of(data, data + len, [](uint8_t b) { return b != 0; })) ++muxRxEpoch_;
        const auto errors = cmux_.badFrames();
        // A maximum-size frame takes about 131 ms at 115200 baud. A
        // truncated length must not consume later AT or SMS indications.
        const uint32_t now = millis();
        if (uint32_t(now - lastMuxRx_) >= 500) cmux_.expirePartial();
        lastMuxRx_ = now;
        cmux_.feed(data, len);
        if (cmux_.badFrames() != errors) requestRecovery();
    }
    void requestRecovery() {
        // A corrupt frame can contain a CMTI. Coalesce line errors and
        // repeated bad frames so a noisy link cannot flood the SIM.
        const uint32_t now = millis();
        if (theModem && theModem->state() == ModemState::Idle &&
            (!recoverySent_ || uint32_t(now - recoveryAt_) >= 15000)) {
            recoveryAt_ = now;
            recoverySent_ = true;
            theModem->requestSmsRescan();
        }
    }
    void stats() {
        if (!mux_) return;
        Serial.printf("[modem] CMUX frames ok %lu bad %lu short-fcs %lu, data DLCI %u bytes in %lu, open 0x%02x\n",
                      (unsigned long)cmux_.goodFrames(), (unsigned long)cmux_.badFrames(),
                      (unsigned long)cmux_.shortFcsFrames(), unsigned(kDataDlci), (unsigned long)data_in_,
                      unsigned(opening_.mask()));
    }

    void onCmuxData(uint8_t dlci, const uint8_t* data, size_t len) override {
        if (!mux_ && dlci == kAtDlci && len && probe_.enabled()) {
            // The CMUX decoder invokes this only after a complete frame
            // with a valid header FCS. The normal AT reader still requires
            // the final result before starting modem initialization.
            probe_.cancel();
            mux_ = true;
            opening_.adoptAt();
            inherited_ = InheritedPpp{};
            ipcp_ = IpcpGuard{};
            report(kTransportDiagnostic, "CMUX AT resumed");
            Serial.println("[modem] CMUX AT resumed");
        }
        if (!mux_) return;
        if (dlci == kAtDlci) {
            lastAtRx_ = millis();
            if (theModem) theModem->onBytes(data, len);
        } else if (dlci == kDataDlci && opening_.orphan()) {
            opening_.observeOldData();
            inherited_.receive(data, len);
            const bool ended = ipcp_.terminated();
            ipcp_.feed(data, len, millis());
            if (!ended && ipcp_.terminated()) Serial.println("[modem] previous PPP termination confirmed");
        } else if (dlci == kDataDlci && dataOpen()) {
            data_in_ += len;
            onDataDlci(data, len);
        } else {
            other_in_ += len;
        }
    }
    void onCmuxControl(uint8_t dlci, uint8_t type) override {
        if (!mux_) return;
        if ((type == Cmux::kUa || type == Cmux::kDm) && opening_.closedData(dlci)) {
            report(kTransportDiagnostic, "CMUX data closed / AT active");
            Serial.println("[modem] CMUX data closed / AT active");
            return;
        }
        if (type == Cmux::kUa && opening_.acknowledge(dlci)) {
            Serial.printf("[modem] CMUX DLCI %u open\n", unsigned(dlci));
            if (dataOpen()) report(kTransportDiagnostic, "CMUX 1 AT / 2 data / DTR low");
            if (dlci == kAtDlci && !pending_.empty()) {
                std::lock_guard<std::mutex> g(tx_);
                cmux_.send(kAtDlci, pending_.data(), pending_.size());
                pending_.clear();
            }
        } else if (type == Cmux::kDm) {
            Serial.printf("[modem] CMUX DLCI %u refused (DM)\n", unsigned(dlci));
        }
    }

    bool dataUp(bool registered) {
        if (data_ == Data::Closing) {
            redial_ = true;
            return true;
        }
        if (!dataOpen() || data_ != Data::Idle) return false;
        if (!registered) {
            Serial.println("[lte] data refused: not registered");
            return false;
        }
        if (!datalink::init()) {
            Serial.println("[lte] esp_netif PPP init failed");
            return false;
        }

        static const char kDns[] = "AT+CGCONTRDP\r";
        cancelledDial_ = false;
        line_.clear();
        dns_[0] = dns_[1] = 0;
        datalink::setModemDns(0, 0); // A timed out probe must not reuse a previous SIM's DNS.
        data_ = Data::Dns;
        dial_at_ = millis();
        std::lock_guard<std::mutex> g(tx_);
        cmux_.send(kDataDlci, reinterpret_cast<const uint8_t*>(kDns), sizeof kDns - 1);
        return true;
    }

    void dial() {
        // A SIM change may arrive between the DNS probe and its final reply.
        // Do not dial the old context while the new SIM is being configured.
        if (cancelledDial_ || !theModem || !theModem->registered() || theModem->state() != ModemState::Idle ||
            theModem->autoNetworkPending()) {
            line_.clear();
            data_ = Data::Idle;
            return;
        }
        static const char kDial[] = "ATD*99#\r";
        line_.clear();
        data_ = Data::Dialing;
        dial_at_ = millis();
        std::lock_guard<std::mutex> g(tx_);
        cmux_.send(kDataDlci, reinterpret_cast<const uint8_t*>(kDial), sizeof kDial - 1);
        Serial.println("[lte] dialling the data DLCI");
    }

    void readDnsRow() {
        // The modem may return several contexts (including IMS) and both
        // address families. PPP uses the data context configured on CID 1.
        at::Field fields[at::kLimitFields];
        size_t count = 0;
        std::string_view body;
        if (line_.size() >= 768 || !at::afterPrefix(line_, "+CGCONTRDP:", body) ||
            !at::splitFields(body, fields, count) || count < 6 ||
            fields[0].quoted || fields[0].text != "1") return;
        for (size_t i = 5; i < count && i <= 6; ++i) {
            std::string_view value = fields[i].text;
            uint32_t address = 0;
            for (unsigned j = 0; j != 4; ++j) {
                const auto dot = value.find('.');
                int32_t octet;
                const auto part = value.substr(0, dot);
                if ((dot == value.npos) != (j == 3) || part.empty() || part.size() > 3 ||
                    part.find_first_not_of("0123456789") != part.npos ||
                    !at::parseInt(part, octet) || octet > 255) {
                    address = 0;
                    break;
                }
                address |= uint32_t(octet) << (j * 8);
                if (j != 3) value.remove_prefix(dot + 1);
            }
            if (!address || address == 0xffffffffu || address == dns_[0]) continue;
            if (!dns_[0]) dns_[0] = address;
            else if (!dns_[1]) dns_[1] = address;
        }
    }

    bool readPdp() {
        if (!dataOpen() || data_ != Data::Idle) return false;
        static constexpr char cmd[] = "AT+CGDCONT?\r";
        line_.clear();
        data_ = Data::Command;
        dial_at_ = millis();
        std::lock_guard<std::mutex> g(tx_);
        cmux_.send(kDataDlci, reinterpret_cast<const uint8_t*>(cmd), sizeof cmd - 1);
        Serial.println("[lte] reading PDP contexts");
        return true;
    }
    void dataDown(bool onlyIfStarting = false) {
        redial_ = false;
        if (data_ == Data::Closing) return;
        // A final result still belongs to this request. Keep the data DLCI
        // reserved until it arrives or the existing deadline expires.
        if (data_ == Data::Dns || data_ == Data::Dialing) {
            cancelledDial_=true;
            return;
        }
        if (data_ == Data::Ppp) {
            if (!datalink::stop(onlyIfStarting) && onlyIfStarting) return;
            if (datalink::closing()) {
                data_ = Data::Closing;
                dial_at_ = millis();
                return;
            }
        }
        data_ = Data::Idle;
    }

    bool takeRedial() {
        const bool r = redial_ && data_ == Data::Idle;
        if (r) redial_ = false;
        return r;
    }
    void dataTick() {
        if (data_ == Data::Dialing && millis() - dial_at_ > 30000) {
            Serial.println("[lte] no CONNECT within 30 s");
            data_ = Data::Idle;
        }
        if (data_ == Data::Dns && millis() - dial_at_ > 10000) {
            Serial.println("[lte] data DNS request timed out");
            dial();
        }
        if (data_ == Data::Command && millis() - dial_at_ > 10000) {
            Serial.println("[lte] no answer to AT+CGDCONT within 10 s");
            data_ = Data::Idle;
        }

        if (data_ == Data::Closing && (!datalink::closing() || millis() - dial_at_ > 15000)) {
            if (datalink::closing()) Serial.println("[lte] PPP close not confirmed within 15 s");
            datalink::closeDone();
            line_.clear();
            data_ = Data::Idle;
        }
        if (data_ == Data::Ppp) {
            const auto state = datalink::state();
            if (state == datalink::State::Starting &&
                (ipcp_.stalled() || uint32_t(millis() - dial_at_) >= 45000)) {
                // Release just PPP. No change to CID 1, IMS, radio or AT.
                const uint32_t elapsed = millis() - dial_at_;
                dataDown(true);
                if (data_ != Data::Ppp) {
                    if (ipcp_.stalled()) {
                        if (theModem) theModem->noteIpcpLoop();
                        Serial.printf("[lte] IPCP refusal loop stopped after %lu ms\n",
                                      (unsigned long)elapsed);
                    } else Serial.println("[lte] PPP negotiation timed out");
                }
            } else if (state != datalink::State::Starting && state != datalink::State::Up) {
                data_ = Data::Idle;
            }
        }
    }
    Data data() const { return data_; }

private:
    void receivePpp(const uint8_t* d, size_t n) {
        if (data_ == Data::Ppp && datalink::state() == datalink::State::Starting)
            ipcp_.feed(d, n, millis());
        datalink::input(d, n);
    }

    void onDataDlci(const uint8_t* d, size_t n) {
        if (data_ == Data::Ppp || data_ == Data::Closing) {
            receivePpp(d, n);
            return;
        }
        for (size_t i = 0; i < n; ++i) {
            const char c = char(d[i]);
            if (c != '\n' && c != '\r') {
                if (line_.size() < (data_ == Data::Dns ? 768u : 64u)) line_ += c;
                continue;
            }
            if (line_.empty()) continue;
            if (data_ == Data::Dns) {
                readDnsRow();
                if (line_ == "OK" || line_ == "ERROR" || line_.rfind("+CME ERROR", 0) == 0) {
                    if (!cancelledDial_ && line_ == "OK") datalink::setModemDns(dns_[0], dns_[1]);
                    line_.clear();
                    dial();
                }
                line_.clear();
                continue;
            }
            if (data_ == Data::Command) {

                // An unsupported CATR may mirror unsolicited phone information
                // onto this channel. Never echo arbitrary payloads to USB.
                if (line_.rfind("+CGDCONT:", 0) == 0) Serial.println("[lte] PDP context present");
                if (line_ == "OK" || line_ == "ERROR" || line_.rfind("+CME ERROR", 0) == 0) {
                    Serial.println(line_ == "OK" ? "[lte] PDP command OK" : "[lte] PDP command failed");
                    data_ = Data::Idle;
                }
            } else if (data_ == Data::Dialing) {
                if (line_ == "CONNECT" || line_.rfind("CONNECT ", 0) == 0) {
                    data_ = Data::Ppp;
                    ipcp_ = IpcpGuard{};
                    dial_at_ = millis();
                    Serial.println("[lte] CONNECT: starting PPP");
                    {
                        std::lock_guard<std::mutex> g(tx_);
                        pppTx_ = true;
                    }
                    datalink::start([this](const uint8_t* p, size_t len) {
                        std::lock_guard<std::mutex> g(tx_);
                        if (pppTx_) cmux_.send(kDataDlci, p, len);
                    });

                    if (i + 1 < n) receivePpp(d + i + 1, n - i - 1);
                    // A late CONNECT still switches the modem into PPP.
                    // End that session before reusing its channel for AT.
                    if (cancelledDial_) dataDown();
                    line_.clear();
                    return;
                }
                if (line_ == "NO CARRIER" || line_ == "ERROR" || line_.rfind("+CME ERROR", 0) == 0) {
                    Serial.printf("[lte] dial failed: %s\n", line_.c_str());
                    data_ = Data::Idle;
                }
            }
            line_.clear();
        }
    }

    Cmux cmux_{writeSerial, *this};
    std::mutex tx_;
    bool pppTx_ = false;
    RetainedProbe probe_;
    InheritedPpp inherited_;
    uint32_t muxRxEpoch_ = 0, lastMuxRx_ = 0, lastAtRx_ = 0;
    Data data_ = Data::Idle;
    IpcpGuard ipcp_;
    std::string line_;
    uint32_t dns_[2] = {};
    bool redial_ = false, cancelledDial_ = false;
    uint32_t dial_at_ = 0;
    bool mux_ = false;
    bool recoverySent_ = false;
    uint32_t recoveryAt_ = 0;
    MuxOpening opening_;
    uint32_t muxAt_ = 0;
    std::vector<uint8_t> pending_;
    uint32_t data_in_ = 0, other_in_ = 0;
};

class Clock final : public ModemClock {
public:
    uint32_t nowMs() override { return millis(); }
};

bool retryBatteryReady() {
    // Read a fresh battery sample even with USB attached. A BQ27220
    // measurement is never evidence that the modem's own VBAT is normal.
    hal::GaugeReading r;
    return hal::FuelGauge{}.read(r) && r.present && r.soc_pct>=20 &&
           r.voltage_mv>=3500 && r.voltage_mv<=4400 && r.temp_dc>=50 && r.temp_dc<=450;
}

class Board final : public ModemBoard {
public:
    Board(hal::Xl9555& io, Uart& uart) : io_(io), uart_(uart) {}
    bool retrySafe() {
        constexpr uint16_t mask=(1u<<XL9555_MODEM_EN)|(1u<<XL9555_MODEM_PWRKEY);
        uint16_t cfg,out,in;
        return !rail_ && !pulsing_ && !offUnconfirmed.load() && io_.readConfig(cfg) &&
               io_.readOutputs(out) && io_.readInputs(in) && !((cfg|out|in)&mask) && retryBatteryReady();
    }
    void setPowerRail(bool on) override {
        if (on) pm::hold(pm::Hold::Modem, true);
        rail_ = on;
        if (!on) {
            senseFault = false;
            txWindow.name = nullptr;
            uart_.leaveMux();
        }
        const bool ok = drive(io_, XL9555_MODEM_EN, on) && (on || io_.confirmModemOff());
        offUnconfirmed = !on && !ok;
        retryOffMs_ = !on && !ok ? 1000u : 0u;
        offAt_ = millis();
        if (!ok) report(0, on ? "XL9555 rail ON unconfirmed" : "XL9555 rail OFF unconfirmed");
        if (on) {
            // A latched EN=1 does not prove that the expander drives EN.
            checkPhonePower();
            if (ok) report(kTransportDiagnostic, "UART DTR low");
        }
        Serial.printf("[modem] rail command %s, latch %s\n", on ? "ON" : "OFF", ok ? "OK" : "unknown");
    }
    void verifyOfflineBoot() {
        offUnconfirmed = !io_.confirmModemOff();
        if (offUnconfirmed.load()) {
            // Recover on the first task pass. A failure then waits 1 s.
            retryOffMs_ = 500;
            offAt_ = millis() - retryOffMs_;
        }
    }
    uint32_t serviceOff(Modem& modem) {
        // Never repeat a power cut during a restart, a call or registration.
        if (!retryOffMs_ || rail_ || modem.state() != ModemState::Off ||
            modem.msUntilNextWork() != UINT32_MAX) return UINT32_MAX;
        const uint32_t age = millis() - offAt_;
        if (age < retryOffMs_) return retryOffMs_ - age;
        if (io_.confirmModemOff(true)) {
            modem.delayedRailCut();
            retryOffMs_ = 0;
            offUnconfirmed = false;
            report(kTransportDiagnostic, "XL9555 EN off recovered");
            return UINT32_MAX;
        }
        offAt_ = millis();
        retryOffMs_ = std::min<uint32_t>(10000u, retryOffMs_ * 2u);
        return retryOffMs_;
    }
    void setPowerKey(bool pressed) override {
        if (pressed) uart_.cancelProbe();
        pulsing_ = pressed;
        if (!drive(io_, XL9555_MODEM_PWRKEY, pressed))
            report(0, pressed ? "XL9555 PWRKEY press failed" : "XL9555 PWRKEY release failed");
        // Check the release on the next tick, never during hardOff().
        if (!pressed && rail_) lastCheck_ = millis() - 3000;
    }

    bool checkPhonePower(bool beforeNetwork=false) {
        if (!rail_ || pulsing_) return false;
        // Only Uart::setDtr owns DTR after setup. Driving it low here every
        // three seconds cancels sleep while the modem state still says high.
        auto status = io_.sustainModem();
        // The latch alone does not establish EN or PWRKEY at the pins.
        // Rechecking a read must never itself pulse the key or cut EN.
        if ((beforeNetwork || txWindow.network()) && status!=Rail::Unknown && status!=Rail::RestoreFailed) {
            constexpr uint16_t en=1u<<XL9555_MODEM_EN, mask=en|(1u<<XL9555_MODEM_PWRKEY);
            uint16_t in;
            if (!io_.readInputs(in)) status=Rail::Unknown;
            else if ((in&mask)!=en) status=Rail::RestoreFailed;
        }
        lastCheck_ = millis();
        if (status != lastRail_) {
            switch (status) {
                case Rail::Unknown: report(0, "XL9555 power read failed"); break;
                case Rail::RestoreFailed: report(0, "XL9555 EN/KEY unconfirmed"); break;
                case Rail::Enabled: report(0, "XL9555 modem EN restored"); break;
                case Rail::Released: report(0, "XL9555 held PWRKEY released"); break;
                case Rail::Reconfigured: report(0, "XL9555 outputs restored"); break;
                default: break;
            }
        }
        lastRail_ = status;
        return status!=Rail::Unknown && status!=Rail::RestoreFailed;
    }

    uint32_t railWaitMs() const {
        if (!rail_ || pulsing_) return UINT32_MAX;
        const bool uncertain = lastRail_ == Rail::Unknown || lastRail_ == Rail::RestoreFailed;
        const uint32_t limit = uncertain ? 250u : 3000u;
        const uint32_t age = millis() - lastCheck_;
        return age >= limit ? 0u : limit - age;
    }

    void watchPower(bool idleTimeout) {
        if (!rail_ || pulsing_) return;
        const bool sampling = txWindow.name &&
            // Even a fast completion needs a distinct voltage reading. Let
            // the next regular pass collect it without delaying the call/SMS.
            (txWindow.fresh || uint32_t(millis() - txWindow.sampled) >= 500);
        // Rephase a healthy rail on an existing idle guard. Three grid
        // waits take at least 3 * 750 ms. Never extend the safety limit
        // or advance a fault retry, TX sample or recovery check.
        const bool shared = idleTimeout && !txWindow.name && lastRail_ == Rail::Ready;
        if (sampling || railWaitMs() <= (shared ? 750u : 5u)) checkPhonePower();
        if (sampling) txWindow.sample(lastRail_);
    }

    static uint32_t modemLevels() {
        // Never accept a disabled or actively driven pad as evidence.
        if (REG_READ(GPIO_ENABLE_REG) & MaxModemInputs::mask) return UINT32_MAX;
        return REG_READ(GPIO_IN_REG) & MaxModemInputs::mask;
    }

    bool maySenseModem() const override {
        return rail_ && !pulsing_ && lastRail_ == Rail::Ready &&
               !senseFault.load() && Serial1.available() == 0 &&
               modemLevels() == MaxModemInputs::mask;
    }

    bool modemInputsReleased() const override {
        static_assert(MODEM_RI == 7 && MODEM_UART_RX == 11);
        if (!maySenseModem()) return false;
        MaxModemInputs inputs{*reinterpret_cast<volatile uint32_t*>(IO_MUX_GPIO7_REG),
                              *reinterpret_cast<volatile uint32_t*>(IO_MUX_GPIO11_REG),
                              FUN_PU, FUN_PD, FUN_IE};
        // Bound the bias interval on the modem task. No UART reconfiguration,
        // driver calls, queue operations or I2C while the bias is changed.
        portENTER_CRITICAL(&senseLock);
        const bool released = inputs.released(modemLevels, [](uint32_t us) { esp_rom_delay_us(us); });
        portEXIT_CRITICAL(&senseLock);
        return released && !senseFault.load();
    }

    void setCallAudio(bool on) override {
        bool ok;
        {
            std::lock_guard<std::mutex> g(audioMtx);
            callAudioOn = on;
            ok = routeSpeaker(io_);
        }
        // Only the modem task touches the retry state. A later call state
        // change supersedes any previous retry, including a fast hangup.
        audioRetries_ = ok ? 0 : 2;
        if (!ok) {
            lastAudioAttempt_ = millis();
            report(kTransportDiagnostic, "XL9555 audio pending");
        }
    }

    bool audioRetryPending() const { return audioRetries_ != 0; }

    void retryAudio() {
        if (!audioRetries_ || uint32_t(millis() - lastAudioAttempt_) < 100) return;
        --audioRetries_;
        lastAudioAttempt_ = millis();
        bool ok;
        {
            std::lock_guard<std::mutex> g(audioMtx);
            // Re-evaluate the *current* source, including concurrent local sounds.
            ok = routeSpeaker(io_);
        }
        if (ok) {
            audioRetries_ = 0;
            report(kTransportDiagnostic, "XL9555 audio recovered");
        } else if (!audioRetries_) {
            report(kTransportDiagnostic, "XL9555 audio failed");
        }
    }

private:
    using Rail = hal::Xl9555::ModemRail;
    bool rail_ = false, pulsing_ = false;
    Rail lastRail_ = Rail::Ready;
    uint32_t lastCheck_ = 0;
    uint32_t retryOffMs_ = 0, offAt_ = 0;
    uint32_t lastAudioAttempt_ = 0;
    uint8_t audioRetries_ = 0;
    hal::Xl9555& io_;
    Uart& uart_;
};

class PhoneSmsStore final : public SmsStore {
    bool internal_ = false;
public:
    bool releaseStoredSlots() const override { return !internal_; }
    bool store(const StoredSms& sms) override {
        // A single SIM response can contain an entire inbox. Let the idle
        // task run between records, before taking the shared SPI lock.
        vTaskDelay(1);
        char key[17];
        std::snprintf(key, sizeof key, "%016llx", (unsigned long long)sms.dedup_key);
        JsonDocument doc;
        doc["k"] = key;
        doc["unread"] = true;
        doc["from"] = sms.sender;
        if (sms.sender_alnum) doc["alnum"] = true;
        doc["t"] = sms.sent_utc;
        doc["tz"] = sms.tz_quarters;
        doc["text"] = sms.text;
        if (sms.parts_total > 1) {
            doc["parts"] = sms.parts_present;
            doc["of"] = sms.parts_total;
        }
        if (sms.incomplete) doc["incomplete"] = true;
        if (sms.flash) doc["flash"] = true;
        if (sms.binary) {
            doc["binary"] = sms.data.size();
            doc["dataHex"] = binarySmsHex(sms.data);
        }
        if (sms.undecodable) doc["pdu"] = sms.raw_pdu_hex;
        if (doc.overflowed()) return false;
        const uint32_t start = millis();
        const bool ok = phonejournal::append(phonejournal::Kind::Inbox,doc,key,&internal_);
        const uint32_t elapsed = millis() - start;
        if (elapsed >= 100)
            Serial.printf("[modem] journal %s %lu ms, saved %d\n", internal_ ? "flash" : "SD",
                          (unsigned long)elapsed, int(ok));
        return ok;
    }
};

// A single request for the UART owner. Delivery must not depend on space
// in the UI event queue. A cancelled request cannot feed a later backup.
enum class ReadPhase : uint8_t { Idle, Posted, Active, Cancel, Ready, Busy, Error };
std::atomic<ReadPhase> readPhase{ReadPhase::Idle};
uint8_t readVolume=255; // published by the Active -> Ready transition
void finishRead(ReadPhase result) {
    auto active=ReadPhase::Active;
    if (readPhase.compare_exchange_strong(active,result) && wakeUi) wakeUi();
}

class NvsSimStore final : public SimIdentityStore {
public:
    bool load(SimDigest& out) override { return readDigest("digest", out); }
    bool save(const SimDigest& d) override { return writeDigest("digest", d); }
    GsmTrial gsmTrial(const SimDigest& d) override { return TrialReceipt{}.read(d); }
    std::string savedGsm(const SimDigest& d) override { return profiles::savedGsm(d); }
    bool setGsmTrial(const SimDigest& d,bool arm) override { return TrialReceipt{}.change(d,arm); }
    bool setDcsTrial(const SimDigest& d,bool arm) override {
        return TrialReceipt{}.change(d,arm,GsmTrial::DcsOwned);
    }
    // Store identifiers only as digests. Network profiles are authenticated
    // and encrypted separately. Do not log either credentials or AT text.
    ProfileState pendingProfile(NetworkProfile& p) override { return profiles::pending(p); }
    bool canRecordProfile(const SimDigest& d) override { return profiles::canRecord(d); }
    void profileState(ProfileState s) override { profiles::progress(s); }
    void profileIncomplete(const SimDigest& d,uint8_t fields) override { profiles::incomplete(d,fields); }
    void observeProfile(const NetworkProfile& p) override { profiles::observe(p); }
    void chosenProfile(const NetworkProfile& p) override { profiles::chosen(p); }
    void backupSnapshot(SnapshotState status,const NetworkProfile& profile,uint8_t volume) override {
        if (readPhase.load()!=ReadPhase::Active) return;
        if (status==SnapshotState::Busy || trialGsmPending()) return finishRead(ReadPhase::Busy);
        const bool ok=status==SnapshotState::Ready ? profiles::capture(profile) :
            status==SnapshotState::NoSim ? profiles::state()!=ProfileState::Incomplete :
            status==SnapshotState::Locked && profiles::hasCache();
        readVolume=volume;
        finishRead(ok && !offUnconfirmed.load() ? ReadPhase::Ready : ReadPhase::Error);
    }
    bool loadPdpOwner(SimDigest& out) override { return readDigest("pdp_owner", out); }
    bool savePdpOwner(const SimDigest& d) override { return writeDigest("pdp_owner", d); }
    bool loadPppPreference(SimDigest& out) override { return readDigest("ppp_v4", out); }
    bool savePppPreference(const SimDigest& d) override { return writeDigest("ppp_v4", d); }
private:
    static bool readDigest(const char* key, SimDigest& out) {
        Preferences p;
        if (!p.begin("jacce_sim", true)) return false;
        const bool ok = p.getBytes(key, out.bytes, sizeof out.bytes) == sizeof out.bytes;
        p.end();
        return ok;
    }
    static bool writeDigest(const char* key, const SimDigest& d) {
        Preferences p;
        if (!p.begin("jacce_sim", false)) return false;
        const bool ok = p.putBytes(key, d.bytes, sizeof d.bytes) == sizeof d.bytes;
        p.end();
        return ok;
    }
};

class Log final : public ModemLogger {
public:
    void log(const char* tag, const char* message) override { Serial.printf("[modem] %s: %s\n", tag, message); }
};

struct Request {
    enum class Op : uint8_t { Dial, DialEmergency, Answer, HangUp, Dtmf, Mute, Volume, Sms, SimService, TrialGsm, TrialManual, Power, Maintenance, RetryPower, DataUp, DataDown, Pdp } op;
    std::string a, b;
    uint32_t id = 0;
    int value = 0;
};

constexpr size_t kLimitRequests = 16;
// One complete SIM sweep plus state, command completions and diagnostics.
constexpr size_t kLimitEvents = kSimSweepLimit + 32;

std::mutex mtx;
std::vector<Request> requests;
std::deque<ModemEvent> events;
TaskHandle_t task = nullptr;
volatile uint32_t riEdges = 0;
std::atomic<bool> modemOff{true};
bool startAtBoot = false;

class Sink final : public ModemEventSink {
    int imsSwitch_ = -1, imsReg_ = -1, imsVoice_ = -1;
public:
    void onModemEvent(const ModemEvent& e) override {
        if (e.type == ModemEvent::Type::State) modemOff = e.state == ModemState::Off;
        if (e.type==ModemEvent::Type::SimService) {
            // Both a directed GSM selection and rollback report CNMP=2.
            // Publish the evidence before the UI can consume that result.
            if (e.id==toolId(SimAction::RadioMode) && theModem) {
                selectionCme.store(theModem->trialCme(),std::memory_order_relaxed);
                trialFlags.store(theModem->trialGsmFlags(),std::memory_order_relaxed);
            }
            txWindow.completeNetwork(e);
        }
        if (e.type == ModemEvent::Type::Call && e.call_phase == CallPhase::Ended) txWindow.complete(false);
        if (e.type == ModemEvent::Type::SmsSendFailed || e.type == ModemEvent::Type::SmsSent)
            txWindow.complete(true);
        if (e.type == ModemEvent::Type::Call || e.type == ModemEvent::Type::SmsSendFailed ||
            e.type == ModemEvent::Type::SmsSent) foreground.note(millis());
        if (e.type == ModemEvent::Type::State)
            Serial.printf("[modem] state %s (error reason %d)\n", stateName(e.state), int(e.error));
        else if (e.type==ModemEvent::Type::SimService && (e.id==11 || e.id==12))
            Serial.printf("[modem] %s result %d value %d\n",e.id==12 ? "scan" : "RAT",int(e.flag),int(e.value));
        else if (e.type == ModemEvent::Type::VoiceService) {
            const int voice = e.id ? int((e.id - 1) & 1) : -1;
            if (e.value != imsSwitch_ || e.value2 != imsReg_ || voice != imsVoice_) {
                imsSwitch_ = e.value;
                imsReg_ = e.value2;
                imsVoice_ = voice;
                Serial.printf("[modem] IMS enabled %d registered %d voice %d\n", imsSwitch_, imsReg_, imsVoice_);
            }
        } else if (e.type == ModemEvent::Type::Diagnostics && e.id == 12) {
            const char* status = e.text == "IPV4 / PPP" ? "IPv4" :
                                 e.text.rfind("IPV4V6 / ", 0) == 0 ? "dual" :
                                 e.text == "CHECKING" ? "pending" : "failed";
            Serial.printf("[modem] PDP 1 %s\n", status);
        } else if (e.type == ModemEvent::Type::Warning && e.warning != Warning::MuteApplied &&
                 e.warning != Warning::VolumeApplied && e.warning != Warning::VolumeReadUnavailable)
            Serial.printf("[modem] warning %d value %ld\n", int(e.warning), long(e.value));
        std::unique_lock<std::mutex> g(mtx);

        auto telemetry = [](const ModemEvent& x) {
            using T = ModemEvent::Type;
            return x.type == T::Signal || x.type == T::Operator || x.type == T::Registration ||
                   x.type == T::NetworkTime || x.type == T::ModemInfo || x.type == T::VoiceService || x.type == T::CellBroadcastConfig;
        };
        if (telemetry(e) || e.type == ModemEvent::Type::Diagnostics) {
            auto existing = std::find_if(events.begin(), events.end(), [&](const ModemEvent& x) {
                return x.type == e.type && (e.type != ModemEvent::Type::Diagnostics || e.id == x.id);
            });
            if (existing != events.end()) events.erase(existing);
        }
        if (events.size() >= kLimitEvents) {
            // Optional diagnostics must never evict a call, an SMS or its
            // completion. Prefer dropping the oldest replaceable diagnostics.
            auto low = std::find_if(events.begin(), events.end(), [](const ModemEvent& x) {
                return x.type == ModemEvent::Type::Diagnostics;
            });
            if (low == events.end() && e.type == ModemEvent::Type::Diagnostics) return;
            if (low == events.end()) low = std::find_if(events.begin(), events.end(), telemetry);
            if (low != events.end()) events.erase(low);
            else if (telemetry(e)) return;
            else {
                Serial.println("[modem] event backlog overflow");
                events.pop_front();
            }
        }
        events.push_back(e);
        // Diagnostics emitted directly by the modem core share this slot
        // with local transport reports. Keep the hardware probe in both.
        if (e.type == ModemEvent::Type::Diagnostics && e.id == kTransportDiagnostic && boardProfile)
            events.back().text.append(" / ").append(boardProfile);
        // Publish before notifying. A coalesced wake drains the existing FIFO.
        g.unlock();
        if (wakeUi && !telemetry(e) && e.type != ModemEvent::Type::Diagnostics) wakeUi();
    }
};

volatile bool riMasked = false;
volatile uint32_t riAtMs = 0;
void IRAM_ATTR onRi() {
    pm::maskFromIsr(MODEM_RI);
    riMasked = true;
    riAtMs = millis();
    riEdges = riEdges + 1;
    BaseType_t woken = pdFALSE;
    if (task) vTaskNotifyGiveFromISR(task, &woken);
    portYIELD_FROM_ISR(woken);
}

bool push(Request r) {
    if (!task) return false;
    {
        std::lock_guard<std::mutex> g(mtx);
        if (maintenanceLease.busy()) return false;
        const bool urgent = r.op == Request::Op::HangUp || r.op == Request::Op::Answer ||
            r.op == Request::Op::Power || r.op == Request::Op::DialEmergency;
        if (requests.size() >= (urgent ? kLimitRequests : kLimitRequests - 3)) return false;
        requests.push_back(std::move(r));
    }
    xTaskNotifyGive(task);
    return true;
}

// Scalar requests share the same envelope. Keep admission, prioritisation
// and notification in push(), including the three slots reserved for urgent work.
bool pushControl(Request::Op op, int value = 0) {
    return push({op, {}, {}, 0, value});
}

Uart* theUart = nullptr;
bool holdingAwake = false;
std::atomic<bool> preparingData{false};
std::atomic<bool> toolIdle{false};
DeferredData deferred;
bool powerDownPending = false, powerAfterOff = false;

void serviceData(Modem& m, Uart& uart) {
    using Action = DeferredData::Action;
    using Data = Uart::Data;
    uart.dataTick();
    if (uart.takeRedial()) deferred.requestUp(millis());
    const auto state = m.state();
    const bool calling = state == ModemState::Incoming || state == ModemState::Outgoing ||
                         state == ModemState::Active;
    if (uart.needRecovery() && !calling && !powerDownPending) {
        deferred.clear();
        Serial.println("[modem] AT channel unavailable, reverting to plain UART");
        report(0, "Host restart / CMUX AT unavailable");
        m.disableMuxAndRestart();
    }
    if (!JACCE_LTE_DATA || uart.dataUnavailable() || state == ModemState::Off || state == ModemState::Error ||
        (state == ModemState::Booting && uart.retainedMux() && !m.muxReady()) ||
        state == ModemState::NoSim || powerDownPending) {
        deferred.clear();
        uart.dataDown();
        if (uart.dataUnavailable()) uart.deferDataRetry();
    }

    // Never block the UART receive loop during data setup. Calls and SMS can
    // still arrive during negotiation, or while a PDP context is being read.
    const uint32_t now = millis();
    const bool ready = state == ModemState::Idle && m.registered() && !m.supplyAlarm() &&
                       !m.autoNetworkPending() && !txWindow.network() &&
                       !foreground.recent(now) && uart.data() == Data::Idle;
    uart.manageDataChannel(now, ready && m.canParkMuxData(),
                           deferred.pending() && ready && m.muxReady(), standbyRequested.load());
    uart.openTick();
    const auto action = deferred.next(now, ready, m.muxPending(), m.muxReady(), uart.dataOpen());
    if (action == Action::Negotiate) {
        if (deferred.readOnly()) {
            if (m.readPlainContexts()) deferred.submitted(Action::Configure);
        } else if (m.requestMux()) deferred.negotiated();
    } else if (action == Action::Cancel) {
        m.cancelUnsentMux();
        Serial.println("[lte] data setup refused or timed out");
        deferred.clear();
    } else if (action == Action::Configure || action == Action::Dial) {
        holdingAwake = true;
        if (m.holdAwake(true)) {
            const bool ok = action == Action::Configure ? uart.readPdp() : uart.dataUp(m.registered());
            if (!ok) Serial.println("[lte] data command refused");
            deferred.submitted(action);
        }
    }
    if (holdingAwake && uart.data() == Data::Idle && !deferred.pending()) {
        holdingAwake = false;
        m.holdAwake(false);
        if (!powerDownPending && m.muxReady()) m.reconcileAfterData();
    }
    const bool wanted = dataRecoveryAllowed.load() && !powerDownPending && !calling &&
                        !foreground.recent(now) && datalink::state() != datalink::State::Up;
    const bool quiet = !deferred.pending() && !riMasked && !uart.opening() &&
                       uart.data() == Data::Idle && !datalink::closing();
    if ((!wanted || quiet) && m.tryPppRecovery(wanted))
        Serial.println("[lte] checking IPv4 fallback after repeated IPCP refusals");
    preparingData = deferred.wantsUp() || uart.data() == Data::Dns || uart.data() == Data::Dialing;
    // The PPP interface can already be down while the DLCI is still closing.
    // This is a scheduling hint. apply() rechecks the live UART on this task.
    toolIdle = quiet && !m.muxPending() && !powerDownPending;
}

const char* localRefusal(const Modem& m, const Request& r) {
    if (powerDownPending) return "LOCAL / power off pending";
    if (m.state() == ModemState::Off) return "LOCAL / power off";
    if (m.state() == ModemState::NoSim) return "LOCAL / no SIM";
    if (m.state() == ModemState::Booting) return "LOCAL / initializing";
    if (m.state() == ModemState::Error) return "LOCAL / modem or SIM error";
    if (m.autoNetworkPending()) return "LOCAL / radio busy";
    if (!m.registered()) return "LOCAL / not registered";
    std::string number;
    if (!validateDialNumber(r.a, number) || number.find_first_of("*#") != std::string::npos)
        return "LOCAL / invalid number";
    if (r.op == Request::Op::Sms) {
        SubmitOptions options;
        options.max_parts = kSmsPartsLimit;
        std::vector<SubmitPart> encoded;
        switch (encodeSubmit(number, r.b, options, encoded)) {
            case EncodeError::BadNumber: return "LOCAL / invalid SMS address";
            case EncodeError::Empty: return "LOCAL / empty SMS";
            case EncodeError::BadUtf8: return "LOCAL / invalid SMS text";
            case EncodeError::TooLong: return "LOCAL / SMS too long";
            case EncodeError::None: return "LOCAL / SMS queue busy or duplicate";
        }
    }
    if (m.state() != ModemState::Idle) return "LOCAL / call in progress";
    if (r.op == Request::Op::Dial && !Modem::isEmergencyNumber(number) && m.smsOnlyRegistration())
        return "LOCAL / SMS only";
    return "LOCAL / AT queue full";
}

void apply(Modem& m, Board& board, const Request& r, bool preemptTools, bool cancelled=false) {
    if (r.op == Request::Op::Dial || r.op == Request::Op::DialEmergency ||
        r.op == Request::Op::Answer || r.op == Request::Op::Sms) {
        foreground.note(millis());
        if (m.state() == ModemState::Idle || m.state() == ModemState::Incoming) board.checkPhonePower();
    }
    switch (r.op) {
        case Request::Op::Dial:
        case Request::Op::DialEmergency: {
            // This tag survives every queue boundary. A SIM or serving
            // network change can invalidate a previously approved code.
            const bool emergency=r.op==Request::Op::DialEmergency;
            const bool accepted=emergency ?
                (!cancelled && !powerDownPending && modem::emergency::known(r.a) && m.dialEmergency(r.a)) :
                m.dial(r.a);
            if (!accepted && theSink) {
                ModemEvent e;
                e.type = ModemEvent::Type::Warning;
                e.warning = Warning::DialRefused;
                e.value = emergency ? 1 : 0;
                e.text = cancelled ? "LOCAL / cancelled" : localRefusal(m, r);
                report(2, e.text.c_str());
                theSink->onModemEvent(e);
            }
            break;
        }
        case Request::Op::Answer: m.answer(); break;
        case Request::Op::HangUp: m.hangUp(); break;
        case Request::Op::Dtmf: m.sendDtmf(char(r.value)); break;
        case Request::Op::Mute: m.setMute(r.value != 0); break;
        case Request::Op::Volume: m.setVolume(uint8_t(r.value)); break;
        case Request::Op::Sms:
            if (!m.sendSms(r.a, r.b, r.id) && theSink) {
                ModemEvent e;
                e.type = ModemEvent::Type::SmsSendFailed;
                e.id = r.id;
                e.value = -1;
                e.text = localRefusal(m, r);
                report(1, e.text.c_str());
                theSink->onModemEvent(e);
            }
            break;
        case Request::Op::TrialGsm:
        case Request::Op::TrialManual:
        case Request::Op::SimService: {
            const auto action = static_cast<modem::SimAction>(r.value);
            // A user-confirmed radio change may disconnect an existing call or
            // data session. Recheck on the owning task just before dispatch.
            const bool changingApn = action == SimAction::SetApn || action == SimAction::AutoApn ||
                                     action == SimAction::PppIpv4;
            const auto tool = toolId(action);
            const bool recover=action==SimAction::RecoverNetwork;
            const bool changingRadio = tool || changingApn || action == SimAction::AutoNetwork || action == SimAction::EnableIms;
            // A silent module can leave RI asserted through its entire
            // retry interval. Only the core can schedule a recovery at boot.
            const bool unavailable=recover ? readPhase.load()!=ReadPhase::Idle || m.networkCommandPending() :
                (m.state()!=ModemState::Idle && m.state()!=ModemState::Registering) || m.autoNetworkPending();
            const bool busy = (tool && (preemptTools || (riMasked && !recover))) || (changingRadio &&
                (powerDownPending || unavailable || m.muxPending() || deferred.pending() ||
                 !theUart || theUart->data() != Uart::Data::Idle || theUart->opening() ||
                 datalink::closing() || datalink::state() == datalink::State::Up ||
                 datalink::state() == datalink::State::Starting));
            // Recovery shares the radio result ID but may be queued during restart.
            const bool network=action==SimAction::RadioMode || tool==12 || tool==13;
            const bool powerOk=busy || !network || board.checkPhonePower(true) || board.checkPhonePower(true);
            const bool manual=r.op==Request::Op::TrialManual;
            const bool trial=manual || r.op==Request::Op::TrialGsm;
            const bool accepted=!busy && powerOk &&
                (trial ? r.id==trialEpoch.load() && m.trialGsm(manual) : m.simService(action,r.a,r.b));
            if (trial && accepted) activeTrialEpoch=r.id;
            if (accepted && (tool==12 || recover))
                Serial.println(recover ? "[modem] RAT recovery requested" : "[modem] scan requested");
            if (accepted && network && m.autoNetworkPending())
                txWindow.beginNetwork(tool,trial || (action==SimAction::RadioMode && r.a=="2" && trialGsmPending()),manual);
            if (!accepted && theSink) {
                ModemEvent e;
                e.type = ModemEvent::Type::SimService;
                e.id = tool ? tool : action == SimAction::Info ? 0 : action == SimAction::Ussd ? 3 :
                       action == SimAction::Cancel ? 5 : action == SimAction::AutoNetwork ? 8 :
                       action == SimAction::EnableIms ? 9 : changingApn ? 10 : 2;
                e.flag = false;
                e.value = e.value2 = -1;
                if (tool) e.text = m.supplyAlarm() ? "Voltage alarm" :
                                   !powerOk ? "XL9555 EN/KEY unconfirmed" :
                                   busy ? "LOCAL / radio busy" : "LOCAL / request refused";
                else if (changingApn) {
                    e.value = 0;
                    e.text = busy ? "LOCAL / radio busy" : "LOCAL / APN unchanged";
                } else if (changingRadio) e.text = busy ? "LOCAL / radio busy" : "LOCAL / mode unchanged";
                theSink->onModemEvent(e);
            }
            break;
        }
        case Request::Op::RetryPower:
            // Explicit and one-shot. Never replace a pending restart,
            // interrupt a cold backup or wake the modem after cancellation.
            if (preemptTools || powerDownPending || powerAfterOff || m.state()!=ModemState::Off ||
                m.msUntilNextWork()!=UINT32_MAX || readPhase.load()!=ReadPhase::Idle ||
                !board.retrySafe()) {
                report(kTransportDiagnostic,"Power retry refused / check EN, KEY and battery");
                break;
            }
            if (m.supplyAlarm()) Serial.println("[modem] manual retry after supply alarm");
            m.start();
            break;
        case Request::Op::Maintenance:
            // Unlike a power-off, this request runs after queued RING and SMS
            // have reached the modem parser. Never preempt an active leg.
            if (!maintenanceLease.busy() || powerDownPending || m.supplyAlarm() ||
                (m.state()!=ModemState::Idle && m.state()!=ModemState::Registering) ||
                m.autoNetworkPending() || m.networkCommandPending() || m.backupSnapshotPending() ||
                !toolIdle.load() || Serial1.available() || nativeAudio.status!=NativeAudio::Free) {
                maintenanceLease.cancel();
                break;
            }
            [[fallthrough]];
        case Request::Op::Power:
            if (r.value) {
                if (powerDownPending) powerAfterOff = true;
                else m.start();
            } else {
                report(0, "Host power off requested");
                powerAfterOff = false;
                deferred.clear();
                if (theUart) theUart->dataDown();
                if (!powerDownPending) m.powerOff();
                powerDownPending = m.state() != ModemState::Off;
            }
            break;
        case Request::Op::DataUp:
            if (theUart && (theUart->data() == Uart::Data::Idle ||
                            theUart->data() == Uart::Data::Closing ||
                            theUart->data() == Uart::Data::Command)) deferred.requestUp(millis());
            break;
        case Request::Op::DataDown:
            deferred.cancelUp();
            m.cancelUnsentMux();
            if (theUart) theUart->dataDown();
            break;
        case Request::Op::Pdp:
            if (theUart && theUart->data() == Uart::Data::Idle) deferred.requestPdp(millis(), {});
            else Serial.println("[lte] APN command refused (data DLCI busy)");
            break;
    }
}

void taskMain(void* arg) {
    auto& io = *static_cast<hal::Xl9555*>(arg);
    static Uart uart;
    static Clock clock;
    static Board board(io, uart);
    static PhoneSmsStore sms;
    static NvsSimStore sim;
    static Sink sink;
    static Log log;
    ModemDeps deps{uart, clock, board, sms, sim, sink, &log};
    ModemConfig cfg;
    // Plain UART for telephony. Bring up CMUX only for a data session.
    cfg.cmux = false;
    cfg.auto_pdp = true;
    cfg.signal_poll_ms = 5000;  // Optional serving-cell samples, separate from the IMS sweep.
    // P10 drives the inverted modem PWRKEY. Pulse it only when
    // the rail is stable and the warm-start probe has timed out.
    // Use the power-on timing in the module hardware guide, Table 10.
    cfg.pwrkey_pulse_ms = 50;
    // Reserve the 200 ms pulse on P10 for the final recovery step
    // after all independent AT probes have completed without a response.
    cfg.recovery_pulse_ms = 200;
    cfg.power_down_guard_ms = 2300;
    // Separate from the CPOF delay above. Allow time for VBAT discharge
    // and at least 2 s off after EN goes low (hardware guide V1.11, section 3.1.2).
    cfg.restart_off_ms = 2300;
    cfg.guard_manual_restart = true;
    // RI accelerates reconciliation. It is never required to enable RX.
    cfg.managed_standby = true;
    cfg.allow_sleep = cfg.ri_sleep = true;
    cfg.idle_before_sleep_ms = 250;
    cfg.recover_sms_before_prompt = true;
    cfg.idle_clcc_ms = kIdleCallCheckMs;
    cfg.sweep_max_entries = kSimSweepLimit;
    cfg.sms_max_parts = kSmsPartsLimit;
    cfg.queue_capacity = kSimSweepLimit + kSmsPartsLimit + 8;
    static Modem modem(deps, cfg);
    theModem = &modem;
    theUart = &uart;
    theSink = &sink;
    probeHardware(io);
    if (startAtBoot) {
        uart.checkRetainedRail(io);
        modem.start();
    }
    else {
        board.verifyOfflineBoot();
        Serial.println("[modem] offline requested (112 requires confirmation)");
    }
    uint32_t lastStats = millis();
    bool offlineStackOk = false;
    power::PowerTransition dtrRetry;
    bool dtrFault = false;

    uint8_t buf[256];
    ModemWorkSlice slice(millis());
    uint32_t lastRi = riEdges;

    RingWindow ring;
    unsigned idleChecks = 0;
    bool riArmed = false;
    uint32_t riAttempt = 0;
    int8_t rail = -1;
    bool riTiming = false;
    uint32_t riLogged = 0;
    for (;;) {
        const bool railOn = !modemOff.load();
        if (int8_t(railOn) != rail) {

            pm::keepInSleep(MODEM_UART_RX, railOn);
            pm::keepInSleep(MODEM_UART_TX, railOn);
            if (!railOn && rail == 1) {
                riArmed = false;
                ring = {};
                riTiming = false;
                pm::wakeDetach(MODEM_RI);
                riMasked = false;
            }
        }
        // A configured handler can lose its wake source independently of
        // the modem. Exclude the normal ISR mask and keep the UART awake
        // through a full reconciliation before retrying attachment.
        if (railOn && riArmed && !riMasked && !pm::wakeArmed(MODEM_RI, false) && !riMasked) {
            riArmed = false;
            pm::wakeDetach(MODEM_RI);
            riAttempt = millis();
        }
        // Never allow standby on an unconfirmed wake path. A transient
        // registration failure should not keep both chips awake forever.
        if (railOn && !riArmed && (rail != 1 || millis() - riAttempt >= 1000u)) {
            riAttempt = millis();
            riMasked = false;
            riArmed = pm::wakeAttach(MODEM_RI, false, onRi);
            if (!riArmed) pm::wakeDetach(MODEM_RI);
        }
        rail = int8_t(railOn);
        const uint32_t ri = riEdges;
        if (ri != lastRi) {
            lastRi = ri;
            if (railOn) {
                pm::hold(pm::Hold::Modem, true);
                riTiming = true;
                ring.edge(millis());
                modem.onRingIndicator();
            }
        }
        // A mismatch cancels the long CLCC interval and goes through the
        // normal wake sequence. Never infer modem sleep from DTR alone.
        const bool requested = standbyRequested.load() && !txWindow.network();
        const bool recentRi = ring.recent(millis());
        // Avoid repeatedly toggling DTR if a commanded high is clamped low.
        // Back off only sleep admission. Calls and UART work stay live.
        const bool pinOk = railOn && dtrLevelMatches(modem.dtrHigh());
        // A subsequent low is expected during wake and cannot establish
        // recovery of a previously failed high. Keep the fault visible.
        if (!railOn) dtrFault = false;
        else if (!pinOk || modem.dtrHigh()) dtrFault = !pinOk;
        if (!railOn || (modem.dtrHigh() && pinOk)) dtrRetry = {};
        else if (modem.dtrHigh() && dtrRetry.due(false, millis()))
            dtrRetry.record(false, false, millis());
        modem.setStandby(requested && riArmed && !riMasked &&
                         pinOk && dtrRetry.due(false, millis()) &&
                         digitalRead(MODEM_RI) == HIGH && !deferred.pending() &&
                         uart.data() == Uart::Data::Idle && !uart.opening() && !datalink::closing() &&
                         !recentRi, watchdogMs.load(), requested);
        // This bounded batch needs only append, swap and forward iteration.
        // Empty vectors require no heap allocation on idle passes.
        std::vector<Request> todo;
        {
            std::lock_guard<std::mutex> g(mtx);
            if (!requests.empty()) networkConfigBusy=true;
            todo.swap(requests);
        }
        // Radio silence and cancellation preempt any pending payload. Otherwise
        // consume buffered SIM, registration and RING information before deciding
        // whether a newly requested call or SMS is admissible.
        if (readPhase.load()==ReadPhase::Cancel) {
            modem.cancelBackupSnapshot();
            readPhase=ReadPhase::Idle;
        } else if (!todo.empty()) {
            auto posted=ReadPhase::Posted;
            if (!readPhase.compare_exchange_strong(posted,ReadPhase::Busy) &&
                posted==ReadPhase::Active) modem.cancelBackupSnapshot();
        }
        auto afterCancel = todo.begin();
        auto afterHangup = todo.begin();
        bool preemptTools=false;
        for (auto it = todo.begin(); it != todo.end(); ++it) {
            // A long COPS scan must not get on the wire ahead of a call
            // (including 112), SOS SMS or power-off in the same mailbox.
            if (it->op==Request::Op::Dial || it->op==Request::Op::DialEmergency || it->op==Request::Op::Answer ||
                it->op==Request::Op::HangUp || it->op==Request::Op::Sms ||
                (it->op==Request::Op::Power && !it->value)) preemptTools=true;
            if ((it->op == Request::Op::Power && !it->value) || it->op == Request::Op::HangUp)
                afterHangup=afterCancel=it+1;
            else if (it->op == Request::Op::DataDown)
                afterCancel = it + 1;
        }
        // pollData can post DataDown just after the emergency request.
        // Never let that ordering bypass buffered SIM and registration URCs.
        for (auto it = todo.begin(); it != afterCancel; ++it)
            if (it->op!=Request::Op::DialEmergency) apply(modem, board, *it, preemptTools);
        size_t rxBudget = 8192;
        while (rxBudget) {
            const int n = Serial1.available();
            if (n <= 0) break;
            const size_t got = Serial1.readBytes(buf, std::min<size_t>({size_t(n), sizeof buf, rxBudget}));
            if (!got) break;
            rxBudget -= got;
            if (riTiming) {
                const uint32_t rxMs = millis();

                riTiming = false;
                if (riLogged++ < 20)
                    Serial.printf("[modem] RI: first byte after %lu ms\n", (unsigned long)(rxMs - riAtMs));
            }
            checkTrialCancellation(modem);
            uart.rx(buf, got);
            if (slice.due(millis())) vTaskDelay(1);
        }
        for (auto it=todo.begin();it!=todo.end();++it) {
            if (it->op==Request::Op::DialEmergency)
                apply(modem,board,*it,preemptTools,it<afterHangup);
            else if (it>=afterCancel) apply(modem,board,*it,preemptTools);
        }
        checkTrialCancellation(modem);
        // PINs and user-entered AT commands may contain credentials.
        for (auto& r : todo) if (r.op==Request::Op::SimService) {
            for (auto* s : {&r.a,&r.b}) {
                volatile char* p=s->data();
                for (size_t i=0;i<s->size();++i) p[i]=0;
            }
        }
        // Release payloads outside the lock, before the next sleep.
        todo.clear();
        if (riMasked && digitalRead(MODEM_RI) == HIGH) {
            riMasked = false;
            if (!pm::rearm(MODEM_RI, false)) {
                riArmed = false;
                pm::wakeDetach(MODEM_RI);
                riAttempt = millis();
            }
        }
        checkTrialCancellation(modem);
        modem.tick();
        modem.serviceAudio(nativeAudio);
        if (!powerDownPending)
            board.watchPower(idleChecks == 3 && requested && modem.dtrHigh() && !riMasked &&
                             modem.state() == ModemState::Idle && !senseFault.load());
        board.retryAudio();
        if (powerDownPending && modem.state() == ModemState::Off) {
            powerDownPending = false;
            if (powerAfterOff) modem.restart();
            powerAfterOff = false;
        }
        serviceData(modem, uart);
        networkConfigBusy=modem.autoNetworkPending();
        // A cancelled COPS command can still own the UART. CPOF cannot
        // be transmitted until its final record or command deadline.
        networkCommandBusy=modem.networkCommandPending();
        trialFlags.store(modem.trialGsmFlags(), std::memory_order_relaxed);
        selectionCme.store(modem.trialCme(), std::memory_order_relaxed);
        networkTimeouts.store(modem.radioTimeouts(), std::memory_order_relaxed);
        // Ordinary IMS and signal polling can briefly own the UART. Leave
        // the request queued until the modem has drained its own work.
        if (readPhase.load()==ReadPhase::Posted && !networkConfigBusy.load()) {
            auto posted=ReadPhase::Posted;
            if (readPhase.compare_exchange_strong(posted,ReadPhase::Active) &&
                (powerDownPending || powerAfterOff || offUnconfirmed.load() ||
                 deferred.pending() || uart.opening() || datalink::closing() ||
                 datalink::state()==datalink::State::Starting ||
                 !modem.requestBackupSnapshot())) finishRead(ReadPhase::Busy);
        }
        constexpr uint32_t statsPeriod = 60000;
        if (millis() - lastStats >= statsPeriod) {
            lastStats = millis();
            uart.stats();
            const auto freeStack = uxTaskGetStackHighWaterMark(nullptr);
            offlineStackOk = !railOn && modemOff.load() && freeStack >= 2048;
            if (freeStack < 2048)
                Serial.printf("[modem] minimum free stack %lu B\n", (unsigned long)freeStack);
        }
        if (rxOverruns.load() || rxLineErrors.load()) uart.requestRecovery();
        if (rxOverruns.load() || rxLineErrors.load() || txShortWrites.load()) {
            char summary[48];
            std::snprintf(summary, sizeof summary, "UART RX ovf %u line %u TX short %u",
                          unsigned(std::min<uint32_t>(9999, rxOverruns.exchange(0))),
                          unsigned(std::min<uint32_t>(9999, rxLineErrors.exchange(0))),
                          unsigned(std::min<uint32_t>(9999, txShortWrites.exchange(0))));
            Serial.println(summary);
            report(kTransportDiagnostic, summary);
        }

        // Release only after DTR has been driven and the UART is drained.
        const bool highConfirmed = modem.dtrHigh() && dtrOutputHigh();
        const bool riReady = riArmed && !riMasked && pm::wakeArmed(MODEM_RI, false);
        const bool asleep = highConfirmed && riReady &&
            digitalRead(MODEM_RI) == HIGH && !Serial1.available() && !powerDownPending;
        if (modem.dtrHigh() && railOn) dtrFault = !highConfirmed;
        trackDtr(asleep && !modemOff.load());
        pm::hold(pm::Hold::Modem, !modemOff.load() && !asleep);
        using Path = power::ModemPath;
        const auto path = modemOff.load() ? Path::Unknown : uart.multiplexed() ? Path::Mux :
            !riArmed ? Path::NoRi : !modem.sleepConfigured() ? Path::Unconfirmed :
            dtrFault ? Path::DtrFault : Path::Direct;
        if (transport.load() != path) transport = path;
        const bool quiet = standbyRequested.load() && !txWindow.network() && uart.data() == Uart::Data::Idle &&
                           modem.state() == ModemState::Idle && !foreground.recent(millis());
        // The modem still needs an awake UART after PPP. Only the locked
        // UI can batch work, and only with a confirmed DLCI 2 close and
        // direct notification of incoming calls and messages.
        const bool canBatchUi = quiet && wakeUi && uart.confirmedPark() &&
            !recentRi && modem.canParkMuxData() &&
            modem.registered() && riReady && digitalRead(MODEM_RI) == HIGH &&
            !powerDownPending && !board.audioRetryPending() && !deferred.pending() &&
            !datalink::closing() && !senseFault.load() && !Serial1.available() &&
            nativeAudio.status.load() == modem::NativeAudio::Free;
        if (parkedUi.load() != canBatchUi) parkedUi = canBatchUi;
        // Requests, UART and audio producers notify this task. Keep the
        // ordinary watchdog until the rail and every pending job are idle.
        const bool offline = !railOn && modemOff.load() && modem.state() == ModemState::Off &&
            !powerDownPending && !board.audioRetryPending() && uart.data() == Uart::Data::Idle &&
            nativeAudio.status.load() == modem::NativeAudio::Free;
        const auto retryOff = board.serviceOff(modem);
        // In offline standby only the stack check remains. Keep its first
        // deadline and any low-stack warnings. Once healthy, check again
        // on the next notification if due, without waking for that alone.
        const bool settled = offline && !offUnconfirmed.load() && !datalink::closing() && !uart.needRecovery();
        retryAvailable=settled && !powerAfterOff && modem.msUntilNextWork()==UINT32_MAX &&
                       readPhase.load()==ReadPhase::Idle;
        if (maintenanceLease.busy() && retryAvailable.load() && !uart.opening() &&
            !deferred.pending() && !Serial1.available() && maintenanceLease.grant()) {
            // No lock spans the wait. RX interrupts can still signal us, but
            // only the owner may drain Serial1 until the lease is released.
            while (maintenanceLease.held()) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
            continue;
        }
        if (!settled) offlineStackOk = false;
        uint32_t offlineLimit = 10000u;
        if (settled) {
            const uint32_t elapsed = millis() - lastStats;
            offlineLimit = elapsed < statsPeriod ? statsPeriod - elapsed : 1u;
        }
        uint32_t limit = offline ? offlineLimit : (!railOn || quiet) ? 1000u : 250u;
        if (uart.opening() || deferred.pending()) limit = 20u;
        else if (riMasked) {
            // Keep the modem hold, AT deadlines and UART notifications.
            // A new edge or pending work must retain the fast retry.
            const bool idleRx = quiet && railOn && riArmed && riEdges == lastRi &&
                !modem.dtrHigh() && dtrLevelMatches(false) && !powerDownPending &&
                !uart.needRecovery() && !senseFault.load() && !datalink::closing() &&
                !board.audioRetryPending() && !txWindow.name &&
                nativeAudio.status.load() == modem::NativeAudio::Free &&
                digitalRead(MODEM_RI) == LOW;
            limit = ring.releasePollMs(millis(), idleRx);
        }
        const uint32_t work = std::min(modem.msUntilNextWork(), retryOff);
        const uint32_t wait = std::min(work, limit);
        const bool eventOnly = offlineStackOk && requested && work == UINT32_MAX &&
                               !uart.opening() && !deferred.pending() && !riMasked && !txWindow.name;
        if (slice.due(millis())) vTaskDelay(1);
        const uint32_t before = millis();
        const auto tick = xTaskGetTickCount();
        const bool rx = Serial1.available() != 0;
        auto ticks = pdMS_TO_TICKS(rx ? 1 : (wait ? wait : 1));
        if (eventOnly && !rx) ticks = portMAX_DELAY;
        // Align only the redundant idle guard. Never move an AT deadline,
        // an RI follow-up, or the offline power-on path onto the grid.
        const bool idleGuard = asleep && quiet && ticks == pdMS_TO_TICKS(1000) &&
            !board.audioRetryPending() && !txWindow.name && !datalink::closing() && !senseFault.load();
        if (idleGuard) ticks = power::idleTicks(tick, ticks);
        // An early aligned wake must not push the next rail check out
        // by a whole interval. Keep the 250 ms fault retry as well.
        if (quiet && railOn) {
            const uint32_t railWait = board.railWaitMs();
            if (railWait < 1000u)
                ticks = std::min(ticks, pdMS_TO_TICKS(railWait ? railWait : 1u));
        }
        if (ticks != portMAX_DELAY) power::deadlines.arm(power::DuePhone, tick, ticks);
        const bool timedOut = !ulTaskNotifyTake(pdTRUE, ticks);
        // Avoid bringing I2C checks forward repeatedly during RX bursts.
        idleChecks = idleGuard && timedOut ? std::min(idleChecks + 1u, 3u) : 0u;
        if (timedOut) power::wakeCounters.add(power::PhoneTimeout);
        power::deadlines.clear(power::DuePhone);
        slice.resumed(before, millis());
    }
}

}

void setStandby(bool enabled, uint32_t intervalMs) {
    intervalMs = modem::Modem::normalizedWatchdog(intervalMs);
    // The UI is the sole writer. Avoid two atomic exchanges on every frame.
    if (watchdogMs.load() == intervalMs && standbyRequested.load() == enabled) return;
    const bool changed = watchdogMs.exchange(intervalMs) != intervalMs;
    if ((standbyRequested.exchange(enabled) != enabled || (enabled && changed)) && task) xTaskNotifyGive(task);
}
uint32_t ringEdges() { return riEdges; }
power::DtrTimes dtrTimes() {
    portENTER_CRITICAL(&senseLock);
    const auto times = dtrClock.snapshot(millis());
    portEXIT_CRITICAL(&senseLock);
    return times;
}
power::ModemPath standbyPath() { return transport.load(); }
// This is a UI hint only. Check the physical RI level too, in case the
// falling edge has reached the pad but the ISR has not masked it yet.
bool directUiIdle() {
    return wakeUi && standbyRequested.load() && standbyPath() == power::ModemPath::Direct &&
           !senseFault.load() && modemMaySleep() && digitalRead(MODEM_RI) == HIGH;
}
bool parkedUiIdle() { return parkedUi.load() && !riMasked; }
bool modemMaySleep() {
    return dtrSleeping.load() && dtrOutputHigh() && !riMasked && pm::wakeArmed(MODEM_RI, false);
}

bool wantedAtBoot(bool serviceMode) {
    if (serviceMode) return false;
    Preferences prefs;
    if (!prefs.begin("jacce_ui", true)) return false;
    const bool enable = prefs.getBool("modem", false) && !prefs.getBool("silence", false);
    prefs.end();
    return enable;
}

bool begin(hal::Xl9555& io, bool enable, void (*notifyUi)()) {
    wakeUi = notifyUi;
    if (task) return true;
    startAtBoot = enable;
    offUnconfirmed = !enable;
    // Long SIM sweeps can overlap an SD journal write or PPP reception.
    Serial1.setRxBufferSize(8192);
    Serial1.begin(MODEM_BAUD, SERIAL_8N1, MODEM_UART_RX, MODEM_UART_TX);
    pinMode(MODEM_DTR, OUTPUT);
    digitalWrite(MODEM_DTR, LOW);

    pinMode(MODEM_RI, INPUT_PULLUP);

    if (xTaskCreatePinnedToCore(taskMain, "modem", kModemStackBytes, &io, 2, &task, 0) != pdPASS) {
        task = nullptr;
        // A retained radio must not be left running without a task to own it.
        if (enable) drive(io, XL9555_MODEM_EN, false);
        offUnconfirmed = !io.confirmModemOff(true);
        Serial.println("[modem] task allocation failed; phone not running");
        return false;
    }

    Serial1.onReceiveError([](hardwareSerial_error_t e) {
        if (maintenanceLease.held()) {
            // A low RX during boot and CRESET may generate a BREAK or FRAME.
            // Overruns always invalidate the transfer, even during reboot.
            if (e != UART_NO_ERROR && !(resetWindow.load() &&
                (e == UART_BREAK_ERROR || e == UART_FRAME_ERROR))) maintenanceError = true;
            return;
        }
        // A released RX under weak bias may itself produce BREAK/FRAME
        // and NUL. Keep all diagnostics and bytes. Lost or corrupt data
        // vetoes early key recovery for the rest of this powered session.
        if (e != UART_NO_ERROR && e != UART_BREAK_ERROR && e != UART_FRAME_ERROR) senseFault = true;
        if (e == UART_BUFFER_FULL_ERROR || e == UART_FIFO_OVF_ERROR) ++rxOverruns;
        else if (e != UART_NO_ERROR) ++rxLineErrors;
        if (task) xTaskNotifyGive(task);
    });
    Serial1.onReceive([] {
        if (task) xTaskNotifyGive(task);
    });
    Serial.println("[modem] task started");
    return true;
}

void wakeAudio(){if(task)xTaskNotifyGive(task);}
bool running() { return task != nullptr; }
bool networkCommandPending() { return networkCommandBusy.load(); }
bool configuring() {
    std::lock_guard<std::mutex> g(mtx);
    return networkConfigBusy.load() || !requests.empty();
}
bool requestBackupRead() {
    if (!task) return false;
    auto idle=ReadPhase::Idle;
    if (!readPhase.compare_exchange_strong(idle,ReadPhase::Posted)) return false;
    xTaskNotifyGive(task);
    return true;
}
ReadResult pollBackupRead(uint8_t& volume) {
    const auto phase=readPhase.load();
    if (phase==ReadPhase::Posted || phase==ReadPhase::Active) return ReadResult::Pending;
    // The callback can wake the UI before the enclosing UART tick has
    // released the boot / PDP guard. Do not report a spurious busy error.
    if (phase==ReadPhase::Ready && networkConfigBusy.load()) return ReadResult::Pending;
    if (phase==ReadPhase::Cancel || phase==ReadPhase::Idle) return ReadResult::Error;
    if (phase==ReadPhase::Ready) volume=readVolume;
    readPhase=ReadPhase::Idle;
    return phase==ReadPhase::Ready ? ReadResult::Ready :
           phase==ReadPhase::Busy ? ReadResult::Busy : ReadResult::Error;
}
void cancelBackupRead() {
    auto phase=readPhase.load();
    while (phase!=ReadPhase::Idle && phase!=ReadPhase::Cancel) {
        const bool pending=phase==ReadPhase::Posted || phase==ReadPhase::Active;
        if (!readPhase.compare_exchange_weak(phase,pending ? ReadPhase::Cancel : ReadPhase::Idle)) continue;
        if (pending && task) xTaskNotifyGive(task);
        break;
    }
}
bool off() { return modemOff.load() && !offUnconfirmed.load(); }

void modemResetWindow(bool enabled) { resetWindow=enabled; }

bool acquireModem(bool (*connected)()) {
    if (!task || networkCommandPending() || dataStarting() || off()) return false;
    {
        std::lock_guard<std::mutex> g(mtx);
        if (!requests.empty() || networkConfigBusy.load() || readPhase.load()!=ReadPhase::Idle ||
            !maintenanceLease.request()) return false;
        maintenanceError=false;
        resetWindow=true;
        requests.push_back({Request::Op::Maintenance, {}, {}, 0, 0});
    }
    xTaskNotifyGive(task);
    const uint32_t start=millis();
    while (maintenanceLease.busy() && !maintenanceLease.held() && connected() && millis()-start < 20000) delay(10);
    if (maintenanceLease.cancel()) {
        setPower(true);
        return false;
    }
    return maintenanceLease.held();
}

bool modemUartFault() { return maintenanceError.load(); }

void releaseModem() {
    // Publish the ordinary startup and the handback as one queue operation.
    {
        std::lock_guard<std::mutex> g(mtx);
        requests.push_back({Request::Op::Power, {}, {}, 0, 1});
        maintenanceLease.release();
    }
    xTaskNotifyGive(task);
}

void serviceMute(hal::Xl9555& io) {
    if (!mutePending.load()) return;
    std::lock_guard<std::mutex> g(audioMtx);
    if (mutePending.load() && !callAudioOn && !noteSpeakerOn && muteRetry.due(false, millis()))
        routeSpeaker(io);
}

void speaker(hal::Xl9555& io, bool on) {
    std::lock_guard<std::mutex> g(audioMtx);
    noteSpeakerOn = on;
    if (!callAudioOn) routeSpeaker(io);
}

void drain(std::vector<ModemEvent>& out) {
    std::lock_guard<std::mutex> g(mtx);
    while (!events.empty()) {
        out.push_back(std::move(events.front()));
        events.pop_front();
    }
}

bool dial(const std::string& number) {
    std::string clean;
    if (!modem::validateDialNumber(number,clean) || modem::emergency::known(clean)) return false;
    return push({Request::Op::Dial, std::move(clean), {}, 0, 0});
}
bool dialEmergency(const std::string& number) {
    return modem::emergency::known(number) &&
           push({Request::Op::DialEmergency, number, {}, 0, 0});
}
bool answer() { return pushControl(Request::Op::Answer); }
bool hangUp() { return pushControl(Request::Op::HangUp); }
bool dtmf(char digit) { return pushControl(Request::Op::Dtmf, digit); }
bool setMute(bool mute) { return pushControl(Request::Op::Mute, mute ? 1 : 0); }
bool setVolume(uint8_t level) { return pushControl(Request::Op::Volume, level); }
bool toolLinkIdle() { return toolIdle.load(); }
bool validTool(modem::SimAction action,const std::string& code,const std::string& next) {
    switch (action) {
        case SimAction::RecoverNetwork:
        case SimAction::RadioMode: return next.empty() && (code=="2" || code=="38" ||
            (action==SimAction::RadioMode && code=="13"));
        case SimAction::ScanOperators: return code.empty() && next.empty();
        case SimAction::SelectOperator: return modem::tools::validSelection(code,next);
        case SimAction::AtCommand: return next.empty() && modem::tools::validAt(code);
        default: return false;
    }
}
bool trialGsm(bool manual) {
    const auto op=manual ? Request::Op::TrialManual : Request::Op::TrialGsm;
    return push({op,{},{},trialEpoch.load(),int(SimAction::RadioMode)});
}
void cancelTrialGsm() {
    ++trialEpoch;
    if (task) xTaskNotifyGive(task);
}
bool trialGsmPending() {
    // Both receipt types, a foreign SIM or a storage fault block a new
    // trial and portable snapshots until recovery has been verified.
    return TrialReceipt{}.read({})!=GsmTrial::None;
}
uint32_t trialGsmFlags() {
    return trialFlags.load(std::memory_order_relaxed);
}
int trialCme() { return selectionCme.load(std::memory_order_relaxed); }
uint32_t radioTimeouts() {
    return networkTimeouts.load(std::memory_order_relaxed);
}
bool simService(modem::SimAction action,const std::string& code,const std::string& next){
    if (toolId(action) && !validTool(action,code,next)) return false;
    if (action == modem::SimAction::SetApn && (!next.empty() || !modem::apn::internet(code))) return false;
    if ((action == modem::SimAction::AutoApn || action == modem::SimAction::PppIpv4) &&
        (!code.empty() || !next.empty())) return false;
    return push({Request::Op::SimService,code,next,0,int(action)});
}
bool sendSms(const std::string& number, const std::string& text, uint32_t client_id) {
    return push({Request::Op::Sms, number, text, client_id, 0});
}
bool setPower(bool on) { return pushControl(Request::Op::Power, on ? 1 : 0); }
bool retryPower() {
    if (!task || !off() || !retryAvailable.load() || configuring() || !retryBatteryReady() ||
        !retryAvailable.exchange(false)) return false;
    if (pushControl(Request::Op::RetryPower)) return true;
    retryAvailable=true;
    return false;
}
bool dataStarting() { return preparingData.load(); }
void setDataRecoveryAllowed(bool allowed) { dataRecoveryAllowed = allowed; }
bool dataUp() { return pushControl(Request::Op::DataUp); }
bool dataDown() { return pushControl(Request::Op::DataDown); }
bool pdp(const std::string& apn) {
    // The legacy data DLCI is read-only. All explicit writes, including the
    // developer console, pass the owner checks in FirmwareBackend::simService.
    return apn.empty() && pushControl(Request::Op::Pdp);
}

}

#include "ui/assets/assets.h"
#include "power/WakeStats.h"
#include "ui/I18n.h"
#include <Preferences.h>

#include <Arduino.h>
#include <esp_app_desc.h>
#include <esp_attr.h>
#include <esp_system.h>
#include <esp_chip_info.h>
#include <esp_flash.h>
#include <esp_heap_caps.h>
#include <esp_idf_version.h>
#include <driver/usb_serial_jtag.h>
#include <driver/gpio.h>
#include <hal/usb_serial_jtag_ll.h>
#include <esp_psram.h>
#include <Wire.h>

#include "hal/I2cBus.h"
#include "hal/Charger.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <lvgl.h>

#include "BootScreen.h"
#include "EpdFlush.h"
#include "InputQueue.h"
#include "PointerQueue.h"
#include "TouchKeyFilter.h"
#include "Shell.h"
#include "Theme.h"
#include "app/EpdPanel.h"
#include "app/BasebandService.h"
#include "app/BackupService.h"
#include "app/ModemBackup.h"
#include "usbnet/UsbStorage.h"
#include "usbnet/SerialSession.h"
#include "app/FieldCheck.h"
#include "app/FirmwareBackend.h"
#include "app/DataLink.h"
#include "app/BluetoothChat.h"
#include "app/Mesh.h"
#include "app/PowerLog.h"
#include "app/PowerManager.h"
#include "power/EnergyPolicy.h"
#include "app/RrcConsole.h"
#include "app/Telephony.h"
#include "config/BoardConfig.h"
#include "entropy/EspEntropySource.h"
#include "hal/Keyboard.h"
#include "hal/SideButton.h"
#include "hal/Haptics.h"
#include "hal/Touch.h"
#include "hal/Motion.h"
#include "hal/Xl9555.h"
#include "voice/AudioDevice.h"
#include "voice/VoiceWorker.h"
#include "ratspeak_protocol.h"

// Budget for foreign function calls and their firmware callers.
SET_LOOP_TASK_STACK_SIZE(24576);
#include "app/DisplayHeap.inc"

#if !defined(JACCE_TDECKMAX) || !defined(CONFIG_IDF_TARGET_ESP32S3) || \
    !defined(CONFIG_SPIRAM_MODE_QUAD) || !defined(CONFIG_ESPTOOLPY_FLASHSIZE_16MB)
#error "jacceOS T-Deck MAX requires ESP32-S3, 16 MiB flash and QSPI PSRAM"
#endif
static_assert(MODEM_UART_RX == 11 && MODEM_UART_TX == 10 && MODEM_RI == 7 && MODEM_DTR == 8);
static_assert(XL9555_ADDR == 0x20 && XL9555_MODEM_EN == 0 && XL9555_MODEM_PWRKEY == 8 &&
              XL9555_AUDIO_SEL == 10 && XL9555_AMP_EN == 6);

#ifndef JACCE_VERSION
#define JACCE_VERSION RSDECK_VERSION_STRING
#endif

bool jacceMemoForeground();
void jacceAudioCodecOff();
void jacceAudioCodecService();
void jacceTouchStandby(bool enabled);
bool chargerHiz(bool on);
void usbBusAttach(bool attach);
void jacceSerialAccess(bool enable);
static bool serialAllowed=false, serialBufferReady=false;

namespace jacce::fw::usbserial {
RTC_NOINIT_ATTR volatile Ticket retained;
Session session;
}

// Always detach first. Only the ordinary UI may resume the serial port,
// after boot mode and physical cable checks.
__attribute__((constructor(110))) static void chargeOnlyAtBoot() {
    usbBusAttach(false);
}
void benchStart(uint32_t seconds, bool sleep);
void benchPrintLast();

namespace {

constexpr uint32_t kUiBusyMs = 2000;
SemaphoreHandle_t uiWake = nullptr;
uint32_t uiBusyUntil = 0;
bool uiBusyActive = false;
volatile bool touchMasked = false, bootMasked = false, imuMasked=false;
bool imuReady = false;
bool touchWakeReady = false, bootWakeReady = false;
bool imuPowered = false, imuRailKnown = false;
uint32_t imuRetryAt = 0;
uint32_t uiPasses = 0;
uint8_t uiBusyWhy = 0;

void uiBusy() { uiBusyActive = true; uiBusyUntil = millis() + kUiBusyMs; }
bool inputBusy(uint32_t now) {
    // Expire once. A stale absolute deadline must not become live again
    // after 2^31 ms without input.
    if (uiBusyActive && int32_t(uiBusyUntil - now) <= 0) uiBusyActive = false;
    return uiBusyActive;
}
void uiWakeFromTask() {
    if (uiWake) xSemaphoreGive(uiWake);
}
void IRAM_ATTR uiWakeFromIsr() {
    BaseType_t higher = pdFALSE;
    if (uiWake) xSemaphoreGiveFromISR(uiWake, &higher);
    if (higher == pdTRUE) portYIELD_FROM_ISR();
}
void IRAM_ATTR onTouchInt() {
    jacce::fw::pm::maskFromIsr(TOUCH_INT);
    touchMasked = true;
    uiWakeFromIsr();
}
void IRAM_ATTR onImuInt(){jacce::fw::pm::maskFromIsr(IMU_INT);imuMasked=true;uiWakeFromIsr();}
void IRAM_ATTR onBootInt() {
    jacce::fw::pm::maskFromIsr(BOOT_BUTTON);
    bootMasked = true;
    uiWakeFromIsr();
}

// UI task only. The ISR masks the CPU interrupt, but the independent
// light-sleep wake bit can still reject sleep while the device holds its line active.
struct LevelWakeGuard {
    uint32_t since = 0;
    bool tracking = false, paused = false;

    void service(uint32_t now, uint8_t gpio, bool high, volatile bool& masked) {
        if (!masked) return;
        const auto pin = gpio_num_t(gpio);
        if (digitalRead(gpio) == (high ? HIGH : LOW)) {
            if (!tracking) {
                since = now;
                tracking = true;
            } else if (!paused && now - since >= 250u) {
                paused = gpio_wakeup_disable(pin) == ESP_OK;
                jacce::fw::pm::keepInSleep(gpio, true);
            }
            return;
        }
        tracking = false;
        // The masked pin stays on a bounded recovery path. Retry a
        // failed wake restore before allowing a longer idle deadline.
        if (paused && gpio_wakeup_enable(pin, high ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL) != ESP_OK) return;
        paused = false;
        // A new level may trigger the ISR synchronously on enable.
        masked = false;
        if (!jacce::fw::pm::rearm(gpio, high)) masked = true;
    }
} imuWakeGuard, touchWakeGuard;

void rearmUiWakePins(uint32_t now) {
    touchWakeGuard.service(now, TOUCH_INT, false, touchMasked);
    imuWakeGuard.service(now, IMU_INT, true, imuMasked);
}

constexpr int16_t kW = TFT_WIDTH;
constexpr int16_t kH = TFT_HEIGHT;

jacce::fw::EpdPanel panel(kW, kH);
jacce::fw::FirmwareBackend backend;
uint8_t* ink = nullptr;
jacce::hal::Xl9555 expander;
jacce::hal::Keyboard keyboard;
jacce::hal::Touch touch;
jacce::hal::Haptics haptics;
jacce::hal::TouchReport lastTouch;
jacce::ui::PointerQueue pointerQueue;
bool renderSoon=false;
void touchClick();
jacce::ui::InputQueue input;
jacce::entropy::EspEntropySource entropySource;
jacce::entropy::Entropy entropy(entropySource);

void seedEntropy() {
    const uint32_t t0 = millis();
    const auto st = entropy.seed();
    if (st == jacce::entropy::Entropy::Status::Ok) {
        jacce::entropy::setGlobal(&entropy);
        Serial.printf("[rng] seeded: %lu samples + 1024 start-up, RCT cutoff %lu, APT cutoff %lu, %lu ms\n",
                      (unsigned long)entropy.samplesPerSeed(), (unsigned long)entropy.health().rctCutoff(),
                      (unsigned long)entropy.health().aptCutoff(), (unsigned long)(millis() - t0));
    } else {

        Serial.printf("[rng] FAILED (status %d): no key material can be generated\n", int(st));
    }
}

void printBuildInfo() {
    const esp_app_desc_t* app = esp_app_get_description();
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    uint32_t flash_bytes = 0;
    esp_flash_get_size(nullptr, &flash_bytes);
    Serial.println("[boot] T-Deck MAX " BOARD_PROFILE_ID);
    Serial.printf("[boot] jacceOS %s (%s), built %s %s\n", JACCE_VERSION, app->version, app->date, app->time);
    Serial.printf("[boot] ESP-IDF %s, Arduino %d.%d.%d\n", esp_get_idf_version(), ESP_ARDUINO_VERSION_MAJOR,
                  ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH);
    Serial.printf("[boot] chip ESP32-S3 rev v%d.%d, %d cores\n", chip.revision / 100, chip.revision % 100,
                  chip.cores);
    Serial.printf("[boot] flash %lu MB (expected 16)\n", (unsigned long)(flash_bytes / (1024 * 1024)));
    Serial.printf("[boot] PSRAM %u KB (expected 8192, QSPI)\n", (unsigned)(esp_psram_get_size() / 1024));
}

void checkProtocolCore() {
    Serial.printf("[rns] core %s\n", rs_handheld_rns_version());
    rs_handheld_rns_t* ctx = nullptr;
    const rs_handheld_status_t st = rs_handheld_rns_init(&ctx);
    if (st != RS_HANDHELD_OK || ctx == nullptr) {
        Serial.printf("[rns] init failed: status %d\n", (int)st);
        return;
    }

    Serial.printf("[rns] context ok, status %d (expected 4 = not ready)\n", (int)rs_handheld_rns_status(ctx));
    rs_handheld_rns_shutdown(ctx);
}

void flushCb(lv_disp_drv_t* drv, const lv_area_t*, lv_color_t* color_p) {
    if (lv_disp_flush_is_last(drv)) panel.setFrame(ink, jacce::ui::copyRedrawnAreas(color_p, ink, kW, kH), millis());
    lv_disp_flush_ready(drv);
}

void keypadRead(lv_indev_drv_t*, lv_indev_data_t* data) {
    static uint32_t last = 0;
    static bool release_pending = false;
    if (release_pending) {
        data->key = last;
        data->state = LV_INDEV_STATE_RELEASED;
        release_pending = false;
    } else if (input.nextForLvgl(last)) {
        data->key = last;
        data->state = LV_INDEV_STATE_PRESSED;
        release_pending = true;
    } else {
        data->key = last;
        data->state = LV_INDEV_STATE_RELEASED;
    }
    data->continue_reading = release_pending;
}

void pointerRead(lv_indev_drv_t*,lv_indev_data_t* data) {
    bool more=false;
    const auto sample=pointerQueue.read(more);
    data->point.x=lv_coord_t(sample.x<kW?sample.x:kW-1);
    data->point.y=lv_coord_t(sample.y<kH?sample.y:kH-1);
    data->state=sample.down?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
    data->continue_reading=more;
}

void pollTouch() {

    static jacce::ui::TouchKeyFilter keys;
    static bool ignoredDown=false;
    jacce::hal::TouchReport r;
    bool any = false;
    // Bound a burst even if a failed acknowledgement repeats a valid frame.
    for (unsigned n = 0; n < 8 && touch.poll(r); ++n) {
        any = true;
        const uint32_t now = millis();
        if (r.key) {
            const uint8_t id = r.key_id > 2 ? 2 : r.key_id;
            const bool was = keys.held(id);
            const bool act = keys.key(id, r.key_down, now);
            if (was == r.key_down || jacce::ui::shell::keysPaused()) continue;
            uiBusy();
            jacce::ui::shell::activity();
            Serial.printf("[touch] key id %u %s%s\n", unsigned(r.key_id), r.key_down ? "down" : "up",
                              r.key_down && !act ? " (ignored: same press)" : "");
            if (act) { jacce::ui::shell::userInput(); touchClick(); input.touch(id); }
            continue;
        }
        keys.other(now);
        // Keep real releases, but an empty idle frame is not user input.
        if (!r.down && !lastTouch.down && !ignoredDown) continue;
        const bool firstDown=r.down && !lastTouch.down;
        bool ignored=false;
        const bool captured=jacce::ui::shell::pointerSample(r.x,r.y,r.down,&ignored);
        ignoredDown=ignored && r.down;
        if (ignored) {
            lastTouch.down=false;
            continue;
        }
        uiBusy();
        jacce::ui::shell::activity();
        if (firstDown || (!captured && (r.down!=lastTouch.down || r.x!=lastTouch.x || r.y!=lastTouch.y))) {
            jacce::ui::shell::userInput();
            if(firstDown && (captured || !jacce::ui::shell::keysPaused())) touchClick();
        }
        // Never replay the tail of a completed swipe on the PIN keyboard.
        if(!captured) pointerQueue.push(r.x,r.y,r.down,!jacce::ui::shell::ownerUnlocked());
        lastTouch=r;
        // The controller has delivered its wake report. Resume normal
        // scanning before waiting for a second sample or a UI timer.
        if (firstDown) jacceTouchStandby(false);
    }

    if (!any && keys.idle(millis()) && (lastTouch.down || ignoredDown)) {
        ignoredDown=false;
        lastTouch.down=false;
        // Silence is not a confirmed lift. Cancel a captured SOS action.
        if(!jacce::ui::shell::pointerSample(-1,-1,false)){
            pointerQueue.push(lastTouch.x,lastTouch.y,false);
            jacce::ui::shell::userInput();
        }
    }
}

void pollKeyboard() {
    namespace shell=jacce::ui::shell;
    static uint32_t seen=0;
    bool any=false;
    if (shell::keysPaused()) {
        // Service the non-task fallback, never deliver a stale modifier.
        keyboard.poll();
        seen=keyboard.pressSequence();
        return;
    }
    while (const uint32_t k = keyboard.poll()) {
        any=true;uiBusy();
        const bool silenced=shell::running()&&shell::backend().silenceAlert();
        if(!silenced)touchClick();
        if(silenced&&shell::model().call.state==jacce::model::CallState::Incoming)continue;
        auto key=k;
        if(k & shell::kTerminalChord) {
            key=k & ~shell::kTerminalChord;
            const char* app=shell::currentAppId();
            if(!strcmp(app,"bitchr") || !strcmp(app,"bitchx")) {
                if(key==',') key=14; // Alt+Sym+N
                else if(key=='@') key=16; // Alt+Sym+P
                else if(key==' ') key=LV_KEY_NEXT;
                else if((key>='1' && key<='9') || key=='-' || key=='+' || key=='"' ||
                    (!strcmp(app,"bitchx") && key<128 && std::strchr("#()_:;'?!./*",int(key)))) key=k;
            }
        }
        input.key(key);
    }
    const uint32_t seq=keyboard.pressSequence();
    if(seq!=seen){seen=seq;uiBusy();if(!any&&shell::running())shell::backend().silenceAlert();}
}

void syncLockInput() {
    static bool paused=false;
    const bool next=jacce::ui::shell::keysPaused();
    if (next==paused) return;
    paused=next;
    keyboard.setPaused(paused);
    if (paused) {
        input.clear();
        pointerQueue={};
        uiBusyActive=false;
    }
}

void pumpInput() {
    namespace shell = jacce::ui::shell;
    input.pump([](uint32_t k) { return shell::running() && shell::key(k); },
               [](uint8_t id) {
                   using K = shell::TouchKey;
                   if (shell::running()) shell::touchKey(id == 0 ? K::Left : id == 1 ? K::Center : K::Right);
               });
}

}

bool jacceKeyHeld(char c){return keyboard.held(c);}
void jacceAudioSpeaker(bool on) { jacce::fw::phone::speaker(expander, on); }

void jacceLoraAntenna(bool external) {
    static int applied = -1;
    if (applied == int(external)) return;
    if (expander.set(XL9555_LORA_SEL, !external)) applied = int(external);
    Serial.printf("[lora] antenna %s%s\n", external ? "external (SMA)" : "internal", applied == int(external) ? "" : " FAILED");
}

void jacceTouchStandby(bool enabled) {
    // Touch::begin leaves a ready controller in normal mode. A failed
    // transfer makes its state uncertain, even if the request reverses.
    static bool target = false;
    static uint8_t failures = 0;
    static uint32_t lastTry = 0;
    // A masked IRQ alone may still be an unread report. Once pollTouch
    // has read a press, keep active scanning until the gesture ends.
    if (lastTouch.down) enabled=false;
    if ((enabled == target && !failures) || !touch.ready() || (touchMasked && !lastTouch.down)) return;
    const uint32_t now = millis();
    if (enabled == target) {
        // Only back off persistent standby faults. Restore active scanning
        // immediately on unlock and keep its one-second recovery cadence.
        const unsigned shift = enabled && failures > 2 ? failures - 2 : 0;
        if (now - lastTry < (1000u << shift)) return;
    } else {
        target = enabled;
        failures = 0;
    }
    lastTry = now;
    if (touch.lowPowerScan(enabled)) failures = 0;
    else if (failures < 5) ++failures;
}

bool jacceGnssPower(bool on) {
    if (!on) pinMode(GPS_TX, INPUT);

    jacce::fw::pm::keepInSleep(GPS_RX, on);
    jacce::fw::pm::keepInSleep(GPS_TX, on);
    constexpr uint16_t bit = 1u << XL9555_GPS_EN;
    uint16_t out, cfg;
    return expander.set(XL9555_GPS_EN, on) && expander.readOutputs(out) &&
           expander.readConfig(cfg) && !(cfg & bit) && bool(out & bit) == on;
}

// Runs on the UI task, the sole owner of the sensor and its FIFO.
void jacceMotionEnabled(bool enabled) {
    using namespace jacce;
    if (imuRailKnown && enabled == imuReady && enabled == imuPowered) return;
    if (!enabled && imuReady) {
        fw::pm::wakeDetach(IMU_INT);
        imuWakeGuard = {};
        imuMasked = false;
        hal::motion::end();
        imuReady = false;
        imuRetryAt = 0;
    }
    const uint32_t now = millis();
    if (imuRetryAt && int32_t(now - imuRetryAt) < 0) return;
    imuRetryAt = 0;
    if (!imuRailKnown || enabled != imuPowered) {
        imuRailKnown = expander.set(XL9555_IMU_1V8_EN, enabled);
        if (!imuRailKnown) {
            imuRetryAt = now + 1000;
            return;
        }
        imuPowered = enabled;
        if (enabled) delay(50);
    }
    if (!enabled) return;
    imuReady = hal::motion::begin();
    if (imuReady) fw::pm::wakeAttach(IMU_INT, true, onImuInt);
    else {
        // Do not keep a failed sensor powered between retries.
        imuRailKnown = expander.set(XL9555_IMU_1V8_EN, false);
        if (imuRailKnown) imuPowered = false;
        imuRetryAt = millis() + 10000;
    }
}

uint32_t jacceEpdRefreshes() { return panel.policy().partialCount() + panel.policy().fullCount(); }
uint16_t jacceRails() { return expander.outputs(); }

namespace {
bool serviceRequested = false, serviceCard = false;
bool storageRequested = false;
bool backupRequested = false;
uint8_t shutdownKind = 0;
uint32_t shutdownAt = 0;
}
bool jacceBackupAllowed() {
    return !shutdownKind && !serviceRequested && !storageRequested;
}
bool jacceRequestStorage() {
    if (!jacceBackupAllowed() || jacce::fw::backup::pending()) return false;
    storageRequested=true;
    return true;
}
bool jacceRequestService(bool staged) {
    if (!jacceBackupAllowed() || jacce::fw::backup::pending()) return false;
    if (staged) {
        if (!jacce::fw::baseband::ota::select()) return false;
    } else if (!serialAllowed || !serialBufferReady || !usb_serial_jtag_is_connected()) return false;
    serviceCard = staged;
    serviceRequested = true;
    return true;
}
void jacceShutdown(bool off, bool ready) {
    if (!shutdownKind) shutdownAt = millis() + 8000;
    shutdownKind = off ? 2 : 1;
    if (ready) shutdownAt = millis();
}
void jacceRestartForBackup() {
    backupRequested=true;
    jacceShutdown(false,true);
}

namespace {
bool hapticPlaying = false;
bool alertVibrating=false;
void touchClick() {

    if(jacce::ui::shell::menuAudioAllowed()&&jacce::ui::shell::model().settings.key_sound)jacce::ui::shell::backend().gameSound(4);
    if(haptics.ready() && !hapticPlaying && !alertVibrating && jacce::ui::shell::running() &&
       jacce::ui::shell::model().settings.touch_feedback)
        hapticPlaying=haptics.play(jacce::hal::Haptics::StrongClick);
}
}
void jacceVibrationEnabled(bool enabled) {
    if (!enabled) hapticPlaying = alertVibrating = false;
    haptics.configure(expander, enabled);
}
void jacceAlertVibration(bool on) {
    hapticPlaying = false;
    alertVibrating = on && haptics.pulse(true);
    if (!on) haptics.stop();
}
void jacceHaptic(uint8_t effect) { if(!haptics.ready())return; hapticPlaying = haptics.play(effect) || hapticPlaying; }
void jacceAudioSlotEnergy(double& left, double& right);
uint8_t jacceAudioEffectiveMaster();

namespace {

void audioTest() {
    handheld::voice::AudioDevice dev;
    if (!dev.prepare(30, true)) {
        Serial.println("[audio] ES8311 capture did not start");
        return;
    }
    int16_t pcm[160];
    int64_t sum = 0, sq = 0;
    int peak = 0;
    size_t n = 0, chunks = 0;
    const uint32_t t0 = millis();
    for (int i = 0; i < 100; ++i) {
        if (dev.read(pcm, 160) != 160) continue;
        ++chunks;
        for (int16_t v : pcm) {
            sum += v;
            sq += int64_t(v) * v;
            peak = std::max(peak, std::abs(int(v)));
            ++n;
        }
    }
    const double mean = n ? double(sum) / n : 0, rms = n ? std::sqrt(double(sq) / n - mean * mean) : 0;
    Serial.printf("[audio] mic: %u/100 chunks in %lu ms (expect ~2000), RMS %.1f, peak %d, DC %.1f (8 kHz, 16 bit)\n",
                  unsigned(chunks), (unsigned long)(millis() - t0), rms, peak, mean);
    double l = 0, r = 0;
    jacceAudioSlotEnergy(l, r);
    Serial.printf("[audio] slot RMS left %.1f right %.1f (16 kHz)\n", std::sqrt(l / 32000.0), std::sqrt(r / 32000.0));
    const uint8_t level = jacceAudioEffectiveMaster();
    if (level == 0) {
        Serial.println("[audio] tone skipped (muted or zero master volume)");
        dev.end();
        return;
    }
    if (!dev.capture(false)) {
        Serial.println("[audio] ES8311 playback did not start");
        dev.end();
        return;
    }
    unsigned written = 0;
    for (int i = 0; i < 20; ++i) {
        for (int k = 0; k < 160; ++k) pcm[k] = int16_t(8000 * std::sin(2 * M_PI * 1000.0 * (i * 160 + k) / 8000.0));
        if (dev.write(pcm, 160) != 160) break;
        ++written;
    }
    const bool drained = dev.drain();
    dev.end();
    Serial.printf("[audio] tone 1 kHz: master %u, I2S %u/20, drain %s, audible output unverified\n",
                  unsigned(level), written, drained ? "OK" : "failed");
}

#if JACCE_ENABLE_DEV_CONSOLE
void pollConsole(bool unlocked) {
    static char line[201];
    static size_t len = 0;
    if (!unlocked) {
        len = 0;
        for (unsigned i=0; i<256 && Serial.available(); ++i) Serial.read();
        return;
    }
    while (Serial.available()) {
        uiBusy();
        const char c = char(Serial.read());
        if (c == '\r' || c == '\n') {
            line[len] = 0;
            if (!len) {
            } else if (!std::strcmp(line, "power")) {
                jacce::fw::powerlog::print();
                Serial.printf("[pwr] UI loop: %lu passes since the last look, short pace for: %02x (1 input, 2 voice "
                              "note, 4 touch down, 8 panel, 10 touch INT, 20 BOOT)\n",
                              (unsigned long)uiPasses, unsigned(uiBusyWhy));
                uiPasses = 0;
                uiBusyWhy = 0;
                benchPrintLast();
            } else if (!std::strcmp(line, "power why")) {
                jacce::fw::pm::printWhyAwake();
            } else if (!std::strcmp(line, "power tasks")) {
                jacce::fw::pm::printTasks(5000);
            } else if (!std::strcmp(line, "power trysleep")) {
                jacce::fw::pm::trySleep(200);
            } else if (!std::strcmp(line, "power flush")) {
                jacce::fw::powerlog::flush();
                jacce::fw::powerlog::print();
            } else if (!std::strncmp(line, "power log", 9)) {
                jacce::fw::powerlog::tail(line[9] ? size_t(std::atoi(line + 9)) : 10);
            } else if (!std::strcmp(line, "power sleep on") || !std::strcmp(line, "power sleep off")) {

                jacce::fw::pm::setLightSleep(line[13] == 'n', true);
                jacce::fw::powerlog::print();
            } else if (!std::strcmp(line, "touch lp on") || !std::strcmp(line, "touch lp off")) {

                const bool on = line[10] == 'n';
                Serial.printf("[touch] low-power scan %s: %s\n", on ? "on" : "off",
                              touch.lowPowerScan(on) ? "sent" : "NOT acknowledged");
            } else if (!std::strcmp(line, "rail imu on") || !std::strcmp(line, "rail imu off")) {

                const bool on = line[10] == 'n';
                jacceMotionEnabled(on);
                delay(50);
                Serial.printf("[io] IMU 1.8 V rail %s; I2C answers:", on ? "on" : "off");
                for (const uint8_t a : {uint8_t(ES8311_I2C_ADDR), uint8_t(TOUCH_I2C_ADDR_1), uint8_t(XL9555_ADDR),
                                        uint8_t(IMU_I2C_ADDR), uint8_t(KB_I2C_ADDR), uint8_t(FUEL_GAUGE_ADDR),
                                        uint8_t(HAPTIC_I2C_ADDR), uint8_t(CHARGER_ADDR_SY6970)}) {
                    const jacce::hal::I2cGuard i2c;
                    Wire.beginTransmission(a);
                    Serial.printf(" %02X=%s", a, Wire.endTransmission() == 0 ? "yes" : "no");
                }
                Serial.println();
            } else if (!std::strcmp(line, "power floor 40") || !std::strcmp(line, "power floor 80")) {
                jacce::fw::pm::setCpuFloor(uint16_t(std::atoi(line + 12)));
                jacce::fw::powerlog::print();
            } else if (!std::strncmp(line, "power bench ", 12)) {

                benchStart(uint32_t(std::atoi(line + 12)), std::strstr(line + 12, "sleep") != nullptr);
            } else if (!std::strcmp(line, "lte up")) {
                backend.consoleData(true);
            } else if (!std::strcmp(line, "apn")) {
                if (jacce::ui::shell::ownerUnlocked()) jacce::fw::phone::pdp("");
            } else if (!std::strncmp(line, "apn ", 4)) {
                if (!backend.simService(jacce::modem::SimAction::SetApn, line + 4, {}))
                    Serial.println("[lte] invalid APN or modem busy");
            } else if (!std::strcmp(line, "antenna internal") || !std::strcmp(line, "antenna external")) {

                jacceLoraAntenna(line[8] == 'e');
            } else if (!std::strcmp(line, "lte down")) {
                backend.consoleData(false);
            } else if (!std::strncmp(line, "ifac ", 5)) {

                char which[8] = {}, name[65] = {}, pass[65] = {};
                const int n = std::sscanf(line + 5, "%7s %64s %64s", which, name, pass);
                const bool lora = !std::strcmp(which, "lora"), hub = !std::strcmp(which, "hub");
                const bool off = n == 2 && !std::strcmp(name, "off");
                if ((!lora && !hub) || (n != 3 && !off)) {
                    Serial.println(TR("[rns] usage: ifac <lora|hub> <network_name> <passphrase> | ifac <lora|hub> off"));
                } else {
                    auto& st = jacce::ui::shell::model().settings;
                    jacce::model::Ifac& f = lora ? st.lora_ifac : st.hub_ifac;
                    f = off ? jacce::model::Ifac{} : jacce::model::Ifac{name, pass};
                    jacce::ui::shell::settingsChanged();
                    Serial.printf("[rns] IFAC for %s %s (saved, applied live)\n", lora ? "LoRa" : "the hub",
                                  off ? "removed" : "set");
                }
                std::memset(line, 0, sizeof line);
                std::memset(pass, 0, sizeof pass);
            } else if (!std::strncmp(line, "hub ", 4)) {

                char host[128];
                unsigned port = 0;
                if (std::sscanf(line + 4, "%127s %u", host, &port) != 2 || !port || port > 65535) {
                    Serial.println(TR("[lte] usage: hub <host> <port>"));
                } else {
                    auto& st = jacce::ui::shell::model().settings;
                    st.hub_host = host;
                    st.hub_port = uint16_t(port);
                    jacce::ui::shell::settingsChanged();
                    Serial.println("[net] hub saved, applied live");
                }
            } else if ((!std::strncmp(line, "rrc connect ", 12) && std::strlen(line) == 12 + 32) ||
                       !std::strcmp(line, "rrc off")) {

                backend.rrcConnect(line[4] == 'c' ? std::string(line + 12) : std::string());
                Serial.println(line[4] == 'c' ? "[rrc] connect" : "[rrc] off");
            } else if (!std::strncmp(line, "memo ", 5) && std::strlen(line) == 5 + 32) {
                backend.startMemo(backend.openConversation(jacce::model::Kind::Lxmf, line + 5, ""));
            } else if (!std::strcmp(line, "inbox")) {

                auto& m = jacce::ui::shell::model();
                const jacce::model::Conversation* top = nullptr;
                for (const auto& c : m.conversations) {
                    Serial.printf("[inbox] #%lu %s \"%s\" %s, %u unread, %u loaded\n", (unsigned long)c.id,
                                  c.kind == jacce::model::Kind::Lxmf ? "LXMF" : "SMS", c.title.c_str(),
                                  c.address.c_str(), unsigned(c.unread), unsigned(c.messages.size()));
                    if (c.kind == jacce::model::Kind::Lxmf && (!top || c.unread > top->unread)) top = &c;
                }
                if (top) backend.openConversation(top->kind, top->address, top->title);
                Serial.printf("[inbox] %u conversations%s\n", unsigned(m.conversations.size()),
                              top ? "; loading the top one, then: read" : "");
            } else if (!std::strcmp(line, "read")) {

                for (const auto& c : jacce::ui::shell::model().conversations) {
                    if (c.messages.size() < 2 && !c.unread) continue;
                    Serial.printf("[read] %s (%s)\n", c.title.c_str(), c.address.c_str());
                    for (const auto& msg : c.messages)
                        Serial.printf("[read]   %s t=%lld state=%d: %s\n", msg.outgoing ? "out" : "in ",
                                      (long long)msg.time, int(msg.state), msg.text.c_str());
                }
            } else if (!std::strcmp(line, "memo discard")) {
                backend.stopMemo(false);
            } else if (!std::strcmp(line, "memo send")) {
                backend.stopMemo(true);
            } else if (!std::strcmp(line, "haptic")) {

                const uint32_t t0 = millis();
                const bool started = haptics.play(jacce::hal::Haptics::StrongBuzz);
                bool seenBusy = false;
                while (millis() - t0 < 2000) {
                    const bool b = haptics.busy();
                    seenBusy |= b;
                    if (!b && millis() - t0 > 20) break;
                    delay(5);
                }
                Serial.printf("[haptic] effect started %d, GO seen set %d, cleared after %lu ms\n", started, seenBusy,
                              (unsigned long)(millis() - t0));
            } else if (!std::strcmp(line, "audio")) {
                audioTest();
            } else if (!std::strncmp(line, "wifi add ", 9)) {

                const char* p = line + 9;
                std::string ssid, pass;
                if (*p == '"') {
                    const char* e = std::strchr(p + 1, '"');
                    if (e) {
                        ssid.assign(p + 1, e);
                        p = e + 1;
                    }
                } else {
                    const char* e = std::strchr(p, ' ');
                    ssid.assign(p, e ? e : p + std::strlen(p));
                    p = e ? e : p + std::strlen(p);
                }
                while (*p == ' ') ++p;
                pass = p;
                if (ssid.empty() || ssid.size() > 32 || pass.size() > 63 || (!pass.empty() && pass.size() < 8)) {
                    Serial.println(TR("[wifi] usage: wifi add \"<name>\" <password> (name 1-32, password 8-63 or none)"));
                } else {
                    auto& st = jacce::ui::shell::model().settings;
                    auto& nets = st.wifi_networks;
                    nets.erase(std::remove_if(nets.begin(), nets.end(),
                                              [&](const jacce::model::WifiNetwork& w) { return w.ssid == ssid; }),
                               nets.end());
                    jacce::model::WifiNetwork w;
                    w.ssid = ssid;
                    w.password = pass;
                    nets.insert(nets.begin(), w);
                    if (nets.size() > 8) nets.resize(8);
                    st.wifi_on = true;
                    jacce::ui::shell::settingsChanged();
                    Serial.printf("[wifi] network saved on top (%u saved), Wi-Fi on\n", unsigned(nets.size()));
                }
                std::fill(pass.begin(), pass.end(), '\0');
                std::memset(line, 0, sizeof line);
            } else if (!std::strcmp(line, "wifi on") || !std::strcmp(line, "wifi off")) {
                jacce::ui::shell::model().settings.wifi_on = line[6] == 'n';
                jacce::ui::shell::settingsChanged();
                Serial.printf("[wifi] %s (saved)\n", line[6] == 'n' ? "on" : "off");
            } else if (!std::strcmp(line, "wifi scan")) {
                backend.wifiScan();
            } else if (!std::strcmp(line, "wifi")) {

                const auto& st = jacce::ui::shell::model().status;
                static const char* kState[] = {"off", "joining", "connected", "no network"};
                static const char* kUp[] = {"none", "Wi-Fi", "LTE"};
                Serial.printf("[wifi] %s, RSSI %d dBm, saved networks %u; uplink %s, hub %s\n",
                              kState[uint8_t(st.wifi) & 3], int(st.wifi_rssi),
                              unsigned(jacce::ui::shell::model().settings.wifi_networks.size()),
                              kUp[uint8_t(st.uplink) % 3], st.hub_up ? "connected" : "not connected");
                Serial.printf("[mem] internal free %u, largest block %u, minimum ever %u\n",
                              unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                              unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                              unsigned(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
            } else if (!std::strcmp(line, "lte")) {
                Serial.printf("[lte] data link state %d (0 down, 1 starting, 2 up, 3 failed)\n",
                              int(jacce::fw::datalink::state()));
            } else if (!jacce::fw::mesh::command(line) && !jacce::fw::rrc::command(line)) {
                Serial.println(TR("[con] commands: mesh, announce, nodes, prop, send <hex> <text>, rrc, hub, ifac, wifi [scan|on|off|add \"<name>\" <password>], gps, lte, lte up, lte down, apn [name], audio, haptic, inbox, read"));
            }
            len = 0;
        } else if (len < sizeof(line) - 1) {
            line[len++] = c;
        }
    }
}
#endif

void requestFullRefresh() { renderSoon=true;panel.requestFull(millis()); }
void typing() { renderSoon=true;panel.typing(millis()); }
void interaction() { renderSoon=true;panel.interaction(millis()); }
void keepMemoAlive() {
    if (::jacceMemoForeground()) handheld::voice::VoiceWorker::keepInputAlive();
}

// Retained diagnostic words only. No user data, flash writes or USB access.
// Word 0 is the latest stage. Word 1 preserves the preceding failed boot.
// Word 2 holds its reset reason. Inspect via the ROM loader after a fault.
RTC_NOINIT_ATTR volatile uint32_t jacceBootTrace[3];
constexpr uint32_t kBootTag = 0x4a430000u;
static inline void bootStage(unsigned n) {
    jacceBootTrace[0] = kBootTag | n;
    jacce::ui::tasks::memoryStage(n);
}
static bool displayReady = false;

bool startDisplay() {
    bootStage(5);
    const size_t px = size_t(kW) * kH;
    ink = static_cast<uint8_t*>(heap_caps_malloc(px, MALLOC_CAP_SPIRAM));
    if (!ink) {
        Serial.println("[ui] cannot allocate the frame buffers in PSRAM; UI not started");
        return false;
    }
    if (!jacce_ink_assets_init(ink, px) || !jacce_images_init()) {
        heap_caps_free(ink);
        ink = nullptr;
        Serial.println("[ui] native bitmap asset integrity/allocation failure");
        return false;
    }
    bootStage(6);
    jacce::ui::tasks::init();
    lv_init();

    static lv_disp_draw_buf_t draw_buf;
    auto* buf = static_cast<lv_color_t*>(heap_caps_malloc(px * sizeof(lv_color_t), MALLOC_CAP_SPIRAM));
    if (!buf) {
        heap_caps_free(ink);
        ink = nullptr;
        Serial.println("[ui] cannot allocate the frame buffers in PSRAM; UI not started");
        return false;
    }
    lv_disp_draw_buf_init(&draw_buf, buf, nullptr, px);

    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = kW;
    disp_drv.ver_res = kH;
    disp_drv.flush_cb = flushCb;
    disp_drv.draw_buf = &draw_buf;
    disp_drv.direct_mode = 1;
    lv_disp_t* disp = lv_disp_drv_register(&disp_drv);
    if (!disp) {
        heap_caps_free(buf);
        heap_caps_free(ink);
        ink = nullptr;
        return false;
    }
    bootStage(7);
    jacce::ui::theme::init(disp);

    panel.requestFull(millis());
    return true;
}

void pumpDisplay() {
    const uint32_t t0 = millis();
    do {
        lv_timer_handler();
        panel.tick(millis());
        delay(10);
    } while (!panel.idle(millis()) && millis() - t0 < 3000);
}

void startShell() {
    static lv_indev_drv_t key_drv;
    lv_indev_drv_init(&key_drv);
    key_drv.type = LV_INDEV_TYPE_KEYPAD;
    key_drv.read_cb = keypadRead;
    lv_indev_t* keypad = lv_indev_drv_register(&key_drv);

    static lv_indev_drv_t ptr_drv;
    lv_indev_drv_init(&ptr_drv);
    ptr_drv.type = LV_INDEV_TYPE_POINTER;
    ptr_drv.read_cb = pointerRead;
    lv_indev_drv_register(&ptr_drv);

    jacce::ui::shell::Hooks hooks;
    hooks.request_full_refresh = requestFullRefresh;
    hooks.transition=[](bool game){panel.transition(millis(),game);};
        hooks.arcade=[](bool on){panel.arcade(on);};
    hooks.typing = typing;
    hooks.interaction = interaction;
    hooks.slideAccepted = touchClick;
    jacce::ui::shell::Options so;

    so.start_locked = true;
    so.auto_lock = true;
    so.version = "jacceOS " JACCE_VERSION " Energy";
    jacce::ui::shell::start(backend, keypad, hooks, so);
    Serial.println("[ui] shell started");
}

}

void setup() {
    const auto reason = esp_reset_reason();
    const auto last = jacceBootTrace[0];
    if (reason == ESP_RST_POWERON || (last & 0xffff0000u) != kBootTag) {
        jacceBootTrace[1] = 0;
        jacceBootTrace[2] = 0;
    } else {
        jacceBootTrace[1] = last;
        jacceBootTrace[2] = static_cast<uint32_t>(reason);
    }
    bootStage(1);

    usbBusAttach(false);
    const bool backupMode = jacce::fw::backup::consume();
    const bool storageMode = jacce::fw::drives::consume() && !backupMode;
    namespace us = jacce::fw::usbserial;
    us::session.boot(us::retained, !backupMode && !storageMode &&
        (reason == ESP_RST_SW || reason == ESP_RST_USB));
    jacce::fw::field::boot(us::session.pending());
    jacce::fw::baseband::protect();
    bootStage(2);
    jacce::fw::pm::init();
    delay(1500);
    printBuildInfo();
    seedEntropy();
    bootStage(3);
    checkProtocolCore();

    Wire.begin(I2C_SDA, I2C_SCL, I2C_FREQUENCY);
    const bool enablePhone = jacce::fw::phone::wantedAtBoot(storageMode || backupMode);
    // The GNSS UART must be high impedance before clearing P02, including
    // service boots and early returns that never start the mesh task.
    pinMode(GPS_TX, INPUT);
    bool needMotion = !storageMode && !backupMode;
    if (needMotion) {
        Preferences motionPrefs;
        if (motionPrefs.begin("jacce_ui", true)) {
            needMotion = jacce::power::motionRequired(motionPrefs.getBool("steps_on", true),
                motionPrefs.getBool("motion_wake", true), motionPrefs.getBool("fall_on", false));
            motionPrefs.end();
        }
    }
    const bool io = jacce::hal::expanderSafeDefaults(expander, enablePhone, needMotion);
    imuRailKnown = io;
    imuPowered = io && needMotion;
    Serial.printf("[io] XL9555 safe defaults %s\n", io ? "applied" : "FAILED");
    delay(50);
    chargerHiz(false);
    // A transient I2C error is not proof of detach. Never accept unknown VBUS.
    if (us::session.pending()) {
        int cable = jacceUsbStatus(false);
        if (cable < 0) cable = jacceUsbStatus(false);
        if (cable != 1) us::session.stop(us::retained);
    }
    jacceAudioCodecOff();

    {Preferences prefs;if(prefs.begin("jacce_ui",true)){
        const bool prepareBt=prefs.getBool("bt_on",false)&&!prefs.getBool("silence",false);prefs.end();
        if(!storageMode && !backupMode && prepareBt){jacce::fw::pm::hold(jacce::fw::pm::Hold::Bluetooth,true);jacce::fw::btchat::prepare();jacce::fw::pm::hold(jacce::fw::pm::Hold::Bluetooth,false);}
    }}
    bootStage(4);
    const bool panelReady = panel.begin();
    const bool ui = startDisplay();
    displayReady = ui;
    if (!ui) bootStage(0x80 | (jacceBootTrace[0] & 0x7f));

    {Preferences prefs;if(prefs.begin("jacce_ui",true)){
        jacce::i18n::select(jacce::i18n::valid(prefs.getUChar("language",0)));jacce::ui::displayInverted=prefs.getBool("invert",false);prefs.end();
    }else jacce::i18n::select(jacce::i18n::Language::English);}
    if (backupMode) {
        jacce::fw::backup::run(pumpDisplay,io && ui && panelReady);
        esp_restart();
    }
    if (storageMode) {
        if (io && ui && panelReady) {
            jacce::fw::drives::run([]() {
                pumpDisplay();
                return panel.idle(millis());
            });
        }
        esp_restart();
    }
    using jacce::ui::boot::StageResult;
    static const char* const kStages[] = {"I/O expander", "Keyboard & touch", "Mesh (LoRa, Reticulum)", "Modem"};
    if (ui) {
        bootStage(8);
        jacce::ui::boot::show(kStages, 4, "jacceOS " JACCE_VERSION);
        jacce::ui::boot::stageBegin(0);
        jacce::ui::boot::stageEnd(0, io ? StageResult::Ok : StageResult::Failed, io ? nullptr : "XL9555 not found");
    }
    auto begin = [ui](uint8_t i) {
        if (!ui) return;
        jacce::ui::boot::stageBegin(i);
        pumpDisplay();
    };
    auto end = [ui](uint8_t i, bool ok, const char* why) {
        if (ui) jacce::ui::boot::stageEnd(i, ok ? StageResult::Ok : StageResult::Failed, ok ? nullptr : why);
    };

    bootStage(9);
    begin(1);
    uiWake = xSemaphoreCreateBinary();
    keyboard.onKeys(uiWakeFromTask);
    const bool kbd = keyboard.begin();
    Serial.printf("[kbd] TCA8418 %s\n", kbd ? "ready" : "not found");
    touch.begin(expander);

    touchWakeReady = touch.ready() && jacce::fw::pm::wakeAttach(TOUCH_INT, false, onTouchInt);
    jacce::hal::motion::restoreSteps();
    jacceMotionEnabled(needMotion);
    end(1, kbd, "keyboard not found");

    bootStage(10);
    begin(2);
    const bool mesh = jacce::fw::mesh::begin(uiWakeFromTask);
    if (mesh) jacce::fw::drives::mountInternal();
    if (!mesh) Serial.println("[mesh] not running");
    end(2, mesh, "mesh not running");

    bootStage(11);
    begin(3);
    jacce::fw::profiles::begin(jacce::fw::backup::lastResult()==jacce::ui::BackupResult::Restored);
    const bool phone = jacce::fw::phone::begin(expander, enablePhone, uiWakeFromTask);
    end(3, phone, "modem task not started");

    // Only a subset of internal RAM supports the sleep retention DMA.
    jacce::ui::tasks::memoryStage(14);
    const auto largest=heap_caps_get_largest_free_block(MALLOC_CAP_RETENTION);
    const auto available=heap_caps_get_free_size(MALLOC_CAP_RETENTION);
    jacce::fw::pm::begin();
    jacce::ui::tasks::recordRetention(largest,available,heap_caps_get_free_size(MALLOC_CAP_RETENTION));
    jacce::ui::tasks::memoryStage(11);

    if (ui) {
        jacce::ui::boot::finish();
        pumpDisplay();
        delay(600);
        bootStage(12);
        startShell();
        syncLockInput();
    }
}

void pollBootButton(uint32_t now) {
    static bool init = false;
    static uint32_t attempted = 0;
    static jacce::hal::SideButton button;
    if (!init || (!bootWakeReady && now - attempted >= 2000u)) {
        if (!init) pinMode(BOOT_BUTTON, INPUT_PULLUP);
        attempted = now;
        bootMasked = false;
        bootWakeReady = jacce::fw::pm::wakeAttach(BOOT_BUTTON, false, onBootInt);
        if (!bootWakeReady) jacce::fw::pm::wakeDetach(BOOT_BUTTON);
        init = true;
    }
    const bool pressed = digitalRead(BOOT_BUTTON) == LOW;
    const bool fired = button.sample(pressed, now);
    if (button.settling() || fired) uiBusy();

    // Once debounced, wake on release while held and on press while up.
    // The ISR already masked this pin. A level arriving between the sample
    // and enable fires immediately, so never clear the flag after enabling.
    if (bootWakeReady && bootMasked && !button.settling()) {
        const auto pin = gpio_num_t(BOOT_BUTTON);
        const auto level = pressed ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL;
        bootMasked = false;
        if (gpio_wakeup_enable(pin, level) != ESP_OK || gpio_intr_enable(pin) != ESP_OK) {
            jacce::fw::pm::wakeDetach(BOOT_BUTTON);
            bootWakeReady = false;
            attempted = now;
            bootMasked = false;
        }
    }
    if (fired && jacce::ui::shell::running()) {
        if(!jacce::ui::shell::backend().silenceAlert())touchClick();
        jacce::ui::shell::sideButton(now);
    }
}

namespace {
jacce::hal::Charger<CHARGER_ADDR_SY6970, CHARGER_ADDR_BQ25896> charger;
}

bool chargerBatfet(bool off) {
    const jacce::hal::I2cGuard i2c;
    return charger.setBatfetOff(Wire, off);
}

int jacceUsbStatus(bool diag) {
    const jacce::hal::I2cGuard i2c;
    const auto status = charger.status(Wire);
    if (diag) {
        if (status < 0) Serial.println("[pwr] charger REG0B unavailable");
        else Serial.printf("[pwr] charger 0x%02x REG0B=0x%02x vbus=%u pg=%u\n",
            unsigned(charger.address()), unsigned(status), unsigned((status >> 5) & 7), unsigned((status >> 2) & 1));
    }
    return charger.usb(status);
}
bool jacceOnUsb(){return jacceUsbStatus(false)!=0;}

bool chargerHiz(bool on) {
    const jacce::hal::I2cGuard i2c;
    return charger.setHiz(Wire, on);
}

int chargerHizState() {
    const jacce::hal::I2cGuard i2c;
    return charger.hiz(Wire);
}

void usbBusAttach(bool attach) {
    const usb_serial_jtag_pull_override_vals_t pulls = {.dp_pu = attach, .dm_pu = false, .dp_pd = false, .dm_pd = false};
    usb_serial_jtag_ll_phy_enable_pull_override(&pulls);
    // The PHY selector is in RTC registers. A software reset after OTG
    // alone does not guarantee that the hardware serial port owns it.
    usb_serial_jtag_ll_phy_enable_pad(false);
    usb_serial_jtag_ll_phy_enable_external(false);
    if (attach) {
        usb_serial_jtag_ll_phy_enable_pad(true);
        usb_serial_jtag_ll_phy_disable_pull_override();
    }
}

void jacceSerialAccess(bool enable) {
    static bool initialized=false;
    if (enable==serialAllowed) return;
    if (enable && !initialized) {
        // A 256-byte binary chunk is hex encoded on the USB link. Configure
        // the queue once, never replace it on a live USB endpoint.
        serialBufferReady = Serial.setRxBufferSize(2048) == 2048;
        Serial.begin(115200);
        initialized=true;
    }
    usbBusAttach(enable);
    serialAllowed=enable;
    if (!enable && initialized) {
        // Keep the logger's resources alive for concurrent workers, but
        // discard all pending input from the old host.
        while (Serial.available()>0 && Serial.read()>=0) {}
    }

}

namespace {
struct Bench {
    bool on = false, sleep = false;
    uint32_t sampleAt = 0, until = 0, t0 = 0, slept0 = 0, sleeps0 = 0, n = 0, sumMv = 0, drops = 0;
    int32_t sumMa = 0;
    int16_t lo = 0, hi = 0;
} bench;
char benchResult[240] = "";
bool benchSleeping = false;
}
bool jacceBenchSleep() { return benchSleeping; }
void benchPrintLast() {
    if (benchResult[0]) Serial.printf("[pwr] last %s\n", benchResult);
}

void benchStart(uint32_t seconds, bool sleep) {
    seconds = std::clamp<uint32_t>(seconds, 10, 3600);
    if (!chargerHiz(true)) {
        Serial.println("[pwr] bench: the charger does not answer");
        return;
    }
    bench = Bench{};
    bench.on = true;
    bench.sleep = sleep;
    bench.sampleAt = millis() + 10000;
    bench.until = bench.sampleAt + seconds * 1000;
    Serial.printf("[pwr] bench: USB input off, on battery for %lu s%s\n", (unsigned long)seconds,
                  sleep ? ", light sleep allowed (no console until the end)" : "");
    if (sleep) {
        Serial.flush();
        delay(100);

        usbBusAttach(false);
        jacce::fw::pm::hold(jacce::fw::pm::Hold::Boot, false);
        benchSleeping = true;
    }
}

void pollBench(uint32_t now) {
    if (!bench.on) return;
    if (int32_t(now - bench.sampleAt) >= 0) {
        bench.sampleAt = now + 1000;
        if (!bench.t0) {
            bench.t0 = now;
            bench.slept0 = jacce::fw::pm::sleptMs();
            bench.sleeps0 = jacce::fw::pm::sleeps();
        }

        const bool dropped = chargerHizState() == 0;
        if (dropped) {
            ++bench.drops;
            chargerHiz(true);
        }
        static jacce::hal::FuelGauge gauge;
        jacce::hal::GaugeReading r;
        if (!dropped && gauge.read(r)) {
            if (!bench.n || r.current_ma < bench.lo) bench.lo = r.current_ma;
            if (!bench.n || r.current_ma > bench.hi) bench.hi = r.current_ma;
            bench.sumMa += r.current_ma;
            bench.sumMv += r.voltage_mv;
            ++bench.n;
        }
    }
    if (int32_t(now - bench.until) < 0) return;
    const bool usbSeen = jacceOnUsb();
    chargerHiz(false);
    if (benchSleeping && serialAllowed) usbBusAttach(true);
    benchSleeping = false;
    bench.on = false;
    const uint32_t span = now - bench.t0, slept = jacce::fw::pm::sleptMs() - bench.slept0;
    const float ma = bench.n ? float(bench.sumMa) / float(bench.n) : 0;
    const float mv = bench.n ? float(bench.sumMv) / float(bench.n) : 0;
    snprintf(benchResult, sizeof benchResult,
             "bench%s: %lu s, %lu readings, mean %.1f mA (%d to %d), %.0f mV, %.0f mW, asleep %lu%% in %lu sleeps, "
             "charger saw USB %d, input came back %lu times",
             bench.sleep ? " with sleep" : "", (unsigned long)(span / 1000), (unsigned long)bench.n, ma,
             int(bench.lo), int(bench.hi), mv, -ma * mv / 1000.0f,
             (unsigned long)(span ? uint64_t(slept) * 100 / span : 0),
             (unsigned long)(jacce::fw::pm::sleeps() - bench.sleeps0), int(usbSeen), (unsigned long)bench.drops);
    Serial.printf("[pwr] %s\n", benchResult);
}

void runShutdown(uint32_t now) {
    if (!shutdownKind || int32_t(now - shutdownAt) < 0) return;
    if (jacce::fw::baseband::ota::state()==jacce::fw::baseband::ota::State::Downloading) {
        jacce::fw::baseband::ota::cancelDownload();
        return;
    }
    if(!panel.idle(now)){if(now-shutdownAt<15000)return;Serial.println("[pwr] panel busy after shutdown deadline; proceeding");}
    const bool off = shutdownKind == 2;
    shutdownKind = 0;
    jacce::fw::powerlog::flush();
    chargerHiz(false);

    Serial.println(off ? "[pwr] power off: modem off (AT+CPOF), touch in reset, battery path off"
                       : "[pwr] restarting: modem off (AT+CPOF) first");
    if (jacce::fw::phone::running() && !jacce::fw::phone::off()) {
        // Leave time for the AT+CPOF response and the hardware power-down
        // interval even if the request FIFO was initially busy.
        bool requested = false;
        // A transmitted COPS command owns the AT channel until its final
        // response or 65 s deadline. PowerOff cancels subsequent phases.
        uint32_t budget=14500;
        for (uint32_t t0 = millis(); millis() - t0 < budget && !jacce::fw::phone::off();) {
            if (jacce::fw::phone::networkCommandPending()) budget=14500+65000;
            if (!requested) requested = jacce::fw::phone::setPower(false);
            delay(20);
        }
        if (!jacce::fw::phone::off()) Serial.println("[pwr] modem shutdown not confirmed");
    }
    namespace us = jacce::fw::usbserial;
    if (off || backupRequested || storageRequested ||
        !serialAllowed || !usb_serial_jtag_is_connected() || jacceUsbStatus(false)!=1)
        us::session.stop(us::retained);
    else
        us::retained.arm();
    if (!off) {
        Serial.printf("[pwr] restarting (modem %s)\n", jacce::fw::phone::off() ? "off" : "did not confirm power off");
        Serial.flush();
        if (backupRequested) {
            const bool stopped=!jacce::fw::phone::running() || jacce::fw::phone::off();
            if (stopped && !backend.finalizeBackup())
                jacce::fw::backup::cancel(jacce::ui::BackupResult::IoError);
            jacce::fw::backup::arm(stopped);
        }
        if (storageRequested && jacceUsbStatus(false)==1)
            jacce::fw::drives::arm();
        esp_restart();
    }
    expander.set(XL9555_TOUCH_RST, false);
    delay(20);
    Serial.flush();
    if (!chargerBatfet(true)) Serial.println("[pwr] charger not answering");
    delay(11000);

    chargerBatfet(false);
    Serial.println("[pwr] still powered: power off cancelled, restarting");
    Serial.flush();
    esp_restart();
}

// The main loop is parked while maintenance owns the modem. Continue to
// enforce cable and bus lifetime even during a long offline transfer.
bool jacceServiceLink() {
    namespace us = jacce::fw::usbserial;
    static uint32_t last = 0;
    const auto now = millis();
    if (serialAllowed && now-last >= 100) {
        last=now;
        if (!us::session.alive(us::retained,now,jacceUsbStatus(false),usb_serial_jtag_is_connected()))
            backend.closeSerial();
    }
    return serviceCard || serialAllowed;
}

static void runService() {
    // Defer all maintenance until the confirmation event has returned to
    // loop(). Preserve power, the USB PHY attachment and host state.
    if (!shutdownKind && jacce::ui::shell::ownerUnlocked() && displayReady &&
        jacceUsbStatus(false)==1 && (serviceCard || backend.serialReady())) {
        for (int n=Serial.available();n>0;--n) Serial.read();
        jacce::ui::shell::lockNow();
        jacce::fw::baseband::run(expander, []() {
            const auto start=millis();
            do {
                jacceServiceLink();
                panel.tick(millis());
                if (panel.idle(millis())) return true;
                delay(10);
            } while (millis()-start<3000);
            return false;
        },serviceCard);
        // Consume any input left over from the service before returning to
        // the regular UI. Serial access is independent of the screen lock.
        for (int n=Serial.available();n>0;--n) Serial.read();
        pointerQueue = {};
        input = {};
    } else if (serviceCard) jacce::fw::baseband::ota::takePin();
    serviceRequested = serviceCard = false;
}

void loop() {
    if (serviceRequested) runService();
    const uint32_t now = millis();

    static uint32_t t[7];
    auto mark = [](int k) { t[k] = millis(); };
    mark(0);
    runShutdown(now);
    pollBootButton(now);
#if defined(JACCE_ENABLE_DEV_CONSOLE) && JACCE_ENABLE_DEV_CONSOLE
    if (serialAllowed) pollConsole(jacce::ui::shell::ownerUnlocked());
#endif
    pollBench(now);
    if (now > 10000) jacce::fw::pm::hold(jacce::fw::pm::Hold::Boot, false);
    haptics.service();
    jacce::fw::phone::serviceMute(expander);
    jacceAudioCodecService();
    if (hapticPlaying && !haptics.busy()) hapticPlaying = false;
    mark(1);
    jacce::fw::mesh::loop();
    mark(2);
    pollKeyboard();
    pollTouch();
    pumpInput();
    mark(3);
    if (jacce::ui::shell::running()) {
        jacce::ui::shell::tick(now);
        syncLockInput();
    }
    if (imuReady && !jacce::hal::motion::reading().ready) {
        jacceMotionEnabled(false);
        imuRetryAt = millis() + 10000;
    }
    mark(4);
    if (displayReady) {
        lv_timer_handler();
        if(renderSoon) { renderSoon=false;lv_refr_now(nullptr); }
    }
    keepMemoAlive();
    mark(5);
    panel.tick(millis());
    mark(6);
    static bool firstPass = true;
    if (firstPass) {
        firstPass = false;
        bootStage(displayReady ? 13 : 0x8d);
    }
    if (::jacceMemoForeground() && t[6] - t[0] > 1500)
        Serial.printf("[memo] UI loop %lu ms: console %lu, mesh %lu, input %lu, shell %lu, lvgl %lu, panel %lu\n",
                      (unsigned long)(t[6] - t[0]), (unsigned long)(t[1] - t[0]), (unsigned long)(t[2] - t[1]),
                      (unsigned long)(t[3] - t[2]), (unsigned long)(t[4] - t[3]), (unsigned long)(t[5] - t[4]),
                      (unsigned long)(t[6] - t[5]));
    const uint32_t end = millis();
    rearmUiWakePins(end);
    const uint8_t why = uint8_t((inputBusy(end) ? 1 : 0) | (::jacceMemoForeground() ? 2 : 0) |
                                (lastTouch.down ? 4 : 0) | (!panel.idle(end) ? 8 : 0) | (touchMasked && !touchWakeGuard.paused ? 16 : 0) |
                                (bootMasked ? 32 : 0));
    // Only Games consumes continuous A/S/D input. A missed release must
    // not keep the locked face or an unrelated app running every 5 ms.
    const bool busy = why != 0 || (jacce::ui::shell::ownerUnlocked() &&
        !strcmp(jacce::ui::shell::currentAppId(), "games") &&
        (keyboard.held('s') || keyboard.held('a') || keyboard.held('d')));
    ++uiPasses;
    uiBusyWhy |= why;
    uint32_t wait = busy ? 5 : 250;
    // When only a running panel job keeps a locked screen busy, wake
    // on completion. Retain the PM hold and a short fallback throughout.
    if (why == 8 && uiWake && !shutdownKind && !imuMasked && !hapticPlaying &&
        !touchMasked && !bootMasked && !touchWakeGuard.paused && touchWakeReady && bootWakeReady &&
        keyboard.hasReader() && jacce::ui::shell::running() &&
        !jacce::ui::shell::ownerUnlocked() && jacce::ui::shell::quietMode() &&
        jacce::fw::pm::holds() == (1u << unsigned(jacce::power::SleepHold::Panel))) {
        const auto& m = jacce::ui::shell::model();
        if (!m.settings.fall_detection && !m.call.preparing &&
            m.call.state == jacce::model::CallState::Idle &&
            m.status.data == jacce::model::DataLink::Down &&
            !jacce::ui::shell::backend().alertActive() && panel.wakeWhenDone(uiWakeFromTask))
            wait = 40;
    }
    bool idleWait = false, offlineGrid = false, shareSecond = false;
    if (!busy && jacce::ui::shell::running()) {
        const auto& m = jacce::ui::shell::model();
        const bool quiet = uiWake && !shutdownKind && !imuMasked && !hapticPlaying &&
            jacce::power::uiCanBatch(jacce::fw::pm::holds(), !jacce::ui::shell::ownerUnlocked(),
                m.status.onNetwork() && jacce::fw::phone::parkedUiIdle()) && jacce::fw::pm::lightSleep() &&
            !m.settings.fall_detection && !m.call.preparing && m.call.state == jacce::model::CallState::Idle &&
            m.status.data == jacce::model::DataLink::Down && jacce::ui::shell::quietMode();
        idleWait = quiet && !jacce::ui::shell::ownerUnlocked();
        const bool inputWake = touchWakeReady && bootWakeReady && keyboard.hasReader() &&
            !touchMasked && !bootMasked && !m.settings.motion_wake && !m.settings.step_counter;
        const jacce::power::EnergyPolicy policy{m.settings.energy_profile, idleWait};
        wait = jacce::power::uiWaitMs(policy, jacce::ui::shell::backend().alertActive(),
                                      quiet, imuReady, inputWake);
        // Voice standby may share the keyboard tick, never the extended
        // offline UI deadline. Keep the phone's own deadlines independent.
        const auto& cfg = m.settings;
        const auto& st = m.status;
        if (idleWait && inputWake && !imuReady && wait >= 250 && wait <= 1000 &&
            !cfg.lora_power && !cfg.gnss_on && !cfg.wifi_on &&
            !cfg.bluetooth_on && !st.lora_ok && !st.hub_up && !m.wifi_scanning &&
            !st.usb_session && !st.usb_storage && st.wifi == jacce::model::WifiState::Off &&
            st.uplink == jacce::model::Uplink::None && !jacce::fw::mesh::gnss().powered) {
            const bool offline = !cfg.modem_power && st.modem == jacce::model::ModemState::Off &&
                                 jacce::fw::phone::off();
            const bool voice = cfg.voiceOn() && cfg.lte_data == jacce::model::LteData::Off &&
                               st.onNetwork() && st.radio_tech == "LTE" && jacce::fw::phone::directUiIdle();
            if (offline || voice) {
                // On an idle LTE face the phone has its own one-second
                // guard. Calls and messages wake the UI through the FIFO.
                wait = policy.rapid() && !(voice && jacce::ui::shell::sleepTickOptional()) ? 500 : 1000;
                shareSecond = wait == 1000;
                offlineGrid = offline;
            }
        }
    }
    // A stuck touch interrupt must not force a 5 ms loop indefinitely.
    if (touchWakeGuard.paused && wait > 40) wait = 40;
    // Keep the 30 ms debounce and the SOS sequence available without IRQ.
    if ((!bootWakeReady || !uiWake) && wait > 10) wait = 10;
    keyboard.shareIdleTick(!idleWait || (wait != 500 && wait != 1000) ? 0 : shareSecond ? 1000 : 500);
    // A FIFO interrupt must run the UI immediately, but it is not user input.
    // Key, touch and button handlers extend the fast window on actual input.
    using namespace jacce::power;
    wakeCounters.add(wait == 5 ? UiBusy : UiQuiet);
    if (uiWake) {
        const auto tick = xTaskGetTickCount();
        const auto period = pdMS_TO_TICKS(wait);
        auto timeout = idleWait && wait >= 250 ? idleTicks(tick, period) : period;
        // Only a proven keypad IRQ permits a safety check beyond one second.
        // Borrow its aligned deadline, never extend the keypad timeout itself.
        if (offlineGrid && (wait == 500 || wait == 1000)) {
            const uint32_t due = deadlines.due[DueKey - DueUi].load(std::memory_order_relaxed);
            if (due > tick && due % pdMS_TO_TICKS(2000) == 0 &&
                due - tick > pdMS_TO_TICKS(1000) && due - tick <= pdMS_TO_TICKS(2000) &&
                jacce::ui::shell::sleepTickOptional())
                timeout = due - tick;
        }
        deadlines.arm(DueUi, tick, timeout);
        if (xSemaphoreTake(uiWake, timeout) != pdTRUE) wakeCounters.add(UiTimeout);
        deadlines.clear(DueUi);
    } else delay(wait);
}

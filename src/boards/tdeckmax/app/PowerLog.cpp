#include "app/PowerLog.h"
#include "app/Archive.h"

#include "app/PowerManager.h"
#include "hal/ClockConfidence.h"

uint32_t jacceEpdRefreshes();

#include <Arduino.h>
#include <SD.h>

#include <algorithm>
#include <cstdlib>
#include <string>

#include "config/BoardConfig.h"
#include "hal/SharedSPIBus.h"
#include "runtime/ServiceWake.h"

namespace jacce::fw::powerlog {
namespace {

constexpr uint32_t kRowMs = 60000;
constexpr uint32_t kMinRowMs = 5000;
constexpr uint32_t kFlushMs = 5 * 60000;
// A full buffer remains full after an SD failure. Avoid retrying the
// SPI lock on every UI frame. Keep the ordinary timer for small batches.
constexpr uint32_t kRetryPresentMs = 5000;
constexpr uint32_t kRetryAbsentMs = 30000;
constexpr size_t kFlushBytes = 3 * 1024;
constexpr size_t kKeepBytes = 8 * 1024;
constexpr size_t kRotateBytes = 4u << 20;
constexpr const char* kFile = SD_PATH_POWER "/energy.csv";
constexpr const char* kOld = SD_PATH_POWER "/energy.1.csv";

power::CurrentStats stats;
hal::GaugeReading last{};
bool haveReading = false;
uint32_t gaugeFails = 0;

power::PowerState lastState{};
bool booted = false;
bool enabled = false;
uint32_t rowAt = 0, flushAt = 0;
uint32_t epdAtRow = 0;
uint32_t sleptAtRow = 0, periodAt = 0;
bool headerChecked = false;
std::string pending;
uint32_t rowsWritten = 0, rowsDropped = 0, writeFails = 0;
bool lastWriteOk = true;

void addRow(uint32_t now_ms, char why, const power::PowerState& s) {
    const int64_t utc = handheld::ClockConfidence::synchronized() ? int64_t(time(nullptr)) : 0;
    const auto epd_total = jacceEpdRefreshes();
    if (why == 'b') epdAtRow = epd_total;
    power::PowerSample b;
    stats.fill(b);
    stats.reset();
    if (haveReading) {
        b.mv = last.voltage_mv;
        b.avg_ma = last.avg_current_ma;
        b.rem_mah = last.remaining_mah;
        b.soc = last.soc_pct;
        b.temp_dc = last.temp_dc;
    }
    b.epd = uint16_t(epd_total - epdAtRow);
    epdAtRow = epd_total;

    const uint32_t slept = pm::sleptMs(), period = now_ms - periodAt;
    b.sleep_pct = period ? uint8_t(std::min<uint32_t>(100, uint64_t(slept - sleptAtRow) * 100 / period)) : 0;
    b.awake = pm::holdsSeen();
    sleptAtRow = slept;
    periodAt = now_ms;
    char row[256];
    const size_t n = power::formatPowerRow(row, sizeof row, now_ms / 1000, utc, why, b, s);
    if (!n) return;
    pending.append(row, n);
    pending.push_back('\n');
    if (pending.size() > kKeepBytes) {
        const size_t cut = pending.find('\n', pending.size() - kKeepBytes);
        if (cut != std::string::npos) {
            for (size_t i = 0; i <= cut; ++i) rowsDropped += pending[i] == '\n';
            pending.erase(0, cut + 1);
        }
    }
}

bool write() {
    if (pending.empty()) return true;

    SharedSPILock lock(pdMS_TO_TICKS(50));
    if (!lock.locked() || SD.cardType() == CARD_NONE) return false;
    if (!SD.exists(SD_PATH_POWER) && !SD.mkdir(SD_PATH_POWER)) return false;
    bool fresh = !SD.exists(kFile);
    if (!fresh) {
        File f = SD.open(kFile, FILE_READ);
        const size_t size = f ? f.size() : 0;

        bool otherColumns = false;
        if (f && !headerChecked) {
            const String first = f.readStringUntil('\n');
            otherColumns = first != power::kPowerHeader;
            headerChecked = true;
        }
        if (f) f.close();
        if (size >= kRotateBytes || otherColumns) {
            if (SD.exists(kOld)) SD.remove(kOld);
            SD.rename(kFile, kOld);
            fresh = true;
        }
    }
    File f = SD.open(kFile, FILE_APPEND);
    if (!f) return false;
    bool ok = true;
    if (fresh) ok = f.print(power::kPowerHeader) > 0 && f.print('\n') == 1;
    ok = ok && f.write(reinterpret_cast<const uint8_t*>(pending.data()), pending.size()) == pending.size();
    f.flush();
    f.close();
    if (!ok) return false;
    phonejournal::logLine(4,pending);
    for (char c : pending) rowsWritten += c == '\n';
    pending.clear();
    return true;
}

}

void enable(bool on) {
    if (enabled == on) return;
    if (!on) {
        flush();
        // Do not write old samples if logging is re-enabled on a different card.
        pending.clear();
    }
    enabled = on;
    booted = false;
    stats.reset();
    haveReading = false;
}

void sample(const hal::GaugeReading* r) {
    if (!enabled) return;
    if (!r) {
        ++gaugeFails;
        return;
    }
    last = *r;
    haveReading = true;
    stats.add(r->current_ma);
}

void tick(uint32_t now_ms, const power::PowerState& s) {
    if (!enabled) return;
    if (!booted) {
        booted = true;
        lastWriteOk = true;
        pending.reserve(kKeepBytes + 256);
        rowAt = flushAt = periodAt = now_ms;
        sleptAtRow = pm::sleptMs();
        lastState = s;
        addRow(now_ms, 'b', s);
        return;
    }

    if (now_ms - rowAt >= kMinRowMs && s != lastState) {
        addRow(now_ms, 's', lastState);
        lastState = s;
        rowAt = now_ms;
    } else if (now_ms - rowAt >= kRowMs) {
        addRow(now_ms, 't', s);
        rowAt = now_ms;
    }
    const uint32_t elapsed = now_ms - flushAt;
    const bool due = elapsed >= kFlushMs ||
        (pending.size() >= kFlushBytes &&
         (lastWriteOk || elapsed >= (s.sd ? kRetryPresentMs : kRetryAbsentMs)));
    if (!pending.empty() && due) {
        flushAt = now_ms;
        const bool ok = write();
        if (!ok) ++writeFails;
        if (ok != lastWriteOk) Serial.printf("[pwr] power log %s\n", ok ? "written to " SD_PATH_POWER : "not written (no card?)");
        lastWriteOk = ok;
    }
}

void flush() {
    if (booted && !write()) ++writeFails;
}

bool flushForBackup() {
    flush();
    return pending.empty();
}

void print() {
    const auto& s = lastState;
    if (haveReading)
        Serial.printf("[pwr] battery %u%%, %u mV, now %d mA, average %d mA, remaining %u mAh, %d.%d C\n",
                      unsigned(last.soc_pct), unsigned(last.voltage_mv), int(last.current_ma),
                      int(last.avg_current_ma), unsigned(last.remaining_mah), last.temp_dc / 10,
                      std::abs(last.temp_dc % 10));
    else
        Serial.printf("[pwr] battery: no reading yet (%lu failed)\n", (unsigned long)gaugeFails);
    Serial.printf("[pwr] state: usb %d, lora %d, modem %u (may sleep %d), data %u, hub %d, wifi %u, gnss %d, "
                  "front %u, kbd light %d, silence %d, sd %d, rrc %d, cpu %u MHz, rails %04x\n",
                  s.usb, s.lora, unsigned(s.modem), s.modem_sleep, unsigned(s.data), s.hub, unsigned(s.wifi), s.gnss,
                  unsigned(s.front), s.kbd_light, s.silence, s.sd, s.rrc, unsigned(s.cpu_mhz), unsigned(s.rails));
    char why[64];
    const uint32_t up = millis(), slept = pm::sleptMs();
    Serial.printf("[pwr] light sleep %s, CPU %u to 240 MHz: asleep %lu s of %lu s since boot (%lu%%, %lu sleeps); "
                  "awake now for: %s\n",
                  pm::lightSleep() ? "on" : "off", unsigned(pm::cpuFloorMhz()), (unsigned long)(slept / 1000),
                  (unsigned long)(up / 1000), (unsigned long)(up ? uint64_t(slept) * 100 / up : 0),
                  (unsigned long)pm::sleeps(), pm::names(pm::holds(), why, sizeof why));
    const auto pace = handheld::servicePace();
    Serial.printf("[pwr] service task: %lu passes since the last look (%lu of 3 ms or more, longest %lu ms), "
                  "quiet wait %lu ms, short wait for: %03x (1 gnss, 2 radio busy, 4 IP link, 8 announce, 10 probe, 20 "
                  "stamp, 40 incoming, 80 storage, 100 voice); %lu ms inside the passes, of which network poll %lu ms, of which %lu protocol "
                  "passes %lu ms\n",
                  (unsigned long)pace.passes, (unsigned long)pace.long_passes, (unsigned long)pace.max_ms,
                  (unsigned long)pace.quiet_ms, unsigned(pace.quiet_why), (unsigned long)(pace.busy_us / 1000),
                  (unsigned long)(pace.net_us / 1000), (unsigned long)pace.proto_passes,
                  (unsigned long)(pace.proto_us / 1000));
    Serial.printf("[pwr] log %s: %lu rows written, %u bytes waiting, %lu dropped, %lu failed writes\n", kFile,
                  (unsigned long)rowsWritten, unsigned(pending.size()), (unsigned long)rowsDropped,
                  (unsigned long)writeFails);
}

void tail(size_t rows) {
    rows = std::clamp<size_t>(rows, 1, 200);
    Serial.printf("[pwr] %s\n", power::kPowerHeader);
    size_t waiting = 0;
    for (char c : pending) waiting += c == '\n';
    if (rows > waiting) {

        SharedSPILock lock(pdMS_TO_TICKS(500));
        File f = lock.locked() && SD.cardType() != CARD_NONE ? SD.open(kFile, FILE_READ) : File();
        if (f) {
            const size_t want = (rows - waiting) * 160, size = f.size();
            if (size > want) {
                f.seek(size - want);
                f.readStringUntil('\n');
            } else {
                f.readStringUntil('\n');
            }
            while (f.available()) {
                const String line = f.readStringUntil('\n');
                if (line.length()) Serial.printf("[pwr] %s\n", line.c_str());
            }
            f.close();
        }
    }
    size_t skip = waiting > rows ? waiting - rows : 0, start = 0;
    while (start < pending.size()) {
        const size_t end = pending.find('\n', start);
        if (end == std::string::npos) break;
        if (skip) --skip;
        else Serial.printf("[pwr] %.*s\n", int(end - start), pending.data() + start);
        start = end + 1;
    }
}

}

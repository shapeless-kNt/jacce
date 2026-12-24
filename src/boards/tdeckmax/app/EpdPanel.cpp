#include "app/EpdPanel.h"

#include "app/PowerManager.h"

#include <Arduino.h>
#include <SPI.h>
#include <algorithm>
#include <cstring>
#include <freertos/FreeRTOS.h>
#include <freertos/idf_additions.h>
#include <freertos/task.h>

#include "FrameDiff.h"
#include "Gdeq031T10.h"
#include "config/BoardConfig.h"
#include "hal/SharedSPIBus.h"

namespace jacce::fw {
namespace {
constexpr uint32_t kPartialMs = 705;
constexpr uint32_t kFullMs = 1207;
constexpr uint32_t kTaskStack = 4096;
constexpr UBaseType_t kTaskPriority = 2;
constexpr BaseType_t kTaskCore = 1;

struct PanelBus {
    void reset() {
        digitalWrite(EPD_RST, HIGH);
        delay(10);
        digitalWrite(EPD_RST, LOW);
        delay(2);
        digitalWrite(EPD_RST, HIGH);
        delay(10);
    }

    void settle() { delay(1); }

    bool waitReady(uint32_t timeout) {
        const uint32_t start = millis();
        settle();
        while (digitalRead(EPD_BUSY) == LOW) {
            if (uint32_t(millis() - start) >= timeout) return false;
            vTaskDelay(pdMS_TO_TICKS(2));
            if (digitalRead(EPD_BUSY) == HIGH) return true;
        }
        return true;
    }

    bool write(bool data, const uint8_t* bytes, size_t count) {
        if (!bytes || !count || count > 9600) return false;
        SharedSPILock lock(pdMS_TO_TICKS(350));
        if (!lock.locked()) return false;
        SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
        digitalWrite(EPD_DC, data ? HIGH : LOW);
        digitalWrite(EPD_CS, LOW);
        for (size_t i = 0; i < count; ++i) SPI.transfer(bytes[i]);
        digitalWrite(EPD_CS, HIGH);
        digitalWrite(EPD_DC, HIGH);
        SPI.endTransaction();
        return true;
    }
};

Gdeq031T10<PanelBus> display;
}

bool EpdPanel::begin() {
    if (w_ != display.width || h_ != display.height) return false;
    {
        SharedSPILock lock;
        if (!lock.locked()) return false;
        for (int pin : {LORA_CS, SD_CS, EPD_CS, EPD_DC, EPD_RST}) {
            pinMode(pin, OUTPUT);
            digitalWrite(pin, HIGH);
        }
        pinMode(EPD_BUSY, INPUT);
        SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);
    }
    display.begin();
    TaskHandle_t t = nullptr;
    ready_ = xTaskCreatePinnedToCoreWithCaps(taskMain, "epd", kTaskStack, this, kTaskPriority, &t,
                                             kTaskCore, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) == pdPASS;
    task_ = t;
    Serial.printf("[epd] GDEQ031T10 %dx%d %s\n", w_, h_, ready_ ? "ready" : "task unavailable");
    return ready_;
}

void EpdPanel::taskMain(void* self) {
    auto* p = static_cast<EpdPanel*>(self);
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        pm::hold(pm::Hold::Panel, true);
        p->runJob();
        pm::hold(pm::Hold::Panel, false);
        p->busy_.store(false, std::memory_order_release);
    }
}

void EpdPanel::runJob() {
    const Job j = job_;
    const uint32_t t0 = millis();
    bool ok = display.refresh(dispatched_.data(), j.full, j.x0, j.y0, j.x1, j.y1);
    if (!ok) {
        Serial.println("[epd] transfer failed, retrying full frame");
        ok = display.refresh(dispatched_.data(), true, 0, 0, w_ - 1, h_ - 1);
    }
    // dispatched_ already contains the attempted frame. Without a forced
    // refresh, a failed transfer would compare equal to the next UI frame.
    if(!ok)retry_.store(true,std::memory_order_release);
    Serial.printf("[epd] %s %dx%d at (%d,%d) in %lu ms [%lu partial, %lu full] %s\n",
                  j.full ? "full" : "partial", j.x1 - j.x0 + 1, j.y1 - j.y0 + 1, j.x0, j.y0,
                  (unsigned long)(millis() - t0), (unsigned long)j.partial_count,
                  (unsigned long)j.full_count, ok ? "ok" : "failed");
}

EpdPanel::EpdPanel(int16_t width, int16_t height)
    : w_(width), h_(height), frame_(size_t(width) * height, 0), dispatched_(size_t(width) * height,0),
      policy_([&] {
          epd::EpdRefreshPolicy::Config c;
          c.width = width;
          c.height = height;
          return c;
      }()) {}

void EpdPanel::setFrame(const uint8_t* ink, const epd::Rect& redrawn, uint32_t now_ms) {
    epd::Rect diff;
    if (!have_frame_) {
        have_frame_ = true;
        std::memcpy(frame_.data(), ink, frame_.size());
        policy_.requestFull(now_ms);
        return;
    }
    if (!redrawn.empty()) {
        diff = epd::diffWithin(ink, frame_.data(), w_, redrawn);
        for (int y = diff.y1; y <= diff.y2 && !diff.empty(); ++y)
            std::memcpy(&frame_[size_t(y) * w_ + diff.x1], &ink[size_t(y) * w_ + diff.x1], size_t(diff.x2 - diff.x1 + 1));
    }
    policy_.markDirty(diff, now_ms);
}

void EpdPanel::tick(uint32_t now_ms) {
    if (busy(now_ms)) return;
    if(retry_.exchange(false,std::memory_order_acq_rel)){
        // Only the UI task touches the policy. Coalesce any later edits with
        // this repair and back off if the panel or bus is still unavailable.
        policy_.requestFull(now_ms);
        busy_until_=now_ms+350;
        busy_timed_=true;
        return;
    }
    if (have_frame_ && policy_.pending() && !policy_.explicitFullPending()) {
        uint32_t changed=0;
        auto area=epd::diffWithin(frame_.data(),dispatched_.data(),w_,policy_.pendingArea(),&changed);
        policy_.reconcile(area,changed);
    }
    const epd::RefreshRequest r = policy_.poll(now_ms, false);
    if (r.kind != epd::RefreshKind::None) start(r, now_ms);
}

void EpdPanel::start(const epd::RefreshRequest& r, uint32_t now_ms) {
    const bool full = r.kind == epd::RefreshKind::Full;
    const int16_t x0 = full ? 0 : int16_t(r.area.x1 & ~7), y0 = full ? 0 : r.area.y1;
    const int16_t x1 = full ? w_-1 : int16_t(std::min<int>(w_-1,r.area.x2|7)), y1 = full ? h_-1 : r.area.y2;
    for(int y=y0;y<=y1;++y)
        std::memcpy(&dispatched_[size_t(y)*w_+x0],&frame_[size_t(y)*w_+x0],size_t(x1-x0+1));
    if (!ready_) {
        busy_until_ = now_ms + (full ? kFullMs : kPartialMs);
        busy_timed_ = true;
        return;
    }
    job_ = Job{full, x0, y0, x1, y1, policy_.partialCount(), policy_.fullCount()};
    busy_.store(true, std::memory_order_release);
    xTaskNotifyGive(static_cast<TaskHandle_t>(task_));
}

}

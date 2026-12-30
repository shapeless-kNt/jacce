#include "ServiceRunner.h"
#include "power/WakeStats.h"
#include "ServiceWake.h"
#include "PassProfile.h"
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <esp_timer.h>
#if !defined(RSCARDPUTER)
namespace handheld {
bool ServiceRunner::start() {
    _started = true;
#if DEVICE_SERVICE_TASK
    _threaded = xTaskCreatePinnedToCore(task, "device-service", 24 * 1024,
                                      this, 1, nullptr, 0) == pdPASS;
    if (_threaded) {
        Serial.println("[SERVICE] Dedicated network/storage task started");
        return true;
    }
    Serial.println("[SERVICE] Task allocation failed; cooperative recovery mode");
    _service.notice("Service task unavailable; cooperative recovery mode");
#endif
    _service.bindOwner();
    return true;
}

namespace {

// Publish the handle once across cores. No lock is held when calling
// the scheduler or in the periodic wait path. The service lives until reboot.
portMUX_TYPE wakeLock = portMUX_INITIALIZER_UNLOCKED;
SemaphoreHandle_t serviceWakeSem = nullptr;
constexpr uint32_t kBootFastMs = 10000, kLongPassMs = 3;
uint32_t quietMs = 10;
volatile uint16_t quietWhy = 0;
volatile uint32_t paceCount = 0, paceLong = 0, paceLimit = 0, paceBusyUs = 0, paceNetUs = 0, paceProtoUs = 0,
                  paceProtoCount = 0;
}

void servicePaceNet(uint32_t net_us, uint32_t proto_us, bool proto_ran) {
    paceNetUs = paceNetUs + net_us;
    paceProtoUs = paceProtoUs + proto_us;
    if (proto_ran) paceProtoCount = paceProtoCount + 1;
}

void serviceWake() {
    portENTER_CRITICAL(&wakeLock);
    const auto sem = serviceWakeSem;
    portEXIT_CRITICAL(&wakeLock);
    if (sem) xSemaphoreGive(sem);
}

void IRAM_ATTR serviceWakeFromIsr() {
    portENTER_CRITICAL_ISR(&wakeLock);
    const auto sem = serviceWakeSem;
    portEXIT_CRITICAL_ISR(&wakeLock);
    if (!sem) return;
    BaseType_t higher = pdFALSE;
    xSemaphoreGiveFromISR(sem, &higher);
    if (higher == pdTRUE) portYIELD_FROM_ISR();
}

void serviceQuietMs(uint32_t ms, uint16_t why) {
    quietMs = ms < 1 ? 1 : ms;
    quietWhy = quietWhy | why;
}

ServicePace servicePace() {
    ServicePace p;
    p.passes = paceCount;
    p.long_passes = paceLong;
    p.max_ms = paceLimit;
    p.quiet_ms = quietMs;
    p.quiet_why = quietWhy;
    quietWhy = 0;
    p.busy_us = paceBusyUs;
    p.net_us = paceNetUs;
    p.proto_us = paceProtoUs;
    p.proto_passes = paceProtoCount;
    paceCount = paceLong = paceLimit = paceBusyUs = paceNetUs = paceProtoUs = paceProtoCount = 0;
    return p;
}

void ServiceRunner::task(void* context) {
    auto& self = *static_cast<ServiceRunner*>(context);
    self._service.bindOwner();
    const auto sem = xSemaphoreCreateBinary();
    portENTER_CRITICAL(&wakeLock);
    serviceWakeSem = sem;
    portEXIT_CRITICAL(&wakeLock);
    const uint32_t startedAt = millis();
    bool starting = true;
    for (;;) {
        const uint32_t t0 = millis();
        const int64_t us0 = esp_timer_get_time();
        self._service.tick();
        jacce::power::wakeCounters.add(jacce::power::MeshPass);
        paceBusyUs = paceBusyUs + uint32_t(esp_timer_get_time() - us0);
        const uint32_t now = millis(), took = now - t0;
        paceCount = paceCount + 1;
        if (took > paceLimit) paceLimit = took;
        if (took >= kLongPassMs) paceLong = paceLong + 1;
        const auto& mailbox = self._service.mailbox();
        if (starting && now - startedAt >= kBootFastMs) starting = false;
        const bool busy = mailbox.normalWorkPending() || mailbox.lifecyclePending();
        const auto tick = xTaskGetTickCount();
        // Without notifications keep a bounded polling fallback.
        uint32_t period = !sem && quietMs > 100 ? 100u : quietMs;
        // During startup, an idle pass can wait for the next 10 ms
        // protocol tick. IRQ and mailbox notifications bypass this cap.
        // Keep fast polling for activity and for missing notifications.
        if (starting) {
            period = 1u;
            if (sem && quietMs >= 100 && took < 10u) period = 10u - took;
        }
        if (busy) period = 1u;
        TickType_t wait = pdMS_TO_TICKS(period);
        // Join the proven keypad's even-second grid. From an odd second
        // take one shorter step, keeping the 1 s grid during convergence.
        if (period == 2000 && sem) {
            const auto second = pdMS_TO_TICKS(1000);
            wait = jacce::power::idleTicks(tick, second);
            if ((tick / second) % 2 == 0) wait += second;
        } else if (period >= 250 && sem)
            wait = jacce::power::idleTicks(tick, wait);
        jacce::power::deadlines.arm(jacce::power::DueMesh, tick, wait);
        if (!sem) vTaskDelay(wait);
        else if (xSemaphoreTake(sem, wait) != pdTRUE)
            jacce::power::wakeCounters.add(jacce::power::MeshTimeout);
        jacce::power::deadlines.clear(jacce::power::DueMesh);
    }
}
}
#endif

#if JACCE_PASS_PROFILE
namespace handheld::profile {
volatile uint32_t us[Count] = {};
volatile uint32_t calls[Count] = {};
int64_t nowUs() { return esp_timer_get_time(); }
void print() {
    static const char* const kNames[Count] = {
        "store lifecycle", "store poll", "sends", "network other", "storage writes", "rrc commands", "settings",
        "history", "poll rest", "pump (radio, rns tick)", "path responses", "propagation", "lxmf", "links", "rrc",
        "voice", "memos", "resources", "ratchets", "keymap", "node flush", "hub flush", "status refresh",
        "pump: lora loop", "pump: interface facts", "pump: rns tick", "pump: stamps", "pump: drain outbound",
        "status: backend", "status: messages", "status: storage", "status: identity", "status: nodes",
        "status: publish"};
    for (int i = 0; i < Count; ++i) {
        if (calls[i]) Serial.printf("[pwr]   %-24s %8lu us in %6lu calls (%lu us each)\n", kNames[i],
                                    (unsigned long)us[i], (unsigned long)calls[i], (unsigned long)(us[i] / calls[i]));
        us[i] = 0;
        calls[i] = 0;
    }
}
}
#endif

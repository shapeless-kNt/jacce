"""Exercise the client result loop and write queue with a deterministic worker."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
core = root / "src/core"
client = (core / "runtime/ServiceClient.cpp").read_text()
start = client.index("uint32_t ServiceClient::submit(")
submit = client[start:client.index("uint32_t ServiceClient::markReadRange", start)]
submit = submit.replace("uint32_t ServiceClient::submit(", "auto sendRequest = [&](").replace("callback) {", "callback) -> uint32_t {")
start = client.index("    for (unsigned count", client.index("void ServiceClient::poll()"))
poll = client[start:client.index("    if (_noticeRevision", start)]
box = (core / "runtime/ServiceMailbox.h").read_text()
queue = (core / "storage/WriteQueue.cpp").read_text()

# The reference run bypasses only the three new guards. Count actual
# slot reads and claim attempts without replacing any atomic operation.
poll = poll.replace("&& _mailbox.outstanding()", "&& (reference || _mailbox.outstanding())")
queue = queue.replace("if (!_outstanding) return {};", "if (!reference && !_outstanding) return {};")
box = box.replace("if (_slots[i].state.load(std::memory_order_acquire) == State::Done)",
                  "if ((++uiReads, _slots[i].state.load(std::memory_order_acquire)) == State::Done)")
box = box.replace("if (_slots[NormalSlots].state.load(std::memory_order_acquire) != State::Ready)",
                  "if (!reference && _slots[NormalSlots].state.load(std::memory_order_acquire) != State::Ready)")
box = box.replace("auto expected = State::Ready;", "beforeClaim(); auto expected = State::Ready;")
box = box.replace("if (chosen != NoSlot) {", "if (chosen != NoSlot) { ++normalClaims;")
queue = queue.replace("const State state = slot.state.load",
                      "++storeReads; const State state = slot.state.load")

code = r"""
#include <cassert>
#include <cstdio>
#include <deque>
#include <functional>
#include <atomic>
#include <thread>
unsigned uiReads, storeReads, normalClaims;
bool reference, race;
std::atomic<unsigned> claims;
void beforeClaim() {
    ++claims;
    // Both contenders must observe Ready before either tries to claim it.
    if (race) while (claims.load() < 2) std::this_thread::yield();
}
#include "ServiceMailbox.h"

// Run the actual deferred worker synchronously after queuing work and StopSlot.
using TaskHandle_t = void*;
using QueueHandle_t = void*;
constexpr int pdTRUE = 1, pdPASS = 1, portMAX_DELAY = -1;
#define configASSERT assert
std::deque<uint8_t> slots;
std::function<void()> run;
bool failSend = false;
QueueHandle_t xQueueCreate(unsigned, size_t) { return &slots; }
void vQueueDelete(QueueHandle_t) { assert(slots.empty()); }
TaskHandle_t xTaskGetCurrentTaskHandle() { return &run; }
int xTaskCreatePinnedToCore(void(*f)(void*), const char*, unsigned, void* arg,
                            int, TaskHandle_t* out, int) {
    *out = arg; run = [=] { f(arg); }; return pdPASS;
}
int xQueueSend(QueueHandle_t, const uint8_t* slot, int) {
    if (failSend) return 0;
    slots.push_back(*slot); return pdTRUE;
}
int xQueueReceive(QueueHandle_t, uint8_t* slot, int) {
    assert(!slots.empty());
    *slot = slots.front(); slots.pop_front(); return pdTRUE;
}
void vTaskDelete(void*) {}
unsigned uxTaskGetStackHighWaterMark(void*) { return 10000; }
struct { void printf(const char*, ...) {} } Serial;
""" + queue + r"""

namespace handheld {
void clientTest() {
    ServiceMailbox _mailbox;
    uint8_t arena[ServiceMailbox::ArenaSize];
    _mailbox.begin(arena, sizeof arena);
    Status _status{};
    char _scratch[ServiceMailbox::LimitPayload + 1];
    using ValueCompletion = std::function<void(const Result&, const char*)>;
    struct Callback { uint32_t id = 0; ValueCompletion callback; } _callbacks[2];
    auto poll = [&] {
""" + poll + r"""
    };
    for (int i = 0; i < 1000; ++i) poll();
    assert(uiReads == (reference ? 1000 * ServiceMailbox::SlotCount : 0));
    std::printf("UI idle slot reads %u\n", uiReads);
    unsigned received = 0;
    auto submit = [&] {
        Request req; req.generation = _status.generation; req.operation = Operation::Send;
        assert(_mailbox.submit(req, nullptr, 0, 3, _callbacks[0].id) == Admission::Admitted);
    };
    auto finish = [&] {
        auto slot = _mailbox.take();
        assert(slot != ServiceMailbox::NoSlot && _mailbox.write(slot, "ack", 3));
        Result r; r.length = 3; r.outcome = Outcome::Ok;
        _mailbox.complete(slot, r);
    };
    ValueCompletion done = [&](const Result& r, const char* text) {
        assert(r.outcome == Outcome::Ok && !std::strcmp(text, "ack"));
        assert(!_mailbox.outstanding());
        if (++received < 5) { submit(); _callbacks[0].callback = done; finish(); }
    };
    submit(); _callbacks[0].callback = done;
    poll(); assert(!received && _mailbox.outstanding() == 1);
    finish(); poll(); assert(received == 4 && _mailbox.outstanding() == 1);
    poll(); assert(received == 5 && !_mailbox.outstanding());

    claims = normalClaims = 0;
    for (int i = 0; i < 1000; ++i) {
        assert(_mailbox.takeLifecycle() == ServiceMailbox::NoSlot);
        assert(_mailbox.take() == ServiceMailbox::NoSlot);
    }
    assert(!normalClaims && claims == (reference ? 1000u : 0u));
    std::printf("idle claims: lifecycle %u, normal %u\n", claims.load(), normalClaims);

    // Submit immediately after an empty pass. The wake token must already
    // have a published request behind it, even before the service waits.
    unsigned wakes = 0;
    auto serviceWake = [&] { assert(_mailbox.lifecyclePending()); ++wakes; };
    auto millis = [] { return 123u; };
    auto tell = [](const char*) {};
""" + submit + r""";
    Request control; control.operation = Operation::Restart;
    unsigned delivered = 0;
    auto id = sendRequest(control, nullptr, 0, 0, [&](const Result& r, const char*) {
        assert(r.outcome == Outcome::Ok); ++delivered;
    });
    assert(id && wakes == 1 && !_mailbox.accepting());
    assert(!sendRequest(control, nullptr, 0, 0, {}) && wakes == 1);
    uint8_t a, b;
    claims = 0; race = true;
    std::thread first([&] { a = _mailbox.takeLifecycle(); });
    std::thread second([&] { b = _mailbox.takeLifecycle(); });
    first.join(); second.join(); race = false;
    if (a == ServiceMailbox::NoSlot) std::swap(a, b);
    assert(a == ServiceMailbox::NormalSlots && b == ServiceMailbox::NoSlot);
    assert(claims == 2 && _mailbox.request(a).id == id && _mailbox.lifecyclePending());
    assert(_mailbox.takeLifecycle() == ServiceMailbox::NoSlot);
    Result r; r.outcome = Outcome::Ok;
    _mailbox.complete(a, r);
    assert(!_mailbox.lifecyclePending() && _mailbox.takeLifecycle() == ServiceMailbox::NoSlot);
    poll(); poll();
    assert(delivered == 1 && !_mailbox.outstanding());
    assert(claims == (reference ? 4u : 2u));
}
}

void storeTest() {
    struct Executor : WriteQueue::Executor {
        unsigned calls = 0;
        void execute(const Request&, uint8_t*, size_t, size_t, Result& r) override {
            ++calls; r.outcome = Outcome::Committed;
        }
    } executor;
    WriteQueue q;
    assert(q.begin(executor, WriteQueue::Execution::Deferred));
    for (int i = 0; i < 1000; ++i) assert(!q.nextReady().valid());
    assert(storeReads == (reference ? 1000 * Budget::SlotCount : 0));
    std::printf("storage idle slot reads %u\n", storeReads);
    Request req; req.operation = Operation::ReadRecord;
    failSend = true;
    assert(!q.submit(req).accepted() && !q.drainCount() && !q.nextReady().valid());
    failSend = false;
    auto a = q.submit(req).ticket;
    auto b = q.submit(req).ticket;
    assert(a.valid() && b.valid() && q.cancel(a) && !q.nextReady().valid());
    q.requestStop(); run();
    Result r;
    assert(executor.calls == 1 && q.nextReady() == a && q.nextReady(a.sequence) == b);
    assert(q.peekResult(a, r) && r.outcome == Outcome::Cancelled && q.releaseResult(a));
    assert(q.nextReady() == b && q.peekResult(b, r) && r.outcome == Outcome::Committed);
    assert(q.releaseResult(b) && !q.nextReady().valid() && q.finishStop());
    assert(q.begin(executor, WriteQueue::Execution::Immediate));
    auto c = q.submit(req).ticket;
    assert(c.valid() && q.nextReady() == c && q.releaseResult(c) && !q.nextReady().valid());
    q.requestStop(); assert(q.finishStop());
}
int main() {
    for (bool baseline : {true, false}) {
        reference = baseline; uiReads = storeReads = 0;
        handheld::clientTest();
        storeTest();
    }
}
"""

with tempfile.TemporaryDirectory() as tmp:
    directory = Path(tmp)
    for name in ("config/Config.h", "Arduino.h", "freertos/FreeRTOS.h", "freertos/queue.h", "freertos/task.h"):
        path = directory / name
        path.parent.mkdir(exist_ok=True)
        path.touch()
    (directory / "ServiceMailbox.h").write_text(box)
    source = directory / "queues.cpp"
    source.write_text(code)
    includes = [directory, core, core / "storage", core / "runtime", root / "protocol/include"]
    exe = directory / "queues"
    subprocess.run(["g++", "-std=c++17", "-pthread", "-DSTORAGE_ASYNC_WRITES=0", "-fsanitize=address,undefined",
                    "-no-pie", *(f"-I{path}" for path in includes), source, "-o", exe], check=True)
    subprocess.run([exe], check=True, timeout=10)

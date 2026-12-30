#include "check.h"
#include <thread>
#include "runtime/ServiceMailbox.h"
#include "runtime/BackupRestart.h"

using namespace handheld;

TEST(backup_restart_requires_current_rrc_snapshot) {
    struct Backend {
        rrc::Status status{};
        uint32_t cursor = 0;
        const rrc::Status& rrcStatus() const { return status; }
        uint32_t rrcReplyRevision() const { return cursor; }
    } backend;
    struct Queue {
        bool saving = false;
        bool pendingMessageCreate() const { return saving; }
    } storage;
    static ServiceMailbox box;
    static uint8_t arena[ServiceMailbox::ArenaSize];
    box.begin(arena, sizeof arena);
    auto check = [&](Operation op, const char* peer, uint32_t generation, uint32_t cursor,
                     size_t length, ServiceState state, bool expected) {
        Request req{};
        req.operation = op;
        std::strcpy(req.peer, peer);
        req.argument = cursor;
        uint32_t id = 0;
        CHECK(box.submit(req, &generation, length, 0, id) == Admission::Admitted);
        const auto slot = box.takeLifecycle();
        CHECK(slot != ServiceMailbox::NoSlot && !box.accepting());
        if (slot == ServiceMailbox::NoSlot) return;
        CHECK(currentBackupRestart(box, slot, state, backend, storage) == expected);
        box.complete(slot, {});
        box.setAccepting(true);
        box.release(slot);
    };
    constexpr auto restart = Operation::Restart;
    constexpr auto running = ServiceState::Running;
    backend.status.generation = 0x81000000u;
    for (uint32_t cursor : {0u, 0x7fffffffu, 0x80000000u, UINT32_MAX}) {
        backend.cursor = cursor;
        check(restart, "backup", 0x81000000u, cursor, 4, running, true);
        check(restart, "backup", 0x81000000u, cursor + 1u, 4, running, false);
        check(restart, "backup", 0x81000000u, cursor - 1u, 4, running, false);
        check(restart, "backup", 0x81000001u, cursor, 4, running, false);
    }
    check(restart, "backup", 0x81000000u, UINT32_MAX, 3, running, false);
    check(restart, "backup", 0x81000000u, UINT32_MAX, 4, ServiceState::Failed, false);
    storage.saving = true;
    check(restart, "backup", 0x81000000u, UINT32_MAX, 4, running, false);
    check(restart, "", 0, 0, 0, running, true);
    check(restart, "", 0, 0, 0, ServiceState::Failed, true);
    check(restart, "backup2", 0, 0, 0, running, true);
    check(Operation::PowerOff, "backup", 0, 0, 0, running, true);
}

TEST(history_wake_follows_publication_and_skips_background_queries) {
    static ServiceMailbox box;
    static uint8_t arena[ServiceMailbox::ArenaSize];
    static unsigned wakes;
    box.begin(arena, sizeof arena);
    box.setHistoryWake([] {
        const auto slot = box.nextResult();
        CHECK(slot != ServiceMailbox::NoSlot);
        if (slot != ServiceMailbox::NoSlot) box.release(slot);
        ++wakes;
    });
    for (auto op : {Operation::HistoryPage, Operation::ReadRecord, Operation::HistoryStatus,
                    Operation::RrcContext, Operation::RrcHistoryPage, Operation::RrcHistoryRecord,
                    Operation::RrcHistoryStatus, Operation::RrcDetail, Operation::Nodes}) {
        Request req{};
        req.operation = op;
        uint32_t id = 0;
        const auto before = wakes;
        CHECK(box.submit(req, nullptr, 0, 512, id) == Admission::Admitted);
        const auto slot = box.take();
        CHECK(slot != ServiceMailbox::NoSlot);
        CHECK(wakes == before);
        box.complete(slot, {});
        if (op == Operation::Nodes) {
            CHECK(wakes == before);
            box.release(slot);
        } else CHECK(wakes == before + 1);
        CHECK(box.nextResult() == ServiceMailbox::NoSlot);
    }
}

TEST(status_copy_follows_publication_not_ui_frequency) {
    static ServiceMailbox box;
    Status source{}, a{}, b{};
    uint32_t first = 0, second = 0;
    CHECK(box.readStatus(a, &first));
    CHECK(!box.readStatus(a, &first));
    CHECK(box.readStatus(b, &second));
    unsigned copies = 0;
    for (unsigned frame = 0; frame < 1000; ++frame) {
        if (frame % 4 == 0) {
            source.heartbeat = frame;
            CHECK(box.publishStatus(source));
        }
        copies += box.readStatus(a, &first);
        CHECK(a.heartbeat == frame - frame % 4);
    }
    CHECK(copies == 250);
    CHECK(box.readStatus(b, &second));
    CHECK(b.heartbeat == 996);
    CHECK(!box.readStatus(b, &second));
    // Same heartbeat, different payload. The sequence is independent of
    // generation and application-specific revisions.
    source.queued = 7;
    CHECK(box.publishStatus(source));
    CHECK(box.readStatus(a, &first) && a.queued == 7);
    source.generation++;
    CHECK(box.publishStatus(source));
    CHECK(box.readStatus(b, &second) && b.generation == source.generation && b.queued == 7);
    CHECK(box.readStatus(a, &first) && a.generation == source.generation);
    CHECK(!box.readStatus(a, &first));
    CHECK(box.readStatus(a));
    printf("Status bytes %zu, copies %u/1000\n", sizeof(Status), copies);
}

TEST(status_cursors_follow_concurrent_publications) {
    static ServiceMailbox box;
    constexpr uint32_t last = 20000;
    std::atomic<unsigned> ready{0};
    auto reader = [&] {
        Status snapshot{};
        uint32_t cursor = 0, prior = 0;
        bool coherent = true;
        ready.fetch_add(1);
        while (prior < last) {
            if (!box.readStatus(snapshot, &cursor)) {
                std::this_thread::yield();
                continue;
            }
            coherent &= snapshot.heartbeat >= prior &&
                        snapshot.heartbeat == snapshot.paths &&
                        snapshot.heartbeat == snapshot.identityRevision - 1;
            prior = snapshot.heartbeat;
        }
        return coherent && !box.readStatus(snapshot, &cursor);
    };
    bool first = false, second = false;
    std::thread a([&]{first = reader();}), b([&]{second = reader();});
    while (ready.load() != 2) std::this_thread::yield();
    Status source{};
    for (uint32_t i = 1; i <= last; ++i) {
        source.paths = source.heartbeat = i;
        source.identityRevision = i + 1;
        while (!box.publishStatus(source)) std::this_thread::yield();
    }
    a.join();
    b.join();
    CHECK(first && second);
}

int main() { return jacce_test::runAll(); }

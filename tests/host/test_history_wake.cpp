#include "check.h"
#include "runtime/ServiceMailbox.h"

using namespace handheld;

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

int main() { return jacce_test::runAll(); }

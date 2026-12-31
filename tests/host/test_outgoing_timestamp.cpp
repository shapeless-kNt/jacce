#include "check.h"
#include "protocol/OutgoingTimestamp.h"
using namespace handheld::outgoing;

TEST(new_messages_are_unique_across_time_changes_and_reboots) {
    TimestampAllocator time;
    uint64_t mark = 0, first = 0, second = 0;
    unsigned writes = 0;
    const auto store = [&](uint64_t ms) { ++writes; mark = ms; return true; };
    CHECK(time.next(1800000000000ULL, store, first));
    CHECK(time.next(first, store, second));
    CHECK(timestampSeconds(second) > timestampSeconds(first));
    CHECK(time.next(first - 1000, store, second));
    CHECK_EQ(second, first + 2);
    CHECK_EQ(writes, 1u);
    TimestampAllocator reboot;
    reboot.restore(mark);
    uint64_t third = 0;
    CHECK(reboot.next(50, store, third));
    CHECK(third > second);
    CHECK_EQ(writes, 2u);
}

TEST(storage_failure_does_not_issue_a_message_id) {
    TimestampAllocator time;
    uint64_t result = 0;
    CHECK(!time.next(500, [](uint64_t){ return false; }, result));
    CHECK_EQ(result, 0u);
    CHECK(time.next(500, [](uint64_t){ return true; }, result));
    CHECK_EQ(result, 500u);
    time.restore(UINT64_MAX);
    CHECK(!time.next(1, [](uint64_t){ return true; }, result));
}

int main() { return jacce_test::runAll(); }

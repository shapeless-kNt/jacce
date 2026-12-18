#include <string>

#include "check.h"
#include "ui/InputQueue.h"

using jacce::ui::InputQueue;

namespace {
constexpr uint32_t kEnter = 10;

struct Thread {
    InputQueue q;
    std::string box, sent;
    std::string touches;

    void pump() {
        q.pump(
            [this](uint32_t k) {
                if (k != kEnter) return false;
                sent = box;
                box.clear();
                return true;
            },
            [this](uint8_t id) {
                touches += char('0' + id);
                if (id == 2) {
                    sent = box;
                    box.clear();
                }
            });
    }

    void lvgl() {
        uint32_t k = 0;
        if (q.nextForLvgl(k)) box += char(k);
    }
    void drain() {
        for (int i = 0; i < 1000 && !q.idle(); ++i) {
            pump();
            lvgl();
        }
        pump();
    }
};
}

TEST(enter_after_a_burst_sends_the_whole_text) {
    Thread t;
    for (char c : std::string("ciao come stai")) t.q.key(uint32_t(c));
    t.q.key(kEnter);
    t.drain();
    CHECK(t.sent == "ciao come stai");
    CHECK(t.box.empty());
}

TEST(touch_send_waits_for_the_typed_keys) {
    Thread t;
    for (char c : std::string("ok")) t.q.key(uint32_t(c));
    t.q.touch(2);
    t.pump();
    CHECK(t.sent.empty());
    t.drain();
    CHECK(t.sent == "ok");
    CHECK(t.touches == "2");
}

TEST(keys_after_enter_start_the_next_message) {
    Thread t;
    for (char c : std::string("a")) t.q.key(uint32_t(c));
    t.q.key(kEnter);
    t.q.key('b');
    t.drain();
    CHECK(t.sent == "a");
    CHECK(t.box == "b");
}

TEST(consumed_keys_do_not_wait_for_lvgl) {
    InputQueue q;
    int shell = 0;
    q.key(kEnter);
    q.key(kEnter);
    q.pump([&](uint32_t) { return ++shell, true; }, [](uint8_t) {});
    CHECK(shell == 2);
    CHECK(q.idle());
}

TEST(burst_is_bounded_and_zero_is_ignored) {
    InputQueue q;
    q.key(0);
    CHECK(q.idle());
    for (size_t i = 0; i < InputQueue::kLimitPending + 10; ++i) q.key('x');
    size_t n = 0;
    for (int i = 0; i < 1000 && !q.idle(); ++i) {
        q.pump([](uint32_t) { return false; }, [](uint8_t) {});
        uint32_t k;
        if (q.nextForLvgl(k)) ++n;
    }
    CHECK(n == InputQueue::kLimitPending);
}

int main() { return jacce_test::runAll(); }

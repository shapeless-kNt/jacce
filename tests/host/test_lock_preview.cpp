#include "check.h"
#include "history/ConversationWindow.h"
#include "ui/LockNotice.h"

using handheld::history::ConversationList;
namespace storage = handheld::storage;
using namespace jacce;

TEST(lxmf_preview_keeps_the_validated_counter_in_the_published_bank) {
    ConversationList window;
    window.open(1);
    auto answer = [&](ConversationList::Query q, storage::Result result, const void* data, size_t length) {
        CHECK(window.admitted(q.nonce, storage::Ticket{q.nonce, 0}));
        result.length = uint16_t(length);
        result.outcome = storage::Outcome::Committed;
        CHECK(window.result(q.nonce, result, data, length, 0));
        CHECK(window.released(q.nonce));
    };
    storage::ConversationSelector selectors[2]{};
    for (unsigned i = 0; i < 2; ++i) {
        selectors[i].cursor.peer[0] = uint8_t(i + 1);
        selectors[i].cursor.timestamp = 101 - i;
        selectors[i].counter = i ? 61 : 37;
        selectors[i].incoming = 1;
    }
    storage::Result page;
    page.total = 2;
    auto q = window.next(0);
    CHECK(q.kind == ConversationList::Kind::Page);
    answer(q, page, selectors, sizeof(selectors));
    for (const auto& selector : selectors) {
        q = window.next(0);
        CHECK(q.kind == ConversationList::Kind::Detail);
        CHECK_EQ(q.selector.counter, selector.counter);
        CHECK_EQ(window.previewCounter(0), 0u);
        storage::Result detail;
        detail.key.peer[0] = selector.cursor.peer[0];
        detail.key.counter = selector.counter;
        detail.key.incoming = true;
        storage::ConversationView row;
        row.peer[0] = selector.cursor.peer[0];
        row.timestamp = selector.cursor.timestamp;
        row.totalCount = row.unreadCount = 1;
        row.flags = storage::ConversationView::LastIncoming;
        answer(q, detail, &row, sizeof(row));
    }
    CHECK_EQ(window.previewCounter(0), 37u);
    CHECK_EQ(window.previewCounter(1), 61u);
    CHECK_EQ(window.previewCounter(2), 0u);
    window.close();
    CHECK_EQ(window.previewCounter(0), 0u);
}

TEST(lock_target_is_bound_to_an_unread_received_message_and_its_conversation) {
    model::Model m;
    auto& c = m.conversations.emplace_back();
    c.kind = model::Kind::Lxmf;
    c.id = 7;
    c.unread = 1;
    auto& preview = c.messages.emplace_back();
    preview.id = 75;
    preview.time = 101;
    preview.lxmf_preview = true;
    m.settings.lock_preview = model::LockPreview::Hidden;
    CHECK_EQ(ui::locknotice::current(m).count, 0u);
    m.settings.lock_preview = model::LockPreview::Count;
    const auto target = ui::locknotice::current(m).target;
    CHECK(target.lxmf_preview);
    preview.lxmf_preview = false;
    c.messages.emplace_back().id = 77;
    c.unread = 2;
    CHECK(ui::locknotice::unread(c, target) == &c.messages.front());
    c.unread = 1;
    CHECK(!ui::locknotice::unread(c, target));
    c.unread = 2;
    c.messages.front().time++;
    CHECK(!ui::locknotice::unread(c, target));
    c.messages.front().time--;
    c.messages.front().outgoing = true;
    CHECK(!ui::locknotice::unread(c, target));
    c.messages.front().outgoing = false;
    c.id++;
    CHECK(!ui::locknotice::unread(c, target));
}

int main() { return jacce_test::runAll(); }

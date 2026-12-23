#include "check.h"
#include "history/RrcHistory.h"
#include "protocol/RrcReadCursor.h"
#include <array>
#include <cstring>

using Window = handheld::history::HistoryWindow;
namespace storage = handheld::storage;
namespace disk = storage::rrc;
namespace history = handheld::history::rrc;

// The host fixture supplies decoded spans for one room. Storage record checks,
// projections, pagination, query ownership and publication use production code.
rs_handheld_status_t rs_handheld_rrc_decode(const uint8_t*, size_t length, rs_handheld_rrc_view_t* out) {
    CHECK(length > 12);
    *out = {};
    out->meta.kind = 20;
    out->meta.timestamp_ms = 1234000;
    out->meta.source[0] = 4;
    out->room = {0, 9};
    out->nickname = {9, 3};
    out->text = {12, uint16_t(length - 12)};
    out->body_kind = 1;
    return RS_HANDHELD_OK;
}
rs_handheld_status_t rs_handheld_rrc_normalize(const uint8_t* data, size_t length, uint8_t,
                                                uint8_t* out, size_t capacity, size_t* size) {
    CHECK(length <= capacity);
    std::memcpy(out, data, length);
    *size = length;
    return RS_HANDHELD_OK;
}
rs_handheld_status_t rs_handheld_rrc_storage_key(uint8_t kind, const uint8_t* data, size_t length, uint8_t out[16]) {
    CHECK(!kind && length == 9 && !std::memcmp(data, "localroom", 9));
    std::memset(out, 0, 16);
    out[0] = 3;
    return RS_HANDHELD_OK;
}
rs_handheld_status_t rs_handheld_rrc_destination_for_identity(const uint8_t[16], uint8_t out[16]) {
    std::memset(out, 0, 16);
    return RS_HANDHELD_OK;
}

namespace {
struct Fixture {
    const disk::Context ctx{{1}, {2}, {3}};
    Window h;
    uint8_t bytes[Window::ReadCapacity]{};

    Fixture() { h.open(ctx.conversation, 1, true); }

    void commit(const Window::Query& query, storage::Result result) {
        result.outcome = storage::Outcome::Committed;
        CHECK(history::project(ctx, query, result, bytes, sizeof bytes, 1));
        CHECK(h.admitted(query.nonce, {query.nonce, 0}));
        CHECK(h.result(query.nonce, result, bytes, result.length, 100));
        CHECK(h.released(query.nonce));
        CHECK(h.error() == Window::Error::None);
    }

    void page(uint32_t start, size_t count, uint32_t firstUnread, uint32_t total, bool more = false) {
        const auto q = h.next(100);
        CHECK(q.kind == Window::Kind::Page);
        if (q.kind != Window::Kind::Page) return;
        CHECK(count * sizeof(disk::Selector) <= sizeof bytes);
        storage::Result result;
        result.length = uint16_t(count * sizeof(disk::Selector));
        result.total = total;
        result.nextOffset = firstUnread;
        result.more = more;
        result.key.counter = count ? q.direction == storage::HistoryDirection::Before ? start : start + count - 1 : 0;
        for (size_t i = 0; i < count; ++i) {
            disk::Selector selector;
            selector.counter = start + i;
            std::memcpy(bytes + i * sizeof selector, &selector, sizeof selector);
        }
        commit(q, result);
    }

    void record(uint32_t counter, const std::string& message = "ok") {
        const auto q = h.next(100);
        CHECK(q.kind == Window::Kind::Record);
        CHECK_EQ(q.cursor.counter, counter);
        if (q.kind != Window::Kind::Record) return;
        const bool marker = message.empty();
        const std::string payload = marker ? std::string("HGB1") + std::string(16, 'x') : "localroomAda" + message;
        disk::Record record;
        CHECK(disk::Record::make(record, ctx, disk::Kind::Message,
                                 reinterpret_cast<const uint8_t*>(payload.data()), payload.size()));
        record.counter(counter);
        record.revision(1);
        record.flags(marker ? 1 : 0);
        record.seal();
        std::memcpy(bytes, record.bytes, record.length());
        storage::Result result;
        result.length = uint16_t(record.length());
        commit(q, result);
    }
};
}

TEST(three_unread_and_a_reconnect_marker_are_read_from_local_storage) {
    Fixture f;
    f.page(7, 4, 7, 4);
    f.record(7, "uno");
    f.record(8, "due");
    f.record(9, "tre");
    f.record(10, "");
    CHECK(f.h.visible());
    CHECK_EQ(f.h.firstUnread(), 7u);
    CHECK_EQ(f.h.spanCount(), 4u);
    if (f.h.spanCount() != 4) return;
    CHECK_EQ(std::string(f.h.text(0)), std::string("Ada / 040000000000\nuno"));
    CHECK_EQ(std::string(f.h.text(1)), std::string("Ada / 040000000000\ndue"));
    CHECK_EQ(std::string(f.h.text(2)), std::string("Ada / 040000000000\ntre"));
    CHECK(!(f.h.span(2)->flags & Window::Span::Read));
    CHECK(f.h.span(3)->flags & Window::Span::Read);
}

TEST(first_unread_can_precede_the_latest_selector_page) {
    Fixture f;
    f.page(19, 18, 5, 36, true);
    f.page(1, 18, 5, 36);
    for (uint32_t n = 5; n <= 12; ++n) f.record(n);
    CHECK(f.h.visible() && f.h.canOlder() && f.h.canNewer());
    CHECK_EQ(f.h.firstUnread(), 5u);
    f.h.acknowledgePublication(f.h.revision());
    CHECK(f.h.newer());
    for (uint32_t n = 13; n <= 18; ++n) f.record(n);
    CHECK_EQ(f.h.spanCount(), 6u);
    f.h.acknowledgePublication(f.h.revision());
    CHECK(f.h.newer());
    f.page(19, 18, 5, 36);
    for (uint32_t n = 19; n <= 26; ++n) f.record(n);
    CHECK_EQ(f.h.spanCount(), 8u);
    CHECK(f.h.canOlder() && f.h.canNewer());
}

TEST(unacknowledged_publication_does_not_block_reopening_or_switching_chats) {
    Fixture f;
    f.page(1, 0, 0, 0);
    CHECK(f.h.visible());
    f.h.close();
    f.h.open(f.ctx.conversation, 1, true);
    f.page(3, 1, 3, 1);
    f.record(3);
    CHECK(f.h.visible() && f.h.spanCount() == 1);
    uint8_t other[16]{9};
    f.h.open(other, 1);
    const auto q = f.h.next(200);
    CHECK(q.kind == Window::Kind::Page);
    CHECK(!f.h.visible());
    CHECK(f.h.admitted(q.nonce, {123, 0}));
    f.h.close();
    f.h.open(f.ctx.conversation, 1, true);
    CHECK(f.h.next(210).kind == Window::Kind::None);
    CHECK(f.h.result(q.nonce, {}, nullptr, 0, 220));
    CHECK(f.h.released(q.nonce));
    f.page(4, 1, 4, 1);
    f.record(4, std::string(300, 'x'));
    CHECK(f.h.visible() && f.h.span(0) && f.h.span(0)->more());
}

TEST(direct_chat_keeps_its_newest_page_policy) {
    Fixture f;
    f.h.open(f.ctx.conversation, 1);
    f.page(1, 18, 2, 18);
    for (uint32_t n = 11; n <= 18; ++n) f.record(n);
    CHECK(f.h.visible() && f.h.canOlder() && !f.h.canNewer());
}

TEST(full_detail_recovers_the_tail_of_a_truncated_preview_only_for_its_room) {
    Fixture f;
    const std::string body = std::string(320, 'x') + "\nultima riga · fine";
    f.page(5, 1, 5, 1);
    f.record(5, body);
    CHECK(f.h.visible() && f.h.span(0) && f.h.span(0)->more());

    const std::string payload = "localroomAda" + body;
    disk::Record record;
    CHECK(disk::Record::make(record, f.ctx, disk::Kind::Message,
                             reinterpret_cast<const uint8_t*>(payload.data()), payload.size()));
    record.counter(5);
    record.revision(1);
    record.seal();
    handheld::rrc::MessageDetail detail{};
    CHECK(history::detail(record, f.ctx, detail));
    CHECK_EQ(detail.counter, 5u);
    CHECK_EQ(detail.length, body.size());
    CHECK_EQ(std::string(detail.text, detail.length), body);
    auto other = f.ctx;
    other.conversation[0] = 9;
    CHECK(!history::detail(record, other, detail));
}

TEST(only_complete_visible_incoming_messages_advance_the_cursor) {
    struct Line {
        uint32_t id;
        bool outgoing = false, system = false, unavailable = false, truncated = false;
        std::string text = "ok";
    };
    using handheld::rrc::readableThrough;
    std::vector<Line> lines{{5}, {6, true}, {8}, {9, false, true}, {10}};
    CHECK_EQ(readableThrough(lines, 5, 10), 10u);
    CHECK_EQ(readableThrough(lines, 5, 8), 8u);
    CHECK_EQ(readableThrough(lines, 5, 9), 0u);
    CHECK_EQ(readableThrough(lines, 4, 10), 0u);
    CHECK_EQ(readableThrough(lines, 0, 10), 0u);
    CHECK_EQ(readableThrough(lines, 5, 11), 0u);
    lines[2].truncated = true;
    CHECK_EQ(readableThrough(lines, 5, 10), 5u);
    lines[0].unavailable = true;
    CHECK_EQ(readableThrough(lines, 5, 10), 0u);
    lines.clear();
    CHECK_EQ(readableThrough(lines, 5, 10), 0u);
}

TEST(jump_to_latest_acknowledges_earlier_pages_only_after_reaching_the_tail) {
    struct Line { uint32_t id; };
    using handheld::rrc::latestThrough;
    std::vector<Line> lines{{91}, {95}, {100}};
    CHECK_EQ(latestThrough(lines, 1, true), 0u);
    CHECK_EQ(latestThrough(lines, 1, false), 100u);
    CHECK_EQ(latestThrough(lines, 95, false), 100u);
    CHECK_EQ(latestThrough(lines, 101, false), 0u);
    CHECK_EQ(latestThrough(lines, 0, false), 0u);
    lines.clear();
    CHECK_EQ(latestThrough(lines, 1, false), 0u);
}

TEST(room_reply_filter_keeps_chat_and_private_messages) {
    using handheld::rrc::hubText::roomReply;
    rs_handheld_rrc_view_t v{};
    v.room.length = 9;
    v.meta.kind = 21;
    CHECK(roomReply(v));
    v.meta.kind = 40;
    CHECK(roomReply(v));
    v.meta.kind = 20;
    CHECK(!roomReply(v));
    v.meta.kind = 22;
    CHECK(!roomReply(v));
    v.meta.kind = 21;
    v.room.length = 0;
    v.meta.has_destination = 1;
    CHECK(!roomReply(v));
}

int main() { return jacce_test::runAll(); }

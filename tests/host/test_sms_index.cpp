#include "SmsIndex.h"
#include <cassert>
#include <set>

namespace {
struct Locator {
    uint32_t offset = 0;
    uint16_t length = 0;
    uint8_t source = 0, flags = 0;
    bool valid() const { return source != 0 && length != 0; }
};
using Index = jacce::fw::sms::Index<Locator>;
using Pos = Index::Position;
using Record = Index::Record;
Record make(uint32_t id, unsigned conv = 1) {
    return {uint64_t(80000 + id), int64_t(id / 3), conv, id,
            {id * 211, 210, uint8_t(1 + id % 5), 1}};
}
}

int main() {
    Index index;
    assert(index.page(1, Pos::Open).count == 0);
    for (unsigned i = 321; i; --i) {
        auto row = make(i);
        assert(index.insert(row, i % 4 == 0, i == 31 || i > 100));
        assert(index.atLocation(row.location, i % 4 == 0)->id == i);
    }
    assert(index.insert(make(500, 2), false, true));
    assert(!index.insert(make(31), false, true));
    assert(index.byKey(80031)->id == 31 && index.size() == 322);
    assert(index.preview(1)->id == 321 && index.preview(2)->id == 500);
    auto page = index.page(1, Pos::Open);
    assert(page.ids[0] <= 31 && page.ids[page.count - 1] >= 31);
    assert(page.older && page.newer);
    auto exact = index.page(1, Pos::Open, 122);
    assert(exact.ids[0] <= 122 && exact.ids[exact.count - 1] >= 122);

    // Every record is reachable in both directions without overlap.
    std::set<unsigned> ids;
    page = index.page(1, Pos::Latest);
    for (;;) {
        assert(page.count && page.count <= Index::PageSize);
        for (size_t i = 0; i < page.count; ++i) assert(ids.insert(page.ids[i]).second);
        if (!page.older) break;
        page = index.page(1, Pos::Older, page.ids[0]);
    }
    assert(ids.size() == 321);
    unsigned last = 0;
    for (;;) {
        for (size_t i = 0; i < page.count; ++i) assert(page.ids[i] == ++last);
        if (!page.newer) break;
        page = index.page(1, Pos::Newer, page.ids[page.count - 1]);
    }
    assert(last == 321);

    uint32_t visible[] = {101, 102};
    auto inserted = make(701);
    inserted.time = 33;
    assert(index.insert(inserted, false, true));
    assert(!index.markVisible(1, visible, 2, [](const uint64_t*, size_t) { return false; }));
    assert(index.byId(101)->unread() && index.byId(102)->unread());
    assert(!index.markVisible(2, visible, 2, [](const uint64_t*, size_t) { return true; }));
    std::set<uint64_t> saved;
    assert(index.markVisible(1, visible, 2, [&](const uint64_t* keys, size_t count) {
        saved.insert(keys, keys + count);
        return true;
    }));
    assert(!index.byId(101)->unread() && !index.byId(102)->unread());
    assert(index.byId(103)->unread() && index.byId(701)->unread() && index.byId(500)->unread());
    assert(!index.byId(104)->unread() && index.byId(104)->outgoing());
    assert(index.byId(101)->source().flags == 1);

    // Reconstruct from the journal flag plus committed receipt keys.
    Index reboot;
    for (unsigned i : {101u, 102u, 103u, 104u}) {
        auto row = make(i);
        if (i == 104) row.location.flags = 0;
        assert(reboot.insert(row, false, (row.location.flags & 1) && !saved.count(row.key)));
    }
    assert(!reboot.byId(101)->unread() && !reboot.byId(102)->unread());
    assert(reboot.byId(103)->unread() && !reboot.byId(104)->unread());
    assert(reboot.preview(1)->id == 103);
    auto unsaved = make(900);
    unsaved.location = {};
    assert(reboot.insert(unsaved, false, true));
    assert(!reboot.markVisible(1, &unsaved.id, 1, [](const uint64_t*, size_t) { return true; }));
    assert(reboot.byId(900)->unread());
}

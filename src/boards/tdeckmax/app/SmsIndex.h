#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>

// Stable message IDs survive inserts and page changes. Only the current
// viewport, unsaved records and pending sends need the actual text.
namespace jacce::fw::sms {

template<class Locator> class Index {
public:
    static constexpr size_t PageSize = 12;
    static constexpr uint8_t Outgoing = 0x80, Unread = 0x40;
    static constexpr uint8_t LegacyInbox = 4, LegacyOutbox = 5;
    struct Record {
        uint64_t key = 0;
        int64_t time = 0;
        uint32_t conv = 0, id = 0;
        Locator location{};
        bool outgoing() const { return (location.flags & Outgoing) != 0; }
        bool unread() const { return (location.flags & Unread) != 0; }
        Locator source() const {
            auto loc = location;
            loc.flags &= ~(Outgoing | Unread);
            return loc;
        }
    };
    static_assert(sizeof(Record) == 32, "Keep SMS history independent of payload length");
    struct Page {
        uint32_t ids[PageSize]{};
        size_t count = 0;
        bool older = false, newer = false;
    };
    enum class Position { Open, Older, Newer, Latest, Anchor };

    size_t size() const { return used_; }

    Record* byKey(uint64_t key) {
        if (key) for (size_t i = 0; i < used_; ++i)
            if (data_[i].key == key && !data_[i].outgoing()) return &data_[i];
        return nullptr;
    }
    const Record* byId(uint32_t id) const {
        for (size_t i = 0; i < used_; ++i)
            if (data_[i].id == id) return &data_[i];
        return nullptr;
    }
    Record* byId(uint32_t id) {
        return const_cast<Record*>(static_cast<const Index&>(*this).byId(id));
    }
    const Record* atLocation(const Locator& loc, bool outgoing) const {
        if (!loc.valid()) return nullptr;
        for (size_t i = 0; i < used_; ++i) {
            const auto& row = data_[i];
            if (row.outgoing() == outgoing && row.location.source == loc.source &&
                row.location.offset == loc.offset && row.location.length == loc.length) return &row;
        }
        return nullptr;
    }
    bool insert(Record record, bool outgoing, bool unread) {
        if (!record.conv || !record.id || (!outgoing && byKey(record.key))) return false;
        if (used_ == capacity_) {
            const size_t next = capacity_ ? capacity_ + capacity_ / 2 : 32;
            if (next <= capacity_ || next > SIZE_MAX / sizeof(Record)) return false;
            std::unique_ptr<Record[]> buffer(new (std::nothrow) Record[next]);
            if (!buffer) return false;
            if (used_) std::copy_n(data_.get(), used_, buffer.get());
            data_.swap(buffer);
            capacity_ = next;
        }
        record.location.flags &= ~(Outgoing | Unread);
        if (outgoing) record.location.flags |= Outgoing;
        else if (unread) record.location.flags |= Unread;
        auto* end = data_.get() + used_;
        auto* pos = std::lower_bound(data_.get(), end, record, [](const Record& a, const Record& b) {
            if (a.conv != b.conv) return a.conv < b.conv;
            if (a.time != b.time) return a.time < b.time;
            return a.id < b.id;
        });
        std::move_backward(pos, end, end + 1);
        *pos = record;
        ++used_;
        return true;
    }

    const Record* preview(uint32_t conv) const {
        auto [first, end] = range(conv);
        if (first == end) return nullptr;
        for (size_t i = end; i > first; --i) if (data_[i - 1].unread()) return &data_[i - 1];
        return &data_[end - 1];
    }
    Page page(uint32_t conv, Position position, uint32_t anchor = 0) const {
        Page result;
        auto [first, end] = range(conv);
        if (first == end) return result;
        size_t begin = end;
        if (position != Position::Latest && anchor) {
            for (size_t i = first; i < end; ++i) if (data_[i].id == anchor) { begin = i; break; }
        }
        size_t stop = end;
        if (position == Position::Older && begin != end) stop = begin;
        if (position == Position::Newer && begin != end) ++begin;
        if (position == Position::Open && begin == end)
            for (size_t i = first; i < end; ++i) if (data_[i].unread()) { begin = i; break; }
        if (position == Position::Older || begin == end || position == Position::Latest)
            begin = stop - std::min(PageSize, stop - first);
        else if (position == Position::Open)
            begin = first + ((begin - first) / PageSize) * PageSize;
        stop = std::min(stop, begin + PageSize);
        for (size_t i = begin; i < stop; ++i) result.ids[result.count++] = data_[i].id;
        result.older = begin > first;
        result.newer = stop < end;
        return result;
    }

    // Only acknowledge the exact IDs passed by the foreground renderer,
    // never an index interval susceptible to concurrent inserts.
    template<class Save>
    bool markVisible(uint32_t conv, const uint32_t* ids, size_t count, Save save) {
        if (!count || count > PageSize) return false;
        uint64_t keys[PageSize];
        Record* rows[PageSize];
        for (size_t i = 0; i < count; ++i) {
            auto* row = byId(ids[i]);
            if (!row || row->conv != conv || !row->unread() || !row->key || !row->location.valid()) return false;
            if (std::find(ids, ids + i, ids[i]) != ids + i) return false;
            keys[i] = row->key;
            rows[i] = row;
        }
        if (!save(keys, count)) return false;
        for (size_t i = 0; i < count; ++i) rows[i]->location.flags &= ~Unread;
        return true;
    }
private:
    std::pair<size_t, size_t> range(uint32_t conv) const {
        if (!used_) return {0, 0};
        const auto* start = data_.get();
        const auto* end = start + used_;
        const auto* lo = std::lower_bound(start, end, conv, [](const Record& r, uint32_t v) { return r.conv < v; });
        const auto* hi = std::upper_bound(lo, end, conv, [](uint32_t v, const Record& r) { return v < r.conv; });
        return {size_t(lo - start), size_t(hi - start)};
    }
    std::unique_ptr<Record[]> data_;
    size_t used_ = 0, capacity_ = 0;
};

} // namespace jacce::fw::sms

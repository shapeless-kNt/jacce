#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace jacce::modem {

class Cmux {
public:

    static constexpr uint8_t kFlag = 0xF9;
    static constexpr uint8_t kEa = 0x01, kCr = 0x02, kPf = 0x10;
    static constexpr uint8_t kDm = 0x0F, kSabm = 0x2F, kDisc = 0x43, kUa = 0x63, kUih = 0xEF;
    static constexpr size_t kLimitInfo = 1500;
    static constexpr size_t kTxChunk = 127;

    class Sink {
    public:
        virtual ~Sink() = default;
        virtual void onCmuxData(uint8_t dlci, const uint8_t* data, size_t len) = 0;
        virtual void onCmuxControl(uint8_t dlci, uint8_t type) = 0;
        virtual void onCmuxMuxMessage(const uint8_t*  , size_t  ) {}
    };
    using Writer = std::function<void(const uint8_t*, size_t)>;

    Cmux(Writer write, Sink& sink) : write_(std::move(write)), sink_(sink) {}

    static uint8_t fcs(const uint8_t* bytes, size_t n);

    void sabm(uint8_t dlci);
    void disc(uint8_t dlci);
    void send(uint8_t dlci, const uint8_t* data, size_t len);
    void feed(const uint8_t* data, size_t len);
    void reset();
    void expirePartial() {
        if (st_ != St::Hunt && st_ != St::Address) drop();
    }

    uint32_t badFrames() const { return bad_; }
    uint32_t goodFrames() const { return good_; }
    uint32_t shortFcsFrames() const { return short_fcs_; }

private:
    enum class St : uint8_t { Hunt, Address, Control, Len1, Len2, Info, Fcs, End };
    void control(uint8_t dlci, uint8_t type);
    void finish();
    void drop();

    Writer write_;
    Sink& sink_;
    St st_ = St::Hunt;
    uint8_t hdr_[4] = {};
    size_t hdr_n_ = 0;
    size_t len_ = 0;
    uint8_t fcs_ = 0;
    std::vector<uint8_t> info_;
    uint32_t bad_ = 0, good_ = 0, short_fcs_ = 0;
};

}

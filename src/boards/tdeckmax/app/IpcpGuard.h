#pragma once

#include <cstddef>
#include <cstdint>

namespace jacce::fw::phone {

// Some A76xx PDP configurations alternate IPCP Configure-Reject and
// Configure-Nak indefinitely. Observe only the opening PPP handshake.
// Validate the RFC 1662 FCS across arbitrary DLCI 2 fragments, retaining
// just the header. Never inspect or modify negotiated addresses or DNS.
class IpcpGuard {
public:
    static constexpr unsigned limit = 32;
    static constexpr uint32_t windowMs = 3000;

    void feed(const uint8_t* bytes, size_t size, uint32_t now) {
        for (size_t i = 0; i < size; ++i) {
            uint8_t b = bytes[i];
            if (b == 0x7e) {
                if (inside_ && !escaped_ && fcs_ == 0xf0b8) finish(now);
                inside_ = true;
                escaped_ = false;
                size_ = 0;
                fcs_ = 0xffff;
                continue;
            }
            if (!inside_) continue;
            if (escaped_) {
                escaped_ = false;
                b ^= 0x20;
            } else if (b == 0x7d) {
                escaped_ = true;
                continue;
            }
            if (size_ == 0x10005u) {
                inside_ = false;
                continue;
            }
            if (size_ < 6 || (size_ < sizeof header_ && header_[0] == 0xff && header_[1] == 3))
                header_[size_] = b;
            ++size_;
            fcs_ ^= b;
            for (unsigned bit = 0; bit < 8; ++bit)
                fcs_ = uint16_t((fcs_ >> 1) ^ ((fcs_ & 1) ? 0x8408 : 0));
        }
    }

    bool stalled() const { return refusals_ >= limit; }
    bool terminated() const { return terminated_; }

private:
    void finish(uint32_t now) {
        // Address and control may be compressed. IPCP 0x8021 always
        // has a two-byte protocol field. Never count IPv6CP or LCP.
        if (size_ < 8) return;
        const unsigned offset = header_[0] == 0xff && header_[1] == 3 ? 2 : 0;
        const auto* p = header_ + offset;
        if (size_ < offset + 8 || p[1] != 0x21) return;
        const unsigned length = (unsigned(p[4]) << 8) | p[5];
        if (length < 4 || length + offset + 4 != size_) return;
        // The one LCP Terminate-Request used after a host reset has ID 71.
        // An echoed request, an unrelated reply or bad FCS cannot confirm it.
        if (p[0] == 0xc0 && p[2] == 6 && p[3] == 71) terminated_ = true;
        if (p[0] != 0x80) return;
        if (p[2] == 2) {
            refusals_ = 0;
        } else if (p[2] == 3 || p[2] == 4) {
            if (!refusals_ || uint32_t(now - first_) >= windowMs) {
                first_ = now;
                refusals_ = 0;
            }
            if (refusals_ < limit) ++refusals_;
        }
    }

    uint8_t header_[8]{};
    uint16_t fcs_ = 0xffff;
    unsigned size_ = 0, refusals_ = 0;
    uint32_t first_ = 0;
    bool inside_ = false, escaped_ = false, terminated_ = false;
};

} // namespace jacce::fw::phone

#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace jacce::fw::drives {
constexpr uint32_t Sector = 512;
constexpr uint32_t Page = 16384;
constexpr uint32_t MinSectors = 1024, MaxSectors = 8192;

// Both LUNs go through this boundary. Host bytes can only address logical
// sectors of an unlocked data volume, never firmware or a partition table.
struct Volume {
    using Io = bool (*)(bool write, uint32_t sector, uint8_t* data, uint32_t count);
    Io io = nullptr;
    bool (*sync)() = nullptr;
    uint32_t sectors = 0;
    bool ejected = false, prevent = false;
    bool (*checkpoint)() = nullptr;

    bool ready() const { return io && sync && sectors && !ejected; }
    bool transfer(bool write, uint32_t lba, uint32_t offset, uint8_t* data, uint32_t length) const {
        if (!ready() || !data || !length || offset || length % Sector ||
            lba >= sectors || length / Sector > sectors - lba) return false;
        return io(write, lba, data, length / Sector);
    }
    bool eject() {
        if (prevent || !ready() || !sync() || (checkpoint && !checkpoint())) return false;
        ejected = true;
        return true;
    }
};

// A new removable FAT12 superfloppy. Use 4 KiB clusters, 2 reserved
// sectors, two four-sector FATs and 224 root entries. Data starts at LBA 24.
inline void put16(uint8_t* p, uint16_t n) { p[0] = uint8_t(n); p[1] = uint8_t(n >> 8); }
inline void blank(uint8_t* p, uint32_t sectors, uint32_t serial) {
    std::memset(p, 0, Page);
    p[0]=0xeb; p[1]=0x3c; p[2]=0x90; std::memcpy(p+3, "JACCE   ", 8);
    put16(p+11, Sector); p[13]=8; put16(p+14, 2); p[16]=2;
    put16(p+17, 224); put16(p+19, uint16_t(sectors)); p[21]=0xf8;
    put16(p+22, 4); put16(p+24, 32); put16(p+26, 2);
    p[36]=0x80; p[38]=0x29;
    put16(p+39, uint16_t(serial)); put16(p+41, uint16_t(serial>>16));
    std::memcpy(p+43, "INTERNAL   FAT12   ", 19);
    p[62]=0xeb; p[63]=0xfe; p[510]=0x55; p[511]=0xaa;
    for (unsigned i : {2u,6u}) {
        p[Sector*i]=0xf8; p[Sector*i+1]=0xff; p[Sector*i+2]=0xff;
    }
    std::memcpy(p+Sector*10, "INTERNAL   ", 11);
    p[Sector*10+11]=8;
}

// LittleFS allocates five 4 KiB blocks per full page. Leave headroom for
// metadata, COW updates, the phone journal and the application itself.
inline uint32_t capacity(size_t freeBytes) {
    constexpr size_t reserve = 1536 * 1024;
    if (freeBytes <= reserve) return 0;
    const auto pages = std::min<size_t>(MaxSectors*Sector/Page, (freeBytes-reserve)/(Page+4096));
    const auto sectors = uint32_t(pages * (Page/Sector));
    return sectors < MinSectors ? 0 : sectors;
}
inline bool validSize(uint32_t n) {
    return n >= MinSectors && n <= MaxSectors && n % (Page/Sector) == 0;
}

// Sparse pages prevent one random sector update from copying an entire
// LittleFS file. A successful write is durable before the host sees status.
template<class Store>
bool transferPages(Store& store, uint8_t* scratch, uint32_t sectors, bool write,
                   uint32_t lba, uint8_t* data, uint32_t count) {
    if (!scratch || !data || !validSize(sectors) || !count || lba >= sectors || count > sectors-lba) return false;
    constexpr uint32_t per = Page/Sector;
    while (count) {
        const uint32_t page = lba/per, offset = lba%per;
        const uint32_t n = std::min(count, per-offset);
        const size_t bytes = n*Sector;
        if (write) {
            if (n == per) {
                if (!store.save(page,data)) return false;
            } else {
                if (!store.read(page, 0, scratch, Page)) return false;
                std::memcpy(scratch+offset*Sector, data, bytes);
                if (!store.save(page,scratch)) return false;
            }
        } else if (!store.read(page,offset*Sector,data,bytes)) return false;
        lba+=n; data+=bytes; count-=n;
    }
    return true;
}

// Bus reset, configuration changes and selective suspend are not unplug
// events. Require seven consecutive negative charger samples at 100 ms.
// A failed I2C transaction (-1) is never evidence of removal.
class StorageSession {
    uint32_t last_ = 0;
    uint8_t absent_ = 0;
    bool ejecting_ = false;
    uint32_t ejectedAt_ = 0;
public:
    bool finished(uint32_t now,bool allEjected) {
        if (!allEjected) { ejecting_=false; return false; }
        if (!ejecting_) { ejecting_=true; ejectedAt_=now; }
        return now-ejectedAt_>=350;
    }
    bool unplugged(uint32_t now, int vbus) {
        if (now-last_ < 100) return false;
        last_=now;
        if (vbus!=0) absent_=0;
        else if (++absent_ >= 7) return true;
        return false;
    }
};

// One successful device unlock may also satisfy a storage passcode only
// in the same cable session. Never carry the PIN itself through the UI.
class RecentUnlock {
    uint32_t session_=0, acceptedAt_=0;
    bool accepted_=false;
public:
    void begin(uint32_t session) { session_=session; accepted_=false; }
    void finish(uint32_t now, bool success) {
        accepted_=success && session_!=0;
        acceptedAt_=now;
    }
    bool take(uint32_t session, uint32_t now) {
        const bool ok=accepted_ && session_==session && now-acceptedAt_<5000;
        begin(0);
        return ok;
    }
};

// Before authorization the charger is our only cable signal. Retire
// a session on the first loss, so a reconnect cannot resume a PIN prompt,
// a partially received configuration or an already approved data mode.
class HostConnection {
    uint32_t serial_ = 0;
public:
    bool poll(int vbus, uint32_t& current) {
        // A failed charger read cannot establish or end a connection.
        if (vbus < 0) return false;
        const bool attached = vbus == 1;
        if (attached == bool(current)) return false;
        if (attached && !++serial_) ++serial_;
        current=attached ? serial_ : 0;
        return true;
    }
};
}

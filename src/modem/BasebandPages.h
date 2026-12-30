#pragma once
#include "BasebandPackage.h"
#include <cstdint>

namespace jacce::modem::package {
// Reserve the whole delta before accepting any bytes. Neither USB nor SD
// remains a data source once the owner has confirmed the digest.
class Pages {
    uint8_t** pages_ = nullptr;
    size_t size_ = 0;
    void (*free_)(void*) = nullptr;

    void clear() {
        if (!pages_) return;
        for (size_t i=0; i<size_; i+=width) free_(pages_[i/width]);
        free_(pages_);
        pages_ = nullptr;
        size_ = 0;
    }
public:
    static constexpr size_t width = 16*1024;
    Pages() = default;
    Pages(const Pages&) = delete;
    Pages& operator=(const Pages&) = delete;
    ~Pages() { clear(); }

    bool reserve(size_t bytes, void* (*allocate)(size_t), void (*dispose)(void*)) {
        if (pages_ || bytes<1024 || bytes>maxSize || !allocate || !dispose) return false;
        pages_ = static_cast<uint8_t**>(allocate(((bytes+width-1)/width)*sizeof(*pages_)));
        if (!pages_) return false;
        free_ = dispose;
        while (size_<bytes) {
            const size_t n = bytes-size_ < width ? bytes-size_ : width;
            auto* p = static_cast<uint8_t*>(allocate(n));
            if (!p) { clear(); return false; }
            pages_[size_/width] = p;
            size_ += n;
        }
        return true;
    }
    size_t size() const { return size_; }
    // A caller can use only a complete in-bounds span within one page.
    // All producers write aligned 256 B or 4 KiB blocks plus a short tail.
private:
    uint8_t* span(size_t offset, size_t n) const {
        if (offset>=size_ || !n || n>size_-offset || n>width-offset%width) return nullptr;
        return pages_[offset/width]+offset%width;
    }
public:
    uint8_t* at(size_t offset, size_t n) { return span(offset,n); }
    const uint8_t* at(size_t offset, size_t n) const { return span(offset,n); }
    template<class Consume>
    bool visit(Consume consume) const {
        for (size_t i=0; i<size_; i+=width) {
            const size_t n = size_-i < width ? size_-i : width;
            if (!consume(static_cast<const uint8_t*>(pages_[i/width]),n)) return false;
        }
        return size_!=0;
    }
};
} // namespace jacce::modem::package

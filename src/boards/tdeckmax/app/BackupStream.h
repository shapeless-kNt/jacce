#pragma once
#include <cstddef>
#include <cstdint>

namespace jacce::fw::backup {
struct Writer {
    virtual ~Writer() = default;
    virtual bool write(const void*, size_t) = 0;
};
struct Reader {
    virtual ~Reader() = default;
    virtual bool read(void*, size_t) = 0;
};
}

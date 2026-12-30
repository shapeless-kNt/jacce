#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace jacce::ui::tasks {
struct Heap {
    size_t free=0, largest=0;
};
struct Memory {
    Heap internal, external, display;
    uint32_t failures=0;
};
// Values describe separate owners. Reserved stacks are reusable, not
// necessarily returned to the general heap when their worker becomes idle.
struct Work {
    size_t bytes=0;
    bool running=false;
};
inline size_t bytes(const std::string& value) {
    // Exclude the inline buffer, which belongs to the string object itself.
    return value.capacity()>std::string{}.capacity() ? value.capacity()+1 : 0;
}
struct Page {
    static constexpr unsigned count=4;
    unsigned first=0, total=0;
    void clamp() { if(first>=total) first=total ? (total-1)/count*count : 0; }
    bool next() const { return first+count<total; }
};
#ifdef ARDUINO
// The first four fields are zero until a failure. The request size is in
// bytes, caps is the IDF mask and ms is uptime in milliseconds. Boot stages
// follow the boot trace, with stage 14 reserved for power configuration.
struct AllocationFailure {
    uint32_t size=0, caps=0, ms=0, stage=0;
    // Available contiguous retention memory before power configuration,
    // and net retention bytes consumed across it (zero if memory grew).
    // Both are samples, since other tasks may run during configuration.
    uint32_t before=0, after=0;
};
AllocationFailure firstFailure();
Memory snapshot();
void init();
bool displayIntegrity();
size_t displayBytes(unsigned id);
uint32_t allocationFailures();
unsigned owner(unsigned id);
struct Scope {
    unsigned old;
    explicit Scope(unsigned id):old(owner(id)){}
    ~Scope(){owner(old);}
};
#else
inline Memory snapshot(){return {};}
inline size_t displayBytes(unsigned){return 0;}
inline uint32_t allocationFailures(){return 0;}
struct Scope { explicit Scope(unsigned){} };
#endif
}

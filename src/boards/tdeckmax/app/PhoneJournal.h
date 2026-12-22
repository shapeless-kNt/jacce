#pragma once
#include <ArduinoJson.h>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

namespace jacce::fw::phonejournal {
enum class Kind { Inbox, Outbox, Calls };

struct Locator {
    uint32_t offset = 0;
    uint16_t length = 0;
    uint8_t source = 0; // 1 internal flash, 2 retained SD .old, 3 current SD.
    uint8_t flags = 0;  // 1 initially unread, 2 appended during this boot.
    bool valid() const { return source != 0 && length != 0; }
};
static_assert(sizeof(Locator) == 8);

struct ScanCursor {
    bool failed = false;
    uint8_t stage = 0, retries = 0;
    uint32_t offset = 0, limit = 0;
    bool skip = false;
    std::string partial;
};

using Visitor = std::function<void(const JsonDocument&, Locator)>;
bool append(Kind kind, const JsonDocument& doc, const char* dedup = nullptr, bool* internal = nullptr);
bool append(Kind kind, const JsonDocument& doc, const char* dedup, bool* internal, Locator* loc);
void read(Kind kind, const std::function<void(const JsonDocument&)>& visit);
void scan(Kind kind, const Visitor& visit);
// Returns true at EOF. Use one fresh cursor per scan. After each call, the
// caller owns neither the shared bus nor a journal lock.
bool scanStep(Kind kind, ScanCursor& cursor, const Visitor& visit);
bool readAt(Kind kind, const Locator& loc, JsonDocument& out);
bool lookup(Kind kind, uint64_t key, Locator& loc);
bool markRead(const uint64_t* keys, size_t count);
bool isRead(uint64_t key);

}

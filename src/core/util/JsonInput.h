#pragma once

#include <ArduinoJson.h>
#include <cstddef>

namespace handheld {

// Use one JSON reader for in-memory payloads. The document owns
// parsed strings even when the caller clears its input immediately after use.
[[gnu::noinline]] inline DeserializationError readMemoryJson(
    JsonDocument& doc, const char* data, size_t length) {
    return deserializeJson(doc, data, length);
}

// Both String and std::string provide the exact byte count.
template<class Text>
inline DeserializationError readMemoryJson(JsonDocument& doc, const Text& input) {
    return readMemoryJson(doc, input.c_str(), input.length());
}

}

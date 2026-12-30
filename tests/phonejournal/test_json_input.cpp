#include <cassert>
#include <cstdint>
#include <string>

// Exercise the JSON string reader through its host-side interface.
struct String {
    const std::string& value;
    const char* c_str() const { return value.c_str(); }
    size_t length() const { return value.size(); }
    String& operator=(const char*);
    bool concat(const char*);
};
#define ARDUINOJSON_ENABLE_ARDUINO_STRING 1
#include "util/JsonInput.h"

static std::string encoded(const JsonDocument& doc) {
    std::string result;
    serializeJson(doc, result);
    return result;
}

static void check(std::string input) {
    JsonDocument fromStd, fromArduino, fromTerminated, text, record, mailbox;
    const String source{input};
    const auto previous = deserializeJson(fromStd, input);
    const auto previousArduino = deserializeJson(fromArduino, source);
    const auto previousMailbox = deserializeJson(fromTerminated, input.c_str());
    assert(handheld::readMemoryJson(text, input).code() == previous.code());
    assert(handheld::readMemoryJson(record, source).code() == previousArduino.code());
    assert(handheld::readMemoryJson(mailbox, input.c_str(), input.size()).code() == previousMailbox.code());
    // The phone journal wipes plaintext after parsing.
    input.assign(input.size(), '\0');
    assert(encoded(text) == encoded(fromStd));
    assert(encoded(record) == encoded(fromArduino));
    assert(encoded(mailbox) == encoded(fromTerminated));
}

int main() {
    using namespace std::string_literals;
    check("");
    check(R"([{"name":"Città","active":true,"id":18446744073709551615}])");
    check(R"({"text":"first\u0000last"})");
    check("{\"text\":\"first\0last\"}"s);
    check("[]\0[{\"name\":\"stale\"}]"s);
    check("\0{}"s);
    check("{\"text\":");
    check("[" + std::string(4094, ' ') + "]");
    JsonDocument doc;
    const char span[] = {'[', '1', ']'};
    assert(handheld::readMemoryJson(doc, span, 2) == DeserializationError::IncompleteInput);
    assert(!handheld::readMemoryJson(doc, span, 3));
    assert(doc[0] == 1);
    // UserConfig reports allocator failures separately from invalid JSON.
    struct Exhausted final : ArduinoJson::Allocator {
        void* allocate(size_t) override { return nullptr; }
        void deallocate(void*) override {}
        void* reallocate(void*, size_t) override { return nullptr; }
    } exhausted;
    JsonDocument limited(&exhausted);
    assert(handheld::readMemoryJson(limited, span, 3) == DeserializationError::NoMemory);
}

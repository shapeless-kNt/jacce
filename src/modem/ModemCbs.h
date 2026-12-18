#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace jacce::modem {

constexpr size_t kCbPageOctets = 88;
constexpr size_t kCbContentOctets = 82;

enum class CbError : uint8_t {
    None,
    BadHex,
    BadLength,
    BadPage,
    BadUdh,
};
const char* cbErrorName(CbError e);

struct CbPage {
    uint16_t serial = 0;
    uint8_t scope = 0;
    uint16_t message_code = 0;
    uint8_t update = 0;
    uint16_t message_id = 0;
    uint8_t dcs = 0;
    uint8_t page = 1, pages = 1;
    std::string language;
    std::string text;
    std::string data;
    bool binary = false;
    bool compressed = false;
    size_t replaced = 0;
};

CbError decodeCbPage(std::string_view hex, int length, CbPage& out);
CbError decodeCbPageBytes(const uint8_t* bytes, size_t len, CbPage& out);

struct CbMessage {
    uint16_t message_id = 0;
    uint16_t serial = 0;
    uint8_t scope = 0;
    uint16_t message_code = 0;
    uint8_t update = 0;
    uint8_t dcs = 0;
    std::string language;
    std::string text;
    std::string data;
    bool binary = false;
    uint8_t pages_total = 1;
    uint8_t pages_present = 1;
    bool incomplete = false;
};

struct CbConfig {
    size_t slots = 4;
    uint32_t timeout_ms = 5u * 60u * 1000u;
    size_t dedup_entries = 32;
    uint32_t dedup_ms = 24u * 60u * 60u * 1000u;
};

class CbAssembler {
public:
    explicit CbAssembler(const CbConfig& c = CbConfig{}) : cfg_(c) {}

    bool add(const CbPage& page, uint32_t now_ms, std::vector<CbMessage>& ready);
    void expire(uint32_t now_ms, std::vector<CbMessage>& ready);
    bool nextDeadline(uint32_t& at_ms) const;
    size_t pending() const { return slots_.size(); }

private:
    struct Slot {
        CbPage first;
        std::vector<CbPage> pages;
        std::vector<bool> have;
        uint32_t last_ms = 0;
    };
    struct Seen {
        uint16_t message_id;
        uint16_t serial;
        uint32_t at_ms;
    };
    bool seen(uint16_t mid, uint16_t serial, uint32_t now) const;
    void remember(uint16_t mid, uint16_t serial, uint32_t now);
    CbMessage finish(const Slot& s) const;

    CbConfig cfg_;
    std::vector<Slot> slots_;
    std::vector<Seen> seen_;
};

enum class WarningClass : uint8_t {
    None,
    EtwsEarthquakeTsunami,
    EtwsTest,
    Level1,
    Level2,
    Level3,
    Level4,
    Amber,
    MonthlyTest,
    Exercise,
    Operator,
    StateLocalTest,
    GeoFenceTrigger,
    Info,
    OtherPws,
};

struct WarningInfo {
    WarningClass cls = WarningClass::None;
    bool additional_language = false;
};

WarningInfo classifyMessageId(uint16_t id);

bool isDisplayedWarning(WarningClass c);

}

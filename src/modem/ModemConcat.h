#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ModemPdu.h"

namespace jacce::modem {

struct AssembledSms {
    std::string sender;
    bool sender_alnum = false;
    std::string text;
    std::string data;
    bool binary = false;
    bool flash = false;
    SmsTimestamp scts;
    uint8_t parts_total = 1;
    uint8_t parts_present = 1;
    bool incomplete = false;
    std::vector<uint16_t> sim_indices;
    uint64_t dedup_key = 0;
};

struct ConcatConfig {
    size_t slots = 4;
    uint8_t max_parts = 16;
    uint32_t timeout_ms = 30u * 60u * 1000u;
};

class ConcatAssembler {
public:
    using Config = ConcatConfig;

    explicit ConcatAssembler(const Config& c = Config{}) : cfg_(c) {}

    void add(const SmsPdu& pdu, uint16_t sim_index, uint64_t pdu_hash, uint32_t now_ms, std::vector<AssembledSms>& ready);

    void expire(uint32_t now_ms, std::vector<AssembledSms>& ready);

    void flush(std::vector<AssembledSms>& ready);

    bool holdsIndex(uint16_t sim_index) const;
    size_t pending() const { return slots_.size(); }

    bool nextDeadline(uint32_t& at_ms) const;

private:
    struct Part {
        bool have = false;
        std::string text;
        std::string data;
        SmsTimestamp scts;
        uint64_t hash = 0;
    };
    struct Slot {
        std::string sender;
        bool sender_alnum = false;
        bool ref16 = false;
        uint16_t ref = 0;
        uint8_t total = 0;
        bool binary = false;
        bool flash = false;
        std::vector<Part> parts;
        std::vector<uint16_t> sim_indices;
        uint32_t created_ms = 0;
        uint32_t last_ms = 0;
    };

    AssembledSms finish(Slot& s) const;
    static AssembledSms single(const SmsPdu& pdu, uint16_t sim_index, uint64_t pdu_hash);

    Config cfg_;
    std::vector<Slot> slots_;
};

}

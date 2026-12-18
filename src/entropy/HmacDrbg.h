#pragma once

#include <cstddef>
#include <cstdint>

#include "Sha256.h"

namespace jacce::entropy {

class HmacDrbg {
public:

    static constexpr uint32_t kReseedInterval = 1024;

    static constexpr size_t kLimitRequest = (1u << 19) / 8;

    enum class Status : uint8_t { Ok, NotInstantiated, ReseedRequired, RequestTooLarge };

    ~HmacDrbg() { clear(); }

    void instantiate(const uint8_t* entropy, size_t entropy_len, const uint8_t* nonce, size_t nonce_len,
                     const uint8_t* personalization, size_t pers_len);
    Status reseed(const uint8_t* entropy, size_t entropy_len, const uint8_t* additional, size_t add_len);
    Status generate(uint8_t* out, size_t len, const uint8_t* additional = nullptr, size_t add_len = 0);

    bool instantiated() const { return instantiated_; }
    bool reseedDue() const { return reseed_counter_ > kReseedInterval; }
    void clear();

private:
    void update(const uint8_t* a, size_t a_len, const uint8_t* b, size_t b_len);

    uint8_t k_[Sha256::kDigest] = {};
    uint8_t v_[Sha256::kDigest] = {};
    uint32_t reseed_counter_ = 0;
    bool instantiated_ = false;
};

}

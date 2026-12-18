#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>

#include "HealthTests.h"
#include "HmacDrbg.h"

namespace jacce::entropy {

class TrueEntropySource {
public:
    virtual ~TrueEntropySource() = default;
    virtual bool open() = 0;
    virtual void read(uint8_t* out, size_t len) = 0;
    virtual void close() = 0;
};

class Entropy {
public:
    struct Config {
        double claimed_h_bits = 1.0;
        int alpha_log2 = -20;
        uint32_t startup_samples = 1024;
        uint32_t security_bits = 256;
    };

    enum class Status : uint8_t { Ok, NotSeeded, SourceUnavailable, HealthFailure, DrbgError };

    explicit Entropy(TrueEntropySource& src) : Entropy(src, Config{}) {}
    Entropy(TrueEntropySource& src, const Config& cfg);

    Status seed(const uint8_t* personalization = nullptr, size_t pers_len = 0);

    Status reseed();

    Status fill(uint8_t* out, size_t len);

    bool seeded() const { std::lock_guard<std::recursive_mutex> g(mtx_); return drbg_.instantiated() && !health_failed_; }
    bool healthFailed() const { std::lock_guard<std::recursive_mutex> g(mtx_); return health_failed_; }
    const HealthTests& health() const { return health_; }
    uint32_t samplesPerSeed() const { return samples_per_seed_; }

private:
    Status collect(uint8_t* out, size_t len);

    mutable std::recursive_mutex mtx_;
    TrueEntropySource& src_;
    Config cfg_;
    HealthTests health_;
    HmacDrbg drbg_;
    uint32_t samples_per_seed_;
    bool health_failed_ = false;
};

void setGlobal(Entropy* e);
Entropy* global();

void fillOrAbort(uint8_t* out, size_t len);

}

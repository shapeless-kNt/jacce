#pragma once

#include <cstddef>
#include <cstdint>

namespace jacce::entropy {

class HealthTests {
public:
    static constexpr uint32_t kAptWindow = 512;

    HealthTests(double h_bits, int alpha_log2);

    bool feed(uint8_t sample);
    bool failed() const { return failed_; }
    void reset();

    uint32_t rctCutoff() const { return rct_cutoff_; }
    uint32_t aptCutoff() const { return apt_cutoff_; }

    static uint32_t computeRctCutoff(double h_bits, int alpha_log2);
    static uint32_t computeAptCutoff(double h_bits, int alpha_log2, uint32_t window);

private:
    uint32_t rct_cutoff_, apt_cutoff_;
    bool failed_ = false;
    bool have_last_ = false;
    uint8_t last_ = 0;
    uint32_t rct_count_ = 0;
    uint8_t apt_value_ = 0;
    uint32_t apt_count_ = 0;
    uint32_t apt_seen_ = 0;
};

}

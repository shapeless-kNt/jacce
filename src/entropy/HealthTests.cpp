#include "HealthTests.h"

#include <cmath>

namespace jacce::entropy {

uint32_t HealthTests::computeRctCutoff(double h_bits, int alpha_log2) {
    return 1 + uint32_t(std::ceil(double(-alpha_log2) / h_bits));
}

uint32_t HealthTests::computeAptCutoff(double h_bits, int alpha_log2, uint32_t window) {
    const double p = std::pow(2.0, -h_bits);
    const double alpha = std::ldexp(1.0, alpha_log2);
    const double lp = std::log(p), lq = std::log1p(-p);
    auto logPmf = [&](uint32_t k) {
        return std::lgamma(double(window) + 1) - std::lgamma(double(k) + 1) - std::lgamma(double(window - k) + 1) +
               double(k) * lp + double(window - k) * lq;
    };

    double tail = 0;
    uint32_t k = window;
    while (k > 0) {
        const double next = tail + std::exp(logPmf(k));
        if (next > alpha) break;
        tail = next;
        --k;
    }
    return 1 + k;
}

HealthTests::HealthTests(double h_bits, int alpha_log2)
    : rct_cutoff_(computeRctCutoff(h_bits, alpha_log2)),
      apt_cutoff_(computeAptCutoff(h_bits, alpha_log2, kAptWindow)) {}

void HealthTests::reset() {
    failed_ = false;
    have_last_ = false;
    rct_count_ = 0;
    apt_count_ = 0;
    apt_seen_ = 0;
}

bool HealthTests::feed(uint8_t x) {
    if (failed_) return false;

    if (have_last_ && x == last_) {
        if (++rct_count_ >= rct_cutoff_) failed_ = true;
    } else {
        last_ = x;
        have_last_ = true;
        rct_count_ = 1;
    }

    if (apt_seen_ == 0) {
        apt_value_ = x;
        apt_count_ = 1;
        apt_seen_ = 1;
    } else {
        if (x == apt_value_ && ++apt_count_ >= apt_cutoff_) failed_ = true;
        if (++apt_seen_ == kAptWindow) apt_seen_ = 0;
    }
    return !failed_;
}

}

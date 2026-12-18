#include "speech_signal.h"

#include <string.h>

static const double kVowels[5][3][2] = {
    {{1.6218415186464517, -0.93175457109937632}, {1.255383369486291, -0.9172329556106702}, {-0.6337249632700569, -0.87501199182325973}},
    {{1.9096700557048103, -0.95396920321152123}, {-0.43421184393320328, -0.92446525037625582}, {-1.3332337250688462, -0.87501199182325973}},
    {{1.8994535988793015, -0.95396920321152123}, {1.4971322991029792, -0.93175457109937632}, {-0.35056074211397348, -0.87501199182325973}},
    {{1.7796159905630071, -0.94650609254066753}, {0.24101359220280721, -0.92446525037625582}, {-0.68870269516908778, -0.87501199182325973}},
    {{1.7471505950897022, -0.93910136742429262}, {1.5254327322116945, -0.93175457109937632}, {-0.59207824815638566, -0.87501199182325973}},
};

static uint32_t next(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *state = x;
}

static double uniform(uint32_t *state) { return (double)(next(state) >> 8) / 16777216.0 * 2.0 - 1.0; }

void jacce_speech_signal(int16_t *out, size_t samples, uint32_t seed) {
    uint32_t rng = seed ? seed : 0x9e3779b9u;
    double y[3][2];
    double hp = 0.0, prev = 0.0;
    size_t n = 0;
    memset(y, 0, sizeof y);
    while (n < samples) {

        const int vowel = (int)(next(&rng) % 5u);
        const size_t fricative = (next(&rng) % 3u == 0) ? 600 + next(&rng) % 800u : 0;
        const size_t voiced = 1600 + next(&rng) % 2400u;
        const size_t gap = 400 + next(&rng) % 1600u;
        const double f0_start = 90.0 + (double)(next(&rng) % 140u);
        const double f0_end = f0_start * (0.75 + 0.5 * (double)(next(&rng) % 1000u) / 1000.0);
        const double level = 0.35 + 0.5 * (double)(next(&rng) % 1000u) / 1000.0;
        double phase = 0.0;
        size_t i;
        for (i = 0; i < fricative && n < samples; ++i, ++n) {

            const double ramp = i < 80 ? i / 80.0 : (fricative - i < 80 ? (fricative - i) / 80.0 : 1.0);
            const double noise = uniform(&rng);
            hp = noise - prev;
            prev = noise;
            double s = 0.18 * ramp * hp * 32767.0;
            out[n] = (int16_t)s;
        }
        for (i = 0; i < voiced && n < samples; ++i, ++n) {
            const double t = (double)i / (double)voiced;
            const double f0 = f0_start + (f0_end - f0_start) * t;

            double g;
            if (phase < 0.4) {
                const double u = phase / 0.4;
                g = u * u * (3.0 - 2.0 * u);
            } else if (phase < 0.56) {
                const double u = (phase - 0.4) / 0.16;
                g = 1.0 - u * u;
            } else {
                g = 0.0;
            }
            phase += f0 / 8000.0;
            if (phase >= 1.0) phase -= 1.0;
            const double envelope = i < 160 ? i / 160.0 : (voiced - i < 240 ? (voiced - i) / 240.0 : 1.0);
            double x = (g - 0.3) * envelope + 0.01 * uniform(&rng);
            int k;
            for (k = 0; k < 3; ++k) {
                const double v = x + kVowels[vowel][k][0] * y[k][0] + kVowels[vowel][k][1] * y[k][1];
                y[k][1] = y[k][0];
                y[k][0] = v;
                x = v * (k == 0 ? 0.4 : 0.25);
            }
            double s = level * x * 32767.0 * 1.5;
            if (s > 32767.0) s = 32767.0;
            if (s < -32768.0) s = -32768.0;
            out[n] = (int16_t)s;
        }
        for (i = 0; i < gap && n < samples; ++i, ++n) out[n] = 0;
        memset(y, 0, sizeof y);
    }
}

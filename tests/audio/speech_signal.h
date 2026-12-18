#ifndef JACCE_TESTS_SPEECH_SIGNAL_H
#define JACCE_TESTS_SPEECH_SIGNAL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void jacce_speech_signal(int16_t *out, size_t samples, uint32_t seed);

#ifdef __cplusplus
}
#endif

#endif

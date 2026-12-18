#include <pthread.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>

#include "Codec2Voice.h"
#include "speech_signal.h"

using namespace jacce::audio;

namespace {
constexpr size_t kStack = 256 * 1024;
constexpr unsigned char kPaint = 0xC5;
struct Job {
    bool encode;
    bool ok;
    double usPerFrame;
    uintptr_t base;
};

__attribute__((noinline)) uintptr_t stackHere() {
    volatile unsigned char here = 0;
    return reinterpret_cast<uintptr_t>(&here);
}

void* run(void* arg) {
    auto* job = static_cast<Job*>(arg);
    std::vector<uint8_t> raw(rs_handheld_voice_codec_size() + rs_handheld_voice_codec_align());
    const size_t align = rs_handheld_voice_codec_align();
    uint8_t* storage = raw.data() + ((align - reinterpret_cast<uintptr_t>(raw.data()) % align) % align);
    job->base = stackHere();
    job->ok = rs_handheld_voice_codec_init(storage, rs_handheld_voice_codec_size(), kMemoProfile) == RS_HANDHELD_OK;
    const size_t frames = 250;
    std::vector<int16_t> pcm(frames * kFrameSamples);
    jacce_speech_signal(pcm.data(), pcm.size(), 5);
    std::vector<uint8_t> bits(frames * kFrameBytes);
    for (size_t f = 0; f < frames && job->ok; ++f)
        job->ok = rs_handheld_voice_codec_encode_frame(storage, &pcm[f * kFrameSamples], kFrameSamples,
                                                       &bits[f * kFrameBytes], kFrameBytes) == RS_HANDHELD_OK;
    if (!job->encode && job->ok)
        job->ok = rs_handheld_voice_codec_init(storage, rs_handheld_voice_codec_size(), kMemoProfile) == RS_HANDHELD_OK;
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t f = 0; f < frames && job->ok; ++f)
        job->ok = job->encode ? rs_handheld_voice_codec_encode_frame(storage, &pcm[f * kFrameSamples], kFrameSamples,
                                                                     &bits[f * kFrameBytes], kFrameBytes) == RS_HANDHELD_OK
                              : rs_handheld_voice_codec_decode_frame(storage, &bits[f * kFrameBytes], kFrameBytes,
                                                                     &pcm[f * kFrameSamples], kFrameSamples) == RS_HANDHELD_OK;
    job->usPerFrame = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / frames;
    return nullptr;
}

size_t highWater(bool encode, double* us) {
    std::vector<unsigned char> stack(kStack, kPaint);
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstack(&attr, stack.data(), stack.size());
    Job job{encode, false, 0, 0};
    pthread_t thread;
    if (pthread_create(&thread, &attr, run, &job) != 0) return 0;
    pthread_join(thread, nullptr);
    pthread_attr_destroy(&attr);
    *us = job.usPerFrame;
    if (!job.ok) return 0;
    size_t untouched = 0;
    while (untouched < stack.size() && stack[untouched] == kPaint) ++untouched;
    const uintptr_t deepest = reinterpret_cast<uintptr_t>(stack.data()) + untouched;
    return job.base > deepest ? job.base - deepest : 0;
}
}

int main() {
    double encUs = 0, decUs = 0;
    const size_t enc = highWater(true, &encUs), dec = highWater(false, &decUs);
    std::printf("stack used by the codec calls (host x86-64): init+encode %zu bytes, init+decode %zu bytes\n", enc, dec);
    std::printf("host time per 40 ms frame: encode %.1f us, decode %.1f us\n", encUs, decUs);

    constexpr size_t kLimit = 20480;
    if (!enc || !dec || enc > kLimit || dec > kLimit) {
        std::fprintf(stderr, "stack probe FAILED (limit %zu bytes)\n", kLimit);
        return 1;
    }
    return 0;
}

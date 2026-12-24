#pragma once
#include <cstddef>
#include <cstdint>
#include "voice/PcmRate.h"
#include "voice/VoiceTypes.h"
namespace handheld::voice {

class AudioDevice {
public:
    bool prepare(uint8_t volume, bool record = false);
    bool capture(bool enabled);
    bool beginNote();
    bool readNote(uint8_t* output,bool& hardware);
    size_t read(int16_t* pcm, size_t samples);
    size_t write(const int16_t* pcm, size_t samples);

    uint32_t playedSamples() const { return _playedSamples; }
    bool drain(bool (*cancelled)(void*) = nullptr, void* context = nullptr);
    void volume(uint8_t value) { _volume=value; }
    void end();
    void flush();
    Code error() const { return _error; }
private:
    bool _ready=false, _capture=false, _rx=false, _tx=false;
    uint8_t _volume=70;
    uint32_t _writtenSamples=0, _playedSamples=0;
#ifdef RSCARDPUTER

    int16_t _io[1280]{};
    uint8_t _readBuffer=0, _readHalf=0;
#else
    int16_t _io[640]{};
#endif
    void* _events=nullptr;
    Code _error=Code::AudioUnavailable;
    bool inputHealthy();
    PcmRate _rate;
};
}

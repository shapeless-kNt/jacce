#include "voice/AudioDevice.h"
#include "audio/MasterVolume.h"
#include "audio/CodecRest.h"
#include "ui/MasterVolume.h"

#include <Arduino.h>
#include <Wire.h>

#include "hal/I2cBus.h"
#include <driver/i2s_std.h>
#include <driver/gpio.h>
#include <soc/gpio_reg.h>
#include <soc/io_mux_reg.h>
#include <hal/i2s_ll.h>
#include "ui/VoiceNote.h"

#include <algorithm>
#include <atomic>
#include <cstring>

#include "config/BoardConfig.h"

void jacceAudioSpeaker(bool on);

namespace { std::atomic<uint8_t> masterVolume{100}; }
void jacce::fw::audio::setMasterVolume(uint8_t percent) {
    masterVolume.store(jacce::audio::volumeClamp(percent), std::memory_order_relaxed);
}

namespace handheld::voice {
namespace {

constexpr uint32_t kRate = 16000;
constexpr size_t kMicSlot = 0;
constexpr size_t TxDescriptors = 4, TxSamples = 160;

constexpr size_t TxDrainBytes = (TxDescriptors + 1) * TxSamples * 2 * sizeof(int16_t);
constexpr uint32_t TxPendingSamples = TxDrainBytes / (4 * sizeof(int16_t));

i2s_chan_handle_t chan = nullptr;
bool softwareLaw=false;
bool chanRx = false;
std::atomic<bool> overflow{false};
uint32_t captureStartMs = 0, readsOk = 0;
double slotEnergy[2] = {0, 0};

bool IRAM_ATTR onOverflow(i2s_chan_handle_t, i2s_event_data_t*, void*) {
    overflow = true;
    return false;
}

bool reg(uint8_t address, uint8_t value) {
    const jacce::hal::I2cGuard i2c;
    Wire.beginTransmission(ES8311_I2C_ADDR);
    const bool sent = Wire.write(address) == 1 && Wire.write(value) == 1;
    return Wire.endTransmission() == 0 && sent;
}

int readCodecRegister(uint8_t address) {
    const jacce::hal::I2cGuard i2c;
    Wire.beginTransmission(ES8311_I2C_ADDR);
    if (Wire.write(address) != 1) {
        Wire.endTransmission();
        return -1;
    }
    if (Wire.endTransmission(false) != 0 ||
        Wire.requestFrom(uint8_t(ES8311_I2C_ADDR), uint8_t(1)) != 1) return -1;
    return Wire.read();
}

bool codec(bool capture) {
    const uint8_t setup[][2] = {{0x00, 0x80}, {0x01, 0x3f}, {0x02, 0x00}, {0x03, 0x10}, {0x04, 0x20}, {0x05, 0x00},
                                {0x06, 0x03}, {0x07, 0x00}, {0x08, 0xff}, {0x09, 0x0c}, {0x0a, 0x0c}, {0x0b, 0x00},
                                {0x0c, 0x00}, {0x0d, 0x01}, {0x10, 0x1f}, {0x11, 0x7f}, {0x12, 0x00}, {0x13, 0x10},
                                {0x14, 0x1a}, {0x15, 0x40}, {0x16, 0x24}, {0x17, 0xbf}, {0x1b, 0x0a}, {0x1c, 0x6a},
                                {0x32, 0xbf}, {0x37, 0x08}, {0x44, 0x58}, {0x45, 0x00}};
    bool ok = true;
    for (const auto& r : setup) ok = reg(r[0], r[1]) && ok;
    ok = reg(0x0e, capture ? 0x02 : 0x6a) && ok;
    ok = reg(0x31, capture ? 0x60 : 0x00) && ok;
    jacceAudioSpeaker(ok && !capture);
    return ok;
}

CodecRest codecRest(readCodecRegister);
bool codecPresent() {
    const jacce::hal::I2cGuard i2c;
    Wire.beginTransmission(ES8311_I2C_ADDR);
    return Wire.endTransmission() == 0;
}

// The codec rail stays on. Bias undriven I2S lines only between sessions.
// Never change direction, routing, or pulls already owned by another driver.
// Serialized by CodecRest ownership, except at boot before clients start.
void idleAudioPins(bool idle) {
    constexpr gpio_num_t pins[] = {gpio_num_t(ES8311_MCLK), gpio_num_t(ES8311_SCLK),
        gpio_num_t(ES8311_LRCK), gpio_num_t(ES8311_I2S_TX), gpio_num_t(ES8311_I2S_RX)};
    constexpr uint32_t mux[] = {IO_MUX_GPIO38_REG, IO_MUX_GPIO39_REG, IO_MUX_GPIO18_REG,
                                IO_MUX_GPIO40_REG, IO_MUX_GPIO17_REG};
    static_assert(ES8311_MCLK == 38 && ES8311_SCLK == 39 && ES8311_LRCK == 18 &&
                  ES8311_I2S_TX == 40 && ES8311_I2S_RX == 17);
    static uint8_t active = 0, sleep = 0;
    for (unsigned i = 0; i < 5; ++i) {
        const auto pin = pins[i];
        const unsigned bit = 1u << i;
        const auto cfg = REG_READ(mux[i]);
        if (idle) {
            const unsigned outputs = REG_READ(pin < 32 ? GPIO_ENABLE_REG : GPIO_ENABLE1_REG);
            if ((outputs & (1u << (pin % 32))) ||
                (cfg & (SLP_OE | FUN_PU | FUN_PD | SLP_PU | SLP_PD))) continue;
            if (gpio_set_pull_mode(pin, GPIO_PULLDOWN_ONLY) == ESP_OK) active |= bit;
            if (gpio_sleep_set_pull_mode(pin, GPIO_PULLDOWN_ONLY) == ESP_OK) sleep |= bit;
        } else {
            if ((active & bit) && ((cfg & (FUN_PU | FUN_PD)) != FUN_PD ||
                gpio_set_pull_mode(pin, GPIO_FLOATING) == ESP_OK)) active &= ~bit;
            if ((sleep & bit) && ((cfg & (SLP_PU | SLP_PD)) != SLP_PD ||
                gpio_sleep_set_pull_mode(pin, GPIO_FLOATING) == ESP_OK)) sleep &= ~bit;
        }
    }
}

void closeChannel() {
    if (!chan) return;
    i2s_channel_disable(chan);
    i2s_del_channel(chan);
    chan = nullptr;
}

bool openChannel(bool rx,bool note=false) {
    closeChannel();
    i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);

    cc.dma_desc_num = rx ? 16 : TxDescriptors;
    cc.dma_frame_num = note ? 160 : rx ? 240 : TxSamples;
    cc.auto_clear = true;
    if (i2s_new_channel(&cc, rx ? nullptr : &chan, rx ? &chan : nullptr) != ESP_OK) {
        chan = nullptr;
        return false;
    }
    i2s_std_config_t sc = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(note ? jacce::note::rate : kRate),

        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,
                                                        I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {.mclk = gpio_num_t(ES8311_MCLK),
                     .bclk = gpio_num_t(ES8311_SCLK),
                     .ws = gpio_num_t(ES8311_LRCK),
                     .dout = rx ? I2S_GPIO_UNUSED : gpio_num_t(ES8311_I2S_TX),
                     .din = rx ? gpio_num_t(ES8311_I2S_RX) : I2S_GPIO_UNUSED,
                     .invert_flags = {.mclk_inv = false, .bclk_inv = false, .ws_inv = false}},
    };
    sc.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    idleAudioPins(false);
    if (i2s_channel_init_std_mode(chan, &sc) != ESP_OK) {
        closeChannel();
        return false;
    }
    if (rx) {
        i2s_event_callbacks_t cb = {};
        cb.on_recv_q_ovf = onOverflow;
        i2s_channel_register_event_callback(chan, &cb, nullptr);
        // S3 TRM 28.10.2.5: raw LTOU selector is 3. IDF 5.5's public
        // I2S_PCM_U_COMPRESS enum is 4 and must not be truncated to two bits.
        auto* hw=I2S_LL_GET_HW(0);
        hw->rx_conf.rx_pcm_conf = note && !softwareLaw ? 3 : 0;
        hw->rx_conf.rx_pcm_bypass = !note || softwareLaw;
    }
    overflow = false;
    chanRx = rx;
    if (i2s_channel_enable(chan) != ESP_OK) {
        closeChannel();
        return false;
    }
    return true;
}

}

bool AudioDevice::prepare(uint8_t value, bool record) {
    if (!codecRest.claim(this) && !codecRest.owns(this)) { _error=Code::Busy; return false; }
    _volume = value;
    _capture = false;
    _rate.reset();
    _error = Code::AudioUnavailable;
    _writtenSamples = _playedSamples = 0;
    if (!codecPresent()) {
        if (chan || _ready) end();
        else codecRest.absent(this, millis());
        return false;
    }
    if (record) {
        _ready = true;
        if(capture(true))return true;end();return false;
    }
    _tx = openChannel(false);
    _ready = _tx && codec(false);
    if (_ready) _error = Code::Ok;
    else end();
    return _ready;
}

// Voice notes use RX exclusively. Keep the 256x master clock ratio
// and receive a stereo 16-bit slot pair for each 8 kHz mono sample.
bool AudioDevice::beginNote() {
    if (!codecRest.claim(this)) return false;
    softwareLaw=false;
    _ready=_capture=_rx=openChannel(true,true) && codec(true);
    _tx=false;
    if(!_ready){end();return false;}
    _error=Code::Ok;
    overflow=false;readsOk=0;captureStartMs=millis();
    return true;
}
bool AudioDevice::readNote(uint8_t* output,bool& hardware) {
    if(!_ready || !_capture || !chan || !inputHealthy())return false;
    constexpr size_t n=jacce::note::block;
    for(unsigned attempt=0;attempt<2;attempt++){
        size_t bytes=0;
        if(i2s_channel_read(chan,_io,n*4,&bytes,100)!=ESP_OK || bytes!=n*4 || !inputHealthy())return false;
        bool nonzero=false;
        unsigned unexpected=0;
        for(size_t i=0;i<n;i++){
            const int16_t sample=_io[2*i+kMicSlot];
            output[i]=softwareLaw ? jacce::note::encode(sample) : uint8_t(sample);
            nonzero|=output[i]!=0;
            unexpected+=uint16_t(sample)>255;
        }
        if(!readsOk && !softwareLaw && (!nonzero || unexpected)){
            closeChannel();softwareLaw=true;
            if(!openChannel(true,true))return false;
            Serial.println("[note] I2S layout fallback to G.711 software");
            continue;
        }
        hardware=!softwareLaw;
        ++readsOk;return true;
    }
    return false;
}

bool AudioDevice::capture(bool enabled) {
    if (!_ready) return false;
    if (enabled == _capture && (_rx || _tx)) return true;

    jacceAudioSpeaker(false);
    reg(0x31, 0x60);
    reg(0x0e, 0x6a);
    closeChannel();
    _rx = _tx = false;
    const bool opened = openChannel(enabled);
    _rx = enabled && opened;
    _tx = !enabled && opened;
    _ready = opened && codec(enabled);
    _capture = enabled;
    _rate.reset();
    _writtenSamples = _playedSamples = 0;
    if (enabled && _ready) {

        size_t bytes = 0;
        for (unsigned n = 0; n < 16; ++n) {
            bytes = 0;
            if (i2s_channel_read(chan, _io, sizeof _io, &bytes, 0) != ESP_OK || !bytes) break;
        }
        overflow = false;
        captureStartMs = millis();
        readsOk = 0;
    }
    std::memset(_io, 0, sizeof _io);
    _error = _ready ? Code::Ok : Code::AudioUnavailable;
    return _ready;
}

bool AudioDevice::inputHealthy() {
    if (overflow.load() && _error != Code::CaptureOverflow)
        Serial.printf("[audio] DIAG capture overflow after %lu ms, %lu reads ok\n",
                      (unsigned long)(millis() - captureStartMs), (unsigned long)readsOk);
    if (overflow.load()) _error = Code::CaptureOverflow;
    return _error != Code::CaptureOverflow;
}

size_t AudioDevice::read(int16_t* pcm, size_t samples) {
    if (!_ready || !chan || samples!=160)return 0;
    if(!_capture||!chanRx)return 0;
    if (!inputHealthy()) return 0;

    size_t bytes = 0;
    if (i2s_channel_read(chan, _io, sizeof _io, &bytes, 40) != ESP_OK) return 0;
    if (bytes != sizeof _io || !inputHealthy()) return 0;
    ++readsOk;
    for (size_t k = 0; k < 320; ++k) {
        slotEnergy[0] += double(_io[2 * k]) * _io[2 * k];
        slotEnergy[1] += double(_io[2 * k + 1]) * _io[2 * k + 1];
        _io[k] = _io[2 * k + kMicSlot];
    }
    _rate.down(_io, pcm, 160);
    std::memset(_io, 0, sizeof _io);
    return samples;
}

size_t AudioDevice::write(const int16_t* pcm, size_t samples) {
    if (!_ready || _capture || !chan || chanRx || samples != 160) return 0;
    _rate.up(pcm, _io, samples, jacce::audio::volumeScale(_volume,masterVolume.load(std::memory_order_relaxed)));
    for(int k=319;k>=0;--k){const auto v=_io[k];_io[k*2]=v;_io[k*2+1]=v;}
    size_t bytes = 0;
    if (i2s_channel_write(chan, _io, sizeof _io, &bytes, 80) != ESP_OK || bytes != sizeof _io) return 0;
    _writtenSamples += samples;
    _playedSamples = _writtenSamples > TxPendingSamples ? _writtenSamples - TxPendingSamples : 0;
    return samples;
}

bool AudioDevice::drain(bool (*cancelled)(void*), void* context) {
    if (!_ready || _capture || !_tx || !chan) return false;
    if (cancelled && cancelled(context)) return false;

    std::memset(_io, 0, sizeof _io);
    size_t remaining = TxDrainBytes;
    const uint32_t started = millis();
    while (remaining) {
        if ((cancelled && cancelled(context)) || millis() - started >= 250) return false;
        size_t written = 0;
        const size_t count = std::min(remaining, TxSamples * 2 * sizeof(int16_t));
        auto err=i2s_channel_write(chan, _io, count, &written, 40);
        if ((err!=ESP_OK&&err!=ESP_ERR_TIMEOUT) || written > count || written % (4 * sizeof(int16_t)))
            return false;
        remaining -= written;
        const auto pending = uint32_t(remaining / (4 * sizeof(int16_t)));
        _playedSamples = _writtenSamples > pending ? _writtenSamples - pending : 0;
        if (!written) delay(1);
    }
    if (cancelled && cancelled(context)) return false;
    _playedSamples = _writtenSamples;
    return true;
}

void AudioDevice::flush() {
    if (_tx && chan) {
        i2s_channel_disable(chan);
        i2s_channel_enable(chan);
    }
    _rate.reset();
    _writtenSamples = _playedSamples = 0;
}

void AudioDevice::end() {
    if (!codecRest.owns(this)) return;
    reg(0x31, 0x60);
    reg(0x0e, 0x6a);
    jacceAudioSpeaker(false);
    closeChannel();
    _rx = _tx = _ready = _capture = false;
    _events = nullptr;
    std::memset(_io, 0, sizeof _io);
    _rate.reset();
    idleAudioPins(true);
    codecRest.release(this, reg, millis);
}

}

void jacceAudioCodecOff() {
    using namespace handheld::voice;
    idleAudioPins(true);
    codecRest.release(nullptr, reg, millis);
}

void jacceAudioCodecService() {
    using namespace handheld::voice;
    codecRest.service(codecPresent, reg, millis);
}

uint8_t jacceAudioEffectiveMaster() {
    return masterVolume.load(std::memory_order_relaxed);
}

void jacceAudioSlotEnergy(double& left, double& right) {
    left = handheld::voice::slotEnergy[0];
    right = handheld::voice::slotEnergy[1];
    handheld::voice::slotEnergy[0] = handheld::voice::slotEnergy[1] = 0;
}

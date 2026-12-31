#include "SX1262.h"
#include "RadioFrequency.h"
#include "RadioBandwidth.h"
#include "SX1262Timing.h"
#include "RadioTimingPolicy.h"
#include <cmath>
#include "config/BoardConfig.h"
#include "hal/SharedSPIBus.h"
#include "runtime/ServiceWake.h"
#include <driver/gpio.h>
#include <hal/gpio_ll.h>

SX1262* SX1262::_instance = nullptr;
volatile bool SX1262::_irqMasked = false;
volatile uint32_t SX1262::_irqMaskedAt = 0;
int SX1262::_irqPin = -1;

namespace {
constexpr uint8_t IMAGE_CAL_UNSUPPORTED = 0xFF;

uint8_t imageCalParams(uint32_t frequency, uint8_t out[2]) {
    const auto* band = loRaFrequencyBand(frequency);
    if (!band) return IMAGE_CAL_UNSUPPORTED;
    out[0] = band->imageCal[0];
    out[1] = band->imageCal[1];
    return static_cast<uint8_t>(band - LORA_FREQUENCY_BANDS);
}

const char* packetTypeName(uint8_t packetType) {
    switch (packetType) {
        case 0x00: return "GFSK";
        case 0x01: return "LoRa";
        case 0x02: return "LR-FHSS";
        default: return "unknown";
    }
}
}

SX1262::SX1262(SPIClass* spi, int ss, int sclk, int mosi, int miso,
               int reset, int irq, int busy, int rxen,
               bool tcxo, bool dio2_as_rf_switch)
    : _spiSettings(SPI_FREQUENCY, MSBFIRST, SPI_MODE0),
      _spiModem(spi), _ss(ss), _sclk(sclk), _mosi(mosi), _miso(miso),
      _reset(reset), _irq(irq), _busy(busy), _rxen(rxen),
      _frequency(0), _sf(0x07), _bw(0x04), _cr(0x01),
      _ldro(false), _preambleLength(LORA_PREAMBLE_SYMBOLS_MIN),
      _packetIndex(0), _implicitHeaderMode(0),
      _payloadLength(255), _crcMode(1),
      _fifo_tx_addr_ptr(0), _fifo_rx_addr_ptr(0),
      _preinitDone(false), _radioOnline(false),
      _tcxo(tcxo), _dio2_as_rf_switch(dio2_as_rf_switch),
      _onReceive(nullptr), _preambleDetectedAt(0),
      _loraPreambleTimeMs(0), _loraHeaderTimeMs(0), _loraSymbolTimeMs(0)
{
    _txp = 14;
    _instance = this;
    memset(_packet, 0, sizeof(_packet));
}

bool SX1262::preInit() {
    pinMode(_ss, OUTPUT);
    digitalWrite(_ss, HIGH);

    const uint32_t start = millis();
    uint8_t syncmsb = 0, synclsb = 0;
    int probes = 0;
    while (uint32_t(millis() - start) < 2000) {
        syncmsb = readRegister(REG_SYNC_WORD_MSB_6X);
        synclsb = readRegister(REG_SYNC_WORD_LSB_6X);
        uint16_t sw = (uint16_t)(syncmsb << 8 | synclsb);
        probes++;
        Serial.printf("[SX1262] preInit probe %d: syncword=0x%04X\n", probes, sw);
        if (sw == 0x1424 || sw == 0x4434) {
            break;
        }
        if (_ioFailed) return false;
        delay(100);
    }

    uint16_t sw = (uint16_t)(syncmsb << 8 | synclsb);
    if (sw != 0x1424 && sw != 0x4434) {
        Serial.printf("[SX1262] preInit FAILED: syncword=0x%04X after %d probes\n", sw, probes);
        return false;
    }

    Serial.printf("[SX1262] preInit OK: syncword=0x%04X\n", sw);
    _preinitDone = true;
    return true;
}

uint8_t IRAM_ATTR SX1262::readRegister(uint16_t address) {
    return singleTransfer(OP_READ_REGISTER_6X, address, 0x00);
}

void SX1262::writeRegister(uint16_t address, uint8_t value) {
    singleTransfer(OP_WRITE_REGISTER_6X, address, value);
}

uint8_t IRAM_ATTR SX1262::singleTransfer(uint8_t opcode, uint16_t address, uint8_t value) {
    if (!waitOnBusy()) return 0;
    SharedSPILock lock;
    if (!lock.locked()) { failIo(); return 0; }
    uint8_t response;
    _spiModem->beginTransaction(_spiSettings);
    digitalWrite(_ss, LOW);
    _spiModem->transfer(opcode);
    _spiModem->transfer((address & 0xFF00) >> 8);
    _spiModem->transfer(address & 0x00FF);
    if (opcode == OP_READ_REGISTER_6X) {
        _spiModem->transfer(0x00);
    }
    response = _spiModem->transfer(value);
    digitalWrite(_ss, HIGH);
    _spiModem->endTransaction();
    return response;
}

void SX1262::executeOpcode(uint8_t opcode, uint8_t* buffer, uint8_t size) {
    if (!waitOnBusy()) return;
    SharedSPILock lock;
    if (!lock.locked()) { failIo(); return; }
    _spiModem->beginTransaction(_spiSettings);
    digitalWrite(_ss, LOW);
    _spiModem->transfer(opcode);
    for (int i = 0; i < size; i++) {
        _spiModem->transfer(buffer[i]);
    }
    digitalWrite(_ss, HIGH);
    _spiModem->endTransaction();
}

void SX1262::executeOpcodeRead(uint8_t opcode, uint8_t* buffer, uint8_t size) {
    memset(buffer, 0, size);
    if (!waitOnBusy()) return;
    SharedSPILock lock;
    if (!lock.locked()) { failIo(); return; }
    _spiModem->beginTransaction(_spiSettings);
    digitalWrite(_ss, LOW);
    _spiModem->transfer(opcode);
    _spiModem->transfer(0x00);
    for (int i = 0; i < size; i++) {
        buffer[i] = _spiModem->transfer(0x00);
    }
    digitalWrite(_ss, HIGH);
    _spiModem->endTransaction();
}

void SX1262::writeBuffer(const uint8_t* buffer, size_t size) {
    if (!waitOnBusy()) return;
    SharedSPILock lock;
    if (!lock.locked()) { failIo(); return; }
    _spiModem->beginTransaction(_spiSettings);
    digitalWrite(_ss, LOW);
    _spiModem->transfer(OP_FIFO_WRITE_6X);
    _spiModem->transfer(_fifo_tx_addr_ptr);
    for (size_t i = 0; i < size; i++) {
        _spiModem->transfer(buffer[i]);
        _fifo_tx_addr_ptr++;
    }
    digitalWrite(_ss, HIGH);
    _spiModem->endTransaction();
}

void SX1262::readBuffer(uint8_t* buffer, size_t size) {
    memset(buffer, 0, size);
    if (!waitOnBusy()) return;
    SharedSPILock lock;
    if (!lock.locked()) { failIo(); return; }
    _spiModem->beginTransaction(_spiSettings);
    digitalWrite(_ss, LOW);
    _spiModem->transfer(OP_FIFO_READ_6X);
    _spiModem->transfer(_fifo_rx_addr_ptr);
    _spiModem->transfer(0x00);
    for (size_t i = 0; i < size; i++) {
        buffer[i] = _spiModem->transfer(0x00);
    }
    digitalWrite(_ss, HIGH);
    _spiModem->endTransaction();
}

void SX1262::failIo() {

    _ioFailed = true;
    _radioOnline = false;
    _txFailed = true;
    packetAvailable = false;
}

bool SX1262::waitOnBusy(unsigned long capMs) {
    if (_ioFailed) return false;
    if (_sleeping) {

        SharedSPILock lock;
        if (!lock.locked()) { failIo(); return false; }
        digitalWrite(_ss, LOW);
        delayMicroseconds(1000);
        digitalWrite(_ss, HIGH);
        _sleeping = false;
    }
    if (_busy == -1) return true;
    const uint32_t started = millis();
    while (digitalRead(_busy) == HIGH) {
        if (uint32_t(millis() - started) >= capMs) {
            ++_busyTimeouts;
            failIo();
            Serial.printf("[SX1262] BUSY wait timeout after %lums (count=%lu)\n",
                          capMs, (unsigned long)_busyTimeouts);
            return false;
        }
        if (_yieldCb) _yieldCb();
        yield();
    }
    return true;
}

void SX1262::reset() {
    _ioFailed = _sleeping = _restoreRxGain = _txActive = _txFailed = false;
    _radioOnline = _preinitDone = false;
    packetAvailable = false;
    _imageCalBand = IMAGE_CAL_UNSUPPORTED;
    if (_reset != -1) {
        pinMode(_reset, OUTPUT);
        digitalWrite(_reset, LOW);
        delay(10);
        digitalWrite(_reset, HIGH);
        delay(100);
    }
}

bool SX1262::startXoscRobust() {

    for (unsigned attempt = 0; attempt < 6; ++attempt) {
        if (attempt) {
            if (_reset == -1) return false;
            reset();
            if (!preInit()) return false;
            enableTCXO();
            delay(10);
            standby();
        }
        if (waitOnBusy(handheld::sx1262_timing::tcxoTimeoutMs())) {
            clearDeviceErrors();
            return !_ioFailed;
        }
    }
    return false;
}

void SX1262::calibrate() {

    uint8_t mode_byte = MODE_STDBY_RC_6X;
    executeOpcode(OP_STANDBY_6X, &mode_byte, 1);
    uint8_t cal = MASK_CALIBRATE_ALL;
    executeOpcode(OP_CALIBRATE_6X, &cal, 1);
    const uint32_t calibrationStarted = millis();
    delay(5);

    const bool calibrationReady = waitOnBusy(handheld::sx1262_timing::calibrationTimeoutMs(_tcxo));
    Serial.printf("[SX1262] Calibration ready=%d after %lums\n", calibrationReady,
                  (unsigned long)(millis() - calibrationStarted));
}

bool SX1262::calibrate_image(uint32_t frequency) {
    uint8_t image_freq[2] = {0};
    uint8_t band = imageCalParams(frequency, image_freq);

    if (band == IMAGE_CAL_UNSUPPORTED) {
        Serial.printf("[SX1262] No image calibration table for %lu Hz\n",
                      (unsigned long)frequency);
        return false;
    }

    if (_imageCalBand == band) return true;

    standby();
    executeOpcode(OP_CALIBRATE_IMAGE_6X, image_freq, 2);

    bool calDone = waitOnBusy(500);

    if (!calDone) {
        Serial.printf("[SX1262] Image calibration TIMEOUT for %lu Hz — not cached, retries on next tune\n",
                      (unsigned long)frequency);
        return false;
    }

    _imageCalBand = band;
    Serial.printf("[SX1262] Image calibrated for %lu Hz (0x%02X 0x%02X)\n",
                  (unsigned long)frequency, image_freq[0], image_freq[1]);
    return true;
}

void SX1262::enableTCXO() {
    if (_tcxo) {

        constexpr uint32_t ticks = handheld::sx1262_timing::tcxoStartupTicks;
        uint8_t buf[4] = {LORA_TCXO_VOLTAGE, uint8_t(ticks >> 16), uint8_t(ticks >> 8), uint8_t(ticks)};
        executeOpcode(OP_DIO3_TCXO_CTRL_6X, buf, 4);
        waitOnBusy(handheld::sx1262_timing::tcxoTimeoutMs());
    }
}

void SX1262::enableDio2RfSwitch() {
    if (_dio2_as_rf_switch) {
        uint8_t byte = 0x01;
        executeOpcode(OP_DIO2_RF_CTRL_6X, &byte, 1);
    }
}

bool SX1262::loraMode() {
    uint8_t mode = MODE_LONG_RANGE_MODE_6X;
    for (int attempt = 0; attempt < 5; attempt++) {
        executeOpcode(OP_PACKET_TYPE_6X, &mode, 1);
        delay(2);

        uint8_t packetType = getPacketType();
        if (packetType == MODE_LONG_RANGE_MODE_6X) {
            if (attempt > 0) {
                Serial.printf("[SX1262] LoRa packet type set after %d attempts\n", attempt + 1);
            }
            return true;
        }

        Serial.printf("[SX1262] SetPacketType LoRa attempt %d/5 read back 0x%02X (%s)\n",
                      attempt + 1, packetType, packetTypeName(packetType));
    }

    Serial.println("[SX1262] Failed to enter LoRa packet mode");
    return false;
}

bool SX1262::ensureLoRaMode(const char* context) {
    uint8_t packetType = getPacketType();
    if (packetType == MODE_LONG_RANGE_MODE_6X) return true;

    Serial.printf("[SX1262] %s found packet_type=0x%02X (%s), reasserting LoRa\n",
                  context ? context : "config", packetType, packetTypeName(packetType));
    standby();
    return loraMode();
}

void SX1262::rxAntEnable() {
    if (_rxen != -1) {
        digitalWrite(_rxen, HIGH);
    }
}

bool SX1262::begin(uint32_t frequency) {
    _frequency = frequency;
    reset();
    _imageCalBand = IMAGE_CAL_UNSUPPORTED;
    if (_busy != -1) { pinMode(_busy, INPUT); }
    if (!_preinitDone) {
        if (!preInit()) {
            return false;
        }
    }
    if (_rxen != -1) { pinMode(_rxen, OUTPUT); }

    enableTCXO();
    delay(10);

    standby();
    if (!startXoscRobust()) return false;

    uint8_t regMode = LORA_USE_DCDC_REGULATOR ? 0x01 : 0x00;
    Serial.printf("[SX1262] Regulator mode: %s\n",
                  LORA_USE_DCDC_REGULATOR ? "DC-DC" : "LDO");
    executeOpcode(OP_REGULATOR_MODE_6X, &regMode, 1);

    calibrate();
    if (_ioFailed || !calibrate_image(_frequency)) return false;

    if (!loraMode()) {
        return false;
    }
    standby();

    uint16_t postCalErr = getDeviceErrors();
    uint8_t iqReg = readRegister(REG_IQ_POLARITY_6X);
    Serial.printf("[SX1262] Post-cal DevErrors: 0x%04X%s IQ_REG=0x%02X\n",
        postCalErr, (postCalErr & 0x40) ? " *** PLL FAIL ***" : " OK", iqReg);
    clearDeviceErrors();

    setSyncWord(SYNC_WORD_6X);

    enableDio2RfSwitch();

    rxAntEnable();
    setFrequency(_frequency);
    setTxPower(_txp);
    enableCrc();
    writeRegister(REG_LNA_6X, 0x96);

    uint8_t basebuf[2] = {0};
    executeOpcode(OP_BUFFER_BASE_ADDR_6X, basebuf, 2);
    setModulationParams(_sf, _bw, _cr, _ldro);
    setPacketParams(_preambleLength, _implicitHeaderMode, _payloadLength, _crcMode);

    uint8_t irqBuf[8];
    irqBuf[0] = 0xFF; irqBuf[1] = 0xFF;
    irqBuf[2] = 0x00; irqBuf[3] = IRQ_RX_DONE_MASK_6X;
    irqBuf[4] = 0x00; irqBuf[5] = 0x00;
    irqBuf[6] = 0x00; irqBuf[7] = 0x00;
    executeOpcode(OP_SET_IRQ_FLAGS_6X, irqBuf, 8);
    enableDio2RfSwitch();

    uint8_t fallback = MODE_FALLBACK_STDBY_XOSC_6X;
    executeOpcode(OP_RX_TX_FALLBACK_MODE_6X, &fallback, 1);

    clearDeviceErrors();
    _radioOnline = !_ioFailed;
    return _radioOnline;
}

void SX1262::end() {
    onReceive(nullptr);
    sleep();

    _radioOnline = false;
    _preinitDone = false;
}

int SX1262::beginPacket(int implicitHeader) {
    if (_ioFailed || _txActive) return 0;
    _txFailed = false;
    standby();
    if (!ensureLoRaMode("beginPacket")) return 0;

    if (implicitHeader) { implicitHeaderMode(); } else { explicitHeaderMode(); }
    _payloadLength = 0;
    _fifo_tx_addr_ptr = 0;
    setPacketParams(_preambleLength, _implicitHeaderMode, _payloadLength, _crcMode);
    return !_ioFailed;
}

int SX1262::endPacket(bool async) {
    if (_ioFailed || _txActive || !ensureLoRaMode("endPacket")) return 0;
    setPacketParams(_preambleLength, _implicitHeaderMode, _payloadLength, _crcMode);
    enableDio2RfSwitch();
    uint8_t clear[2] = {0xFF, 0xFF};
    executeOpcode(OP_CLEAR_IRQ_STATUS_6X, clear, 2);
    const uint32_t airtime = handheld::sx1262_timing::airtimeMs(_payloadLength, {
        _sf, _bw, getCodingRate4(), static_cast<uint16_t>(_preambleLength),
        _implicitHeaderMode != 0, _crcMode != 0, _ldro});
    if (!airtime) { _txFailed = true; return 0; }
    _txBudgetMs = handheld::radio_timing::transmitTimeoutMs(airtime);
    uint8_t timeout[3] = {0};
    _txStartMs = millis();
    executeOpcode(OP_TX_6X, timeout, 3);

    if (!waitOnBusy()) return 0;
    _txFailed = false;
    _txActive = true;
    if (async) return 1;
    while (isTxBusy()) {
        yield();
        if (_yieldCb) _yieldCb();
    }
    return !_txFailed;
}

bool SX1262::isTxBusy() {
    if (!_txActive) return false;
    uint8_t irq[2] = {0};
    executeOpcodeRead(OP_GET_IRQ_STATUS_6X, irq, 2);
    const bool done = (irq[1] & IRQ_TX_DONE_MASK_6X) != 0;
    if (!_ioFailed && !done && uint32_t(millis() - _txStartMs) < _txBudgetMs)
        return true;

    _txActive = false;
    _txFailed = _ioFailed || !done;

    if (_txFailed) standby();
    uint8_t clear[2] = {0x00, IRQ_TX_DONE_MASK_6X};
    executeOpcode(OP_CLEAR_IRQ_STATUS_6X, clear, 2);
    return false;
}

size_t SX1262::write(uint8_t byte) { return write(&byte, 1); }

size_t SX1262::write(const uint8_t* buffer, size_t size) {
    if ((_payloadLength + size) > MAX_PACKET_SIZE) {
        Serial.printf("[SX1262] WARNING: write() truncating %d->%d bytes (payload=%d max=%d)\n",
                      (int)size, (int)(MAX_PACKET_SIZE - _payloadLength),
                      (int)_payloadLength, (int)MAX_PACKET_SIZE);
        size = MAX_PACKET_SIZE - _payloadLength;
    }
    writeBuffer(buffer, size);
    if (_ioFailed) return 0;
    _payloadLength += size;
    return size;
}

void SX1262::retireRx() {
    // Complete the network boundary in standby so no old RX_DONE can follow
    // the frequency change into the new receive generation.
    standby();
    uint8_t clear[2] = {0xFF, 0xFF};
    executeOpcode(OP_CLEAR_IRQ_STATUS_6X, clear, sizeof clear);
    packetAvailable = false;
}

void SX1262::receive(int size) {
    standby();
    if (!ensureLoRaMode("receive")) return;
    // SX1262 section 9.6: warm start does not retain RxGain. Restore
    // the same sensitivity as begin(), even if a settings write woke us.
    if (_restoreRxGain) {
        writeRegister(REG_LNA_6X, 0x96);
        if (_ioFailed) return;
        _restoreRxGain = false;
    }

    uint8_t clear[2] = {0xFF, 0xFF};
    executeOpcode(OP_CLEAR_IRQ_STATUS_6X, clear, 2);

    if (size > 0) {
        implicitHeaderMode();
        _payloadLength = size;
        setPacketParams(_preambleLength, _implicitHeaderMode, _payloadLength, _crcMode);
    } else {
        explicitHeaderMode();
    }

    packetAvailable = false;
    if (_irqPin < 0) armInterrupt();
    else irqService();
    if (_ioFailed) return;

    if (_rxen != -1) { rxAntEnable(); }
    uint8_t mode[3] = {0xFF, 0xFF, 0xFF};
    executeOpcode(OP_RX_6X, mode, 3);
}

// Keep the FIFO, CRC result and signal readings from the same RX event.
// The bus is recursive and shared with SD and the panel.
int SX1262::parsePacket(int) {
    uint8_t flags[2]{}, info[2]{}, status[3]{};
    bool crcOk = false;
    {
        SharedSPILock bus;
        if (!bus.locked()) { failIo(); return 0; }
        executeOpcodeRead(OP_GET_IRQ_STATUS_6X, flags, 2);
        for (unsigned attempt = 0; ; ++attempt) {
            if (_ioFailed || !(flags[1] & IRQ_RX_DONE_MASK_6X)) return 0;
            if (attempt == 3) {
                packetAvailable = true;
                handheld::serviceWake();
                return 0;
            }
            crcOk = !(flags[1] & IRQ_PAYLOAD_CRC_ERROR_MASK_6X);
            executeOpcode(OP_CLEAR_IRQ_STATUS_6X, flags, 2);
            executeOpcodeRead(OP_RX_BUFFER_STATUS_6X, info, 2);
            executeOpcodeRead(OP_PACKET_STATUS_6X, status, 3);
            _fifo_rx_addr_ptr = info[1];
            _packetIndex = 0;
            static_assert(sizeof _packet >= UINT8_MAX, "RX length is one byte");
            if (info[0]) readBuffer(_packet, info[0]);
            executeOpcodeRead(OP_GET_IRQ_STATUS_6X, flags, 2);
            if (_ioFailed) return 0;
            if (flags[1] & IRQ_RX_DONE_MASK_6X) continue;
            if (flags[1] & IRQ_PAYLOAD_CRC_ERROR_MASK_6X) {
                executeOpcode(OP_CLEAR_IRQ_STATUS_6X, flags, 2);
                return 0;
            }
            break;
        }
    }
    irqService();
    if (_irqPin >= 0 && digitalRead(_irqPin) == HIGH) {
        packetAvailable = true;
        handheld::serviceWake();
    }
    const int pktLen = info[0];
    if (!pktLen) return 0;
    const float rssi = -float(status[0]) / 2;
    const float snr = float(int8_t(status[1])) * 0.25f;
    if (!crcOk) {
        Serial.printf("[SX1262] RX CRC FAIL: %d bytes RSSI=%.0f SNR=%.1f\n",
                      pktLen, rssi, snr);

        for (int i = 0; i < pktLen; i++) {
            Serial.printf("%02X ", _packet[i]);
            if ((i & 0x1F) == 0x1F) Serial.println();
        }
        Serial.println();
        return 0;
    }
    _rxRssi = int(rssi);
    _rxSnr = snr;
    return pktLen;
}

int IRAM_ATTR SX1262::available() {
    uint8_t buf[2] = {0};
    executeOpcodeRead(OP_RX_BUFFER_STATUS_6X, buf, 2);
    return _ioFailed || buf[0] <= _packetIndex ? 0 : buf[0] - _packetIndex;
}

int IRAM_ATTR SX1262::read() {
    if (!available()) { return -1; }
    if (_packetIndex == 0) {
        uint8_t rxbuf[2] = {0};
        executeOpcodeRead(OP_RX_BUFFER_STATUS_6X, rxbuf, 2);
        int size = rxbuf[0];
        _fifo_rx_addr_ptr = rxbuf[1];
        readBuffer(_packet, size);
        if (_ioFailed) return -1;
    }
    uint8_t byte = _packet[_packetIndex];
    _packetIndex++;
    return byte;
}

int SX1262::peek() {
    if (!available()) { return -1; }
    if (_packetIndex == 0) {
        uint8_t rxbuf[2] = {0};
        executeOpcodeRead(OP_RX_BUFFER_STATUS_6X, rxbuf, 2);
        int size = rxbuf[0];
        _fifo_rx_addr_ptr = rxbuf[1];
        readBuffer(_packet, size);
        if (_ioFailed) return -1;
    }
    return _packet[_packetIndex];
}

void SX1262::readBytes(uint8_t* buffer, size_t size) {
    for (size_t i = 0; i < size; i++) {
        int b = read();
        if (b < 0) break;
        buffer[i] = (uint8_t)b;
    }
}

int IRAM_ATTR SX1262::currentRssi() {
    uint8_t byte = 0;
    executeOpcodeRead(OP_CURRENT_RSSI_6X, &byte, 1);
    return -(int(byte)) / 2;
}

int SX1262::packetRssi() { return _rxRssi; }
float SX1262::packetSnr() { return _rxSnr; }

uint16_t SX1262::getDeviceErrors() {
    uint8_t buf[2] = {0};
    executeOpcodeRead(OP_GET_DEVICE_ERRORS_6X, buf, 2);
    return (uint16_t)(buf[0] << 8 | buf[1]);
}

void SX1262::clearDeviceErrors() {
    uint8_t buf[2] = {0x00, 0x00};
    executeOpcode(OP_CLEAR_DEVICE_ERRORS_6X, buf, 2);
}

uint8_t SX1262::getStatus() {
    uint8_t buf[1] = {0};
    executeOpcodeRead(OP_STATUS_6X, buf, 1);
    return buf[0];
}

uint8_t SX1262::getPacketType() {
    uint8_t buf[1] = {0xFF};
    executeOpcodeRead(OP_GET_PACKET_TYPE_6X, buf, 1);
    return buf[0];
}

uint16_t SX1262::getIrqFlags() {
    uint8_t buf[2] = {0};
    executeOpcodeRead(OP_GET_IRQ_STATUS_6X, buf, 2);
    return (uint16_t)(buf[0] << 8 | buf[1]);
}

void SX1262::setFrequency(uint32_t frequency) {
    if (!calibrate_image(frequency)) {
        Serial.printf("[SX1262] setFrequency %lu Hz: image calibration incomplete\n",
                      (unsigned long)frequency);
    }
    standby();
    _frequency = frequency;
    uint32_t freq = (uint32_t)((double)frequency / (double)FREQ_STEP_6X);
    uint8_t buf[4];
    buf[0] = ((freq >> 24) & 0xFF);
    buf[1] = ((freq >> 16) & 0xFF);
    buf[2] = ((freq >> 8) & 0xFF);
    buf[3] = (freq & 0xFF);
    executeOpcode(OP_RF_FREQ_6X, buf, 4);
}

uint32_t SX1262::getFrequency() { return _frequency; }

void SX1262::setTxPower(int level) {
    writeRegister(REG_TX_CLAMP_CONFIG_6X, readRegister(REG_TX_CLAMP_CONFIG_6X) | (0x0F << 1));
    uint8_t pa_buf[4];
    pa_buf[0] = 0x04; pa_buf[1] = 0x07; pa_buf[2] = 0x00; pa_buf[3] = 0x01;
    executeOpcode(OP_PA_CONFIG_6X, pa_buf, 4);
    if (level > 22) level = 22;
    else if (level < -9) level = -9;
    _txp = level;
    writeRegister(REG_OCP_6X, LORA_OCP_TUNED);
    uint8_t tx_buf[2];
    tx_buf[0] = level;
    tx_buf[1] = 0x02;
    executeOpcode(OP_TX_PARAMS_6X, tx_buf, 2);
}

int8_t SX1262::getTxPower() { return _txp; }

void SX1262::setSpreadingFactor(int sf) {
    if (sf < 5) sf = 5;
    else if (sf > 12) sf = 12;
    _sf = sf;
    handleLowDataRate();
    setModulationParams(sf, _bw, _cr, _ldro);
}

uint8_t SX1262::getSpreadingFactor() { return _sf; }

uint32_t SX1262::getSignalBandwidth() {
    return RadioBandwidth::fromCode(_bw);
}

void SX1262::setSignalBandwidth(uint32_t sbw) {
    _bw = RadioBandwidth::code(sbw);
    handleLowDataRate();
    setModulationParams(_sf, _bw, _cr, _ldro);
}

void SX1262::setCodingRate4(int denominator) {
    if (denominator < 5) denominator = 5;
    else if (denominator > 8) denominator = 8;
    _cr = denominator - 4;
    setModulationParams(_sf, _bw, _cr, _ldro);
}

uint8_t SX1262::getCodingRate4() { return _cr + 4; }

void SX1262::setPreambleLength(long length) {
    _preambleLength = length;
    setPacketParams(length, _implicitHeaderMode, _payloadLength, _crcMode);
}

void SX1262::setInvertIQ(bool invert) {
    _invertIq = invert;
    setPacketParams(_preambleLength, _implicitHeaderMode, _payloadLength, _crcMode);
}

void SX1262::enableCrc() {
    _crcMode = 1;
    setPacketParams(_preambleLength, _implicitHeaderMode, _payloadLength, _crcMode);
}

void SX1262::disableCrc() {
    _crcMode = 0;
    setPacketParams(_preambleLength, _implicitHeaderMode, _payloadLength, _crcMode);
}

void SX1262::setModulationParams(uint8_t sf, uint8_t bw, uint8_t cr, int ldro) {

    standby();
    if (!ensureLoRaMode("setModulationParams")) return;

    uint8_t buf[8] = {sf, bw, cr, (uint8_t)ldro, 0x00, 0x00, 0x00, 0x00};
    executeOpcode(OP_MODULATION_PARAMS_6X, buf, 8);
}

void SX1262::setPacketParams(uint32_t preamble, uint8_t headermode, uint8_t length, uint8_t crc) {
    if (!ensureLoRaMode("setPacketParams")) return;

    uint8_t buf[9];
    buf[0] = (uint8_t)((preamble & 0xFF00) >> 8);
    buf[1] = (uint8_t)(preamble & 0x00FF);
    buf[2] = headermode;
    buf[3] = length;
    buf[4] = crc;
    buf[5] = _invertIq ? 0x01 : 0x00;
    buf[6] = 0x00;
    buf[7] = 0x00;
    buf[8] = 0x00;
    executeOpcode(OP_PACKET_PARAMS_6X, buf, 9);

    uint8_t iqReg = readRegister(REG_IQ_POLARITY_6X);
    if (_invertIq) {
        iqReg &= ~0x04;
    } else {
        iqReg |= 0x04;
    }
    writeRegister(REG_IQ_POLARITY_6X, iqReg);
}

void SX1262::setSyncWord(uint16_t sw) {
    writeRegister(REG_SYNC_WORD_MSB_6X, 0x14);
    writeRegister(REG_SYNC_WORD_LSB_6X, 0x24);
}

void SX1262::explicitHeaderMode() {
    _implicitHeaderMode = 0;
    setPacketParams(_preambleLength, _implicitHeaderMode, _payloadLength, _crcMode);
}

void SX1262::implicitHeaderMode() {
    _implicitHeaderMode = 1;
    setPacketParams(_preambleLength, _implicitHeaderMode, _payloadLength, _crcMode);
}

void SX1262::handleLowDataRate() {
    _ldro = handheld::sx1262_timing::lowDataRateOptimize(_sf, _bw);
}

void SX1262::standby() {
    uint8_t byte = _tcxo ? MODE_STDBY_XOSC_6X : MODE_STDBY_RC_6X;
    executeOpcode(OP_STANDBY_6X, &byte, 1);
    waitOnBusy(_tcxo ? handheld::sx1262_timing::tcxoTimeoutMs() : 100);
}

void SX1262::sleep() {
    releaseInterrupt();
    if (_sleeping || _ioFailed) return;
    if (_txActive) { _txActive = false; _txFailed = true; }
    standby();

    uint8_t byte = 0x04;
    executeOpcode(OP_SLEEP_6X, &byte, 1);
    if (!_ioFailed) { _sleeping = _restoreRxGain = true; delayMicroseconds(500); }
}

float SX1262::getAirtime(uint16_t written) {
    if (!_radioOnline) return 0;
    const uint32_t milliseconds = handheld::sx1262_timing::airtimeMs(written, {
        _sf, _bw, getCodingRate4(), static_cast<uint16_t>(_preambleLength),
        _implicitHeaderMode != 0, _crcMode != 0, _ldro});

    const float result = static_cast<float>(milliseconds);
    return static_cast<double>(result) < milliseconds ? std::nextafter(result, INFINITY) : result;
}

uint32_t SX1262::getBitrate() {
    return handheld::sx1262_timing::bitrate(_sf, _bw, getCodingRate4());
}

void IRAM_ATTR SX1262::onDio0Rise() {

    if (_irqPin >= 0) gpio_ll_intr_disable(&GPIO, uint32_t(_irqPin));
    _irqMasked = true;
    _irqMaskedAt = millis();
    if (_instance) {
        _instance->packetAvailable = true;
        handheld::serviceWakeFromIsr();

    }
}

void SX1262::irqService() {
    if (!_irqMasked || _irqPin < 0) return;
    if (digitalRead(_irqPin) == LOW) {
        _irqMasked = false;
        gpio_intr_enable(gpio_num_t(_irqPin));
        return;
    }

    if (uint32_t(millis() - _irqMaskedAt) > 50) {
        _irqMaskedAt = millis();
        packetAvailable = true;
    }
}

void SX1262::handleDio0Rise() {
    _packetIndex = 0;
    uint8_t rxbuf[2] = {0};
    executeOpcodeRead(OP_RX_BUFFER_STATUS_6X, rxbuf, 2);
    int packetLength = rxbuf[0];
    if (_onReceive) { _onReceive(packetLength); }
}

void SX1262::onReceive(void(*callback)(int)) {
    _onReceive = callback;
    if (callback) armInterrupt();
    else releaseInterrupt();
}

void SX1262::armInterrupt() {
    if (_irqPin >= 0 || _ioFailed) return;
    pinMode(_irq, INPUT);
    uint8_t buf[8] = {0xFF, 0xFF, 0, IRQ_RX_DONE_MASK_6X, 0, 0, 0, 0};
    executeOpcode(OP_SET_IRQ_FLAGS_6X, buf, 8);
    enableDio2RfSwitch();
    if (_ioFailed) return;
    _irqPin = _irq;
    _irqMasked = false;
    attachInterrupt(digitalPinToInterrupt(_irq), onDio0Rise, ONHIGH_WE);
}

void SX1262::releaseInterrupt() {
    if (_irqPin >= 0) detachInterrupt(digitalPinToInterrupt(_irqPin));
    _irqPin = -1;
    _irqMasked = false;
    packetAvailable = false;
}

uint8_t SX1262::random() { return readRegister(REG_RANDOM_GEN_6X); }

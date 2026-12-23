#include "LoRaInterface.h"
#include "Ifac.h"
#include "runtime/ResourceBudget.h"
#include "config/BoardConfig.h"
#include <Arduino.h>
#include <algorithm>
#include <cmath>
#include <string.h>

static_assert(sizeof(LoRaInterface) <= handheld::ResourceBudget::LoRaRetainedBytes,
              "LoRa fixed payload, lease, RX and driver state must fit the adopted budget");

#define RNODE_HEADER_L      1
#define RNODE_FLAG_SPLIT    0x01
#define RNODE_NIBBLE_SEQ    0xF0
#define RNODE_SINGLE_MTU    (MAX_PACKET_SIZE - RNODE_HEADER_L)

LoRaInterface::LoRaInterface(BoardRadio* radio, const char* name)
    : _radio(radio)
{
    snprintf(_name, sizeof(_name), "%s", name ? name : "LoRaInterface");
    refreshRadioTiming(true);
}

LoRaInterface::~LoRaInterface() {
    stop();
}

bool LoRaInterface::start() {
    if (_changingOwner || _notifying) return false;
    if (_online) return !_maintenance;
    if (_generation == UINT32_MAX) return false;
    if (!_radio || !_radio->isRadioOnline()) {
        Serial.println("[LORA_IF] Radio not available");
        _online = false;
        return false;
    }
    _online = true;
    _maintenance = _maintenanceTxFailed = false;
    _reconfigurePending = false;
    ++_generation;
    refreshRadioTiming(true);
    _radio->receive();
    if (!_radio->isRadioOnline()) { stop(); return false; }
    Serial.println("[LORA_IF] Interface started (split-packet enabled, MTU=500)");
    return true;
}

void LoRaInterface::stop() {
    _online = false;
    _reconfigurePending = false;
    const bool changing = _changingOwner;
    _changingOwner = true;
    while (_txCount) removeQueued(0, handheld::TxReceiptEvent::Dropped, "interface stopped");
    _txLength = 0;
    _splitRxLength = 0;
    _txPending = _splitTxPending = _splitRxPending = false;
    _pacingActive = false;
    _changingOwner = changing;
    Serial.println("[LORA_IF] Interface stopped");
}

void LoRaInterface::beginMaintenance() {
    if (_maintenance) return;

    _maintenance = true;
    _reconfigurePending = false;

    for (size_t i = 0; i < _txCount; ++i)
        if (!_txQueue[i].lease.generation && _maintenanceDroppedRaw != UINT32_MAX)
            ++_maintenanceDroppedRaw;
    const bool changing = _changingOwner;
    _changingOwner = true;
    while (_txCount) {
        removeQueued(0, handheld::TxReceiptEvent::Dropped, "maintenance");
    }
    _splitRxPending = false;
    _splitRxLength = 0;
    _changingOwner = changing;
}

void LoRaInterface::pollMaintenance() {
    if (!_maintenance || !_online || !_radio || _changingOwner || _notifying ||
        _maintenanceTxFailed) return;
    pollActiveTx(true);
}

void LoRaInterface::setTxValidator(void* context, TxValidator validator) {

    const bool changing = _changingOwner;
    _changingOwner = true;
    for (size_t i = 0; i < _txCount;) {
        if (_txQueue[i].lease.generation)
            removeQueued(i, handheld::TxReceiptEvent::Dropped, "validator changed");
        else ++i;
    }
    _validatorContext = context;
    _validator = validator;
    _changingOwner = changing;
}

void LoRaInterface::setReceiptHook(void* context, handheld::TxReceiptHook hook) {
    const bool changing = _changingOwner;
    _changingOwner = true;
    for (size_t i = 0; i < _txCount;) {
        if (_txQueue[i].lease.receipt().valid())
            removeQueued(i, handheld::TxReceiptEvent::Dropped, "receipt owner changed");
        else ++i;
    }
    _receiptContext = context;
    _receiptHook = hook;
    _changingOwner = changing;
}

void LoRaInterface::notifyReceipt(handheld::TxReceipt receipt, handheld::TxReceiptEvent event) {
    if (!receipt.valid() || !_receiptHook) return;
    const bool notifying = _notifying;
    _notifying = true;
    _receiptHook(_receiptContext, receipt, event);
    _notifying = notifying;
}

bool LoRaInterface::queueLive(const QueuedFrame& frame) const {
    if (frame.lease.generation) {
        return _validator && _validator(_validatorContext, frame.lease);
    }

    const uint32_t age = static_cast<uint32_t>(millis()) - frame.queuedAt;
    return age < 120000;
}

void LoRaInterface::removeQueued(size_t index, handheld::TxReceiptEvent event, const char* cause) {
    const auto receipt = _txQueue[index].lease.receipt();
    for (size_t i = index + 1; i < _txCount; ++i) _txQueue[i - 1] = _txQueue[i];
    --_txCount;
    _txQueue[_txCount].length = 0;
    if (event == handheld::TxReceiptEvent::Dropped) {
        if (_queuedDropped != UINT32_MAX) ++_queuedDropped;
        Serial.printf("[LORA_IF] queued TX dropped: %s (total=%lu)\n",
                      cause, static_cast<unsigned long>(_queuedDropped));
    }

    notifyReceipt(receipt, event);
}

void LoRaInterface::discardExpired() {
    for (size_t i = 0; i < _txCount;) {
        if (!queueLive(_txQueue[i]))
            removeQueued(i, handheld::TxReceiptEvent::Dropped,
                         _txQueue[i].lease.generation ? "lease expired or retired" : "raw queue deadline");
        else ++i;
    }
}

handheld::TxOffer LoRaInterface::send_outgoing(const uint8_t* rawData, size_t rawLen,
                                              const handheld::TxLease* lease) {
    using handheld::TxOffer;
    const auto receipt = lease ? lease->receipt() : handheld::TxReceipt{};
    if (_changingOwner || _notifying || _reconfigurePending) return TxOffer::Blocked;
    const auto reject = [&]() {
        notifyReceipt(receipt, handheld::TxReceiptEvent::Dropped);
        return TxOffer::Rejected;
    };
    if (!_txAllowed.load() || !isOnline() || _maintenance || !rawData || rawLen == 0) return reject();
    refreshRadioTiming();
    discardExpired();

    if (rawLen > RETICULUM_MTU) {
        Serial.printf("[LORA_IF] TX DROPPED: exceeds Reticulum MTU (%d > %d)\n",
            (int)rawLen, (int)RETICULUM_MTU);
        return reject();
    }

    if (!_online || _maintenance || (lease && (!lease->generation || !_validator ||
                  !_validator(_validatorContext, *lease)))) return reject();
    if (_txPending || _splitTxPending || _splitRxPending || !pacingReady() || _txCount) {
        if (_txCount < TX_QUEUE_MAX) {
            auto& frame = _txQueue[_txCount++];
            memcpy(frame.data.data(), rawData, rawLen);
            frame.length = rawLen;
            frame.queuedAt = static_cast<uint32_t>(millis());
            frame.lease = lease ? *lease : handheld::TxLease{};
            if (_splitRxPending) {
                Serial.printf("[LORA_IF] TX deferred (split RX pending, %d in queue)\n", (int)_txCount);
            } else {
                Serial.printf("[LORA_IF] TX queued (%d in queue)\n", (int)_txCount);
            }
        } else {

            return TxOffer::Blocked;
        }
        return TxOffer::Queued;
    }

    if (lease && !_validator(_validatorContext, *lease)) return reject();
    if (!transmitNow(rawData, rawLen)) return TxOffer::Blocked;
    notifyReceipt(receipt, handheld::TxReceiptEvent::Started);
    return TxOffer::Started;
}

void LoRaInterface::deliver(const uint8_t* frame, size_t len) {
    if (!_rawSink) return;
    if (!handheld::ifac::hooks.unmask) {
        if (len <= RETICULUM_MTU) _rawSink(frame, len);
        return;
    }
    static uint8_t clear[RETICULUM_MTU];
    size_t n = 0;
    if (!handheld::ifac::hooks.unmask(0, frame, len, clear, sizeof clear, &n) || n == 0) {
        Serial.printf("[LORA_IF] RX %d bytes dropped: IFAC mismatch\n", (int)len);
        return;
    }
    _rawSink(clear, n);
}

bool LoRaInterface::pacingReady() const {
    return !_pacingActive || (int32_t)((uint32_t)millis() - _nextTxMs) >= 0;
}

float LoRaInterface::packetAirtimeMs(size_t len) const {
    if (!_radio) return 0;
    if (len <= RNODE_SINGLE_MTU) return _radio->getAirtime(len + RNODE_HEADER_L);
    return _radio->getAirtime(MAX_PACKET_SIZE) +
           _radio->getAirtime(len - RNODE_SINGLE_MTU + RNODE_HEADER_L);
}

uint32_t LoRaInterface::txWaitBudgetMs(uint32_t packets) const {

    return (uint32_t)ceilf(packetAirtimeMs(RETICULUM_MTU)) *
           (TX_QUEUE_MAX + 1 + packets);
}

bool LoRaInterface::drainTx() {
    if (_changingOwner || _notifying || !_online || _maintenance) return false;
    discardExpired();
    if (!_txAllowed.load()) {
        while (_txCount) removeQueued(0, handheld::TxReceiptEvent::Dropped, "TX disabled");
        return false;
    }
    if (!_online || _txPending || _splitTxPending || _splitRxPending || !pacingReady() || !_txCount)
        return false;
    while (_txCount && !queueLive(_txQueue[0]))
        removeQueued(0, handheld::TxReceiptEvent::Dropped,
                     _txQueue[0].lease.generation ? "lease expired or retired" : "raw queue deadline");
    if (!_txCount) return false;
    if (transmitNow(_txQueue[0].data.data(), _txQueue[0].length)) {
        removeQueued(0, handheld::TxReceiptEvent::Started);
        return true;
    }

    _nextTxMs = (uint32_t)millis() + 1000;
    _pacingActive = true;
    _radio->receive();
    return false;
}

bool LoRaInterface::transmitNow(const uint8_t* data, size_t len) {
    if (!_txAllowed.load()) return false;
    refreshRadioTiming();

    if (handheld::ifac::hooks.mask) {
        size_t masked = 0;
        if (!handheld::ifac::hooks.mask(0, data, len, _txData.data(), _txData.size(), &masked) || masked == 0) {
            Serial.printf("[LORA_IF] TX DROPPED: IFAC mask failed (%d bytes)\n", (int)len);
            return false;
        }
        len = masked;
    } else {
        memcpy(_txData.data(), data, len);
    }
    _txLength = len;
    uint8_t header = (uint8_t)(random(256)) & RNODE_NIBBLE_SEQ;
    bool needsSplit = (len > RNODE_SINGLE_MTU);

    if (needsSplit) {
        header |= RNODE_FLAG_SPLIT;

        size_t firstLen = RNODE_SINGLE_MTU;

        Serial.printf("[LORA_IF] TX SPLIT: %d bytes in 2 frames (seq=0x%02X)\n",
            (int)len, header & RNODE_NIBBLE_SEQ);

        if (!_radio->beginPacket()) return false;
        if (_radio->write(header) != 1 || _radio->write(_txData.data(), firstLen) != firstLen)
            return false;
        if (!_radio->endPacket(true)) { _radio->receive(); return false; }

        _splitTxPending = true;
        _splitTxHeader = header;

        Serial.printf("[LORA_IF] TX SPLIT frame 1: %d+1 bytes (remaining: %d)\n",
            (int)firstLen, (int)(len - firstLen));
    } else {

        if (!_radio->beginPacket()) return false;
        if (_radio->write(header) != 1 || _radio->write(_txData.data(), len) != len)
            return false;
        if (!_radio->endPacket(true)) { _radio->receive(); return false; }

        Serial.printf("[LORA_IF] TX %d+1 bytes (hdr=0x%02X)\n", (int)len, header);
    }

    _txPending = true;

    _pacingActive = false;

    size_t airBytes = needsSplit ? (RNODE_SINGLE_MTU + RNODE_HEADER_L) : (len + RNODE_HEADER_L);
    float airtimeMs = _radio->getAirtime(airBytes);
    unsigned long txNow = millis();
    if (txNow - _airtimeWindowStart >= AIRTIME_WINDOW_MS) {
        _airtimeAccumMs = 0;
        _airtimeWindowStart = txNow;
    } else {
        float elapsed = (float)(txNow - _airtimeWindowStart);
        float remaining = 1.0f - (elapsed / AIRTIME_WINDOW_MS);
        if (remaining < 0) remaining = 0;
        _airtimeAccumMs *= remaining;
        _airtimeWindowStart = txNow;
    }
    _airtimeAccumMs += airtimeMs;
    _transmittedMs.fetch_add(uint32_t(airtimeMs),std::memory_order_relaxed);
    return true;
}

bool LoRaInterface::pollBeforeBlockingWork() {
    if (_maintenanceTxFailed) return false;
    if (_txPending && !_changingOwner && !_notifying) {
        if (!_online || !_radio || !_radio->isRadioOnline()) {

            if (_maintenance) _maintenanceTxFailed = true;
            else stop();
        } else pollActiveTx(_maintenance, false);
    }
    return !_txPending && !_splitTxPending;
}

void LoRaInterface::pollActiveTx(bool completionOnly, bool drainQueued) {
    if (_txPending) {
        if (!_radio->isTxBusy()) {
            if (_radio->txFailed()) {
                Serial.println("[LORA_IF] TX failed before complete burst");
                if (completionOnly) _maintenanceTxFailed = true;
                else stop();
                return;
            }
            _txPending = false;

            if (_splitTxPending) {
                size_t frame2Size = _txLength - RNODE_SINGLE_MTU;
                Serial.printf("[LORA_IF] TX SPLIT frame 2: %d+1 bytes\n", (int)frame2Size);

                const auto failed = [&] {

                    if (completionOnly) _maintenanceTxFailed = true;
                    else stop();
                };
                if (!_radio->beginPacket()) { failed(); return; }
                if (_radio->write(_splitTxHeader) != 1 ||
                    _radio->write(_txData.data() + RNODE_SINGLE_MTU, frame2Size) != frame2Size) {
                    failed(); return;
                }
                if (!_radio->endPacket(true)) { failed(); return; }

                _splitTxPending = false;
                _txPending = true;

                float airtimeMs = _radio->getAirtime(frame2Size + RNODE_HEADER_L);
                _airtimeAccumMs += airtimeMs;
                _transmittedMs.fetch_add(uint32_t(airtimeMs),std::memory_order_relaxed);
                return;
            }

            _txLength = 0;

            if (!completionOnly && !(drainQueued && drainTx())) _radio->receive();
        }
        return;
    }
}

void LoRaInterface::loop() {
    if (_maintenance) { pollMaintenance(); return; }
    if (!_online || !_radio || _changingOwner || _notifying) return;
    if (!_radio->isRadioOnline()) { stop(); return; }
    _radio->irqService();
    refreshRadioTiming();
    discardExpired();
    if (!_txAllowed.load()) while (_txCount) removeQueued(0, handheld::TxReceiptEvent::Dropped, "TX disabled");
    if (!_online || _maintenance) return;
    if (_txPending) { pollActiveTx(false); return; }

    if (_splitRxPending && (millis() - _splitRxTimestamp > _splitRxTimeoutMs)) {
        unsigned long age = millis() - _splitRxTimestamp;
        Serial.printf("[LORA_IF] RX SPLIT timeout after %lums (limit=%lums frame=%.0fms), discarding partial\n",
                      age, _splitRxTimeoutMs, _singleFrameAirtimeMs);
        _splitRxPending = false;
        _splitRxLength = 0;
    }

    static unsigned long lastRxDebug = 0;
    if (millis() - lastRxDebug > 30000) {
        lastRxDebug = millis();
        int rssi = _radio->currentRssi();
        uint8_t status = _radio->getStatus();
        Serial.printf("[LORA_IF] RX: RSSI=%d dBm, status=0x%02X\n", rssi, status);
    }

    if (!_radio->packetAvailable) { drainTx(); return; }
    _radio->packetAvailable = false;

    int packetSize = _radio->parsePacket();
    if (packetSize <= RNODE_HEADER_L) {
        if (packetSize > 0) {
            Serial.printf("[LORA_IF] RX runt packet (%d bytes), discarding\n", packetSize);
        }
        _radio->receive();
        return;
    }

    uint8_t raw[MAX_PACKET_SIZE];
    if (packetSize > static_cast<int>(sizeof(raw))) { _radio->receive(); return; }
    memcpy(raw, _radio->packetBuffer(), packetSize);

    _lastRxRssi = _radio->packetRssi();
    _lastRxSnr = _radio->packetSnr();

    uint8_t header = raw[0];
    int payloadSize = packetSize - RNODE_HEADER_L;
    uint8_t seq = header & RNODE_NIBBLE_SEQ;
    bool isSplit = (header & RNODE_FLAG_SPLIT) != 0;

    if (_reconfigurePending && isSplit && (!_splitRxPending || seq != _splitRxSeq)) {
        if (!drainTx() && !_txPending) _radio->receive();
        return;
    }

    if (isSplit) {

        if (!_splitRxPending) {

            _splitRxPending = true;
            _splitRxSeq = seq;
            memcpy(_splitRxBuffer.data(), raw + RNODE_HEADER_L, payloadSize);
            _splitRxLength = payloadSize;
            _splitRxTimestamp = millis();

            Serial.printf("[LORA_IF] RX SPLIT frame 1: %d bytes (seq=0x%02X), RSSI=%d, SNR=%.1f, timeout=%lums\n",
                payloadSize, seq, _lastRxRssi, _lastRxSnr, _splitRxTimeoutMs);
            _radio->receive();
            return;
        } else if (seq == _splitRxSeq) {

            Serial.printf("[LORA_IF] RX SPLIT frame 2: %d bytes (seq=0x%02X), RSSI=%d, SNR=%.1f, age=%lums\n",
                payloadSize, seq, _lastRxRssi, _lastRxSnr, millis() - _splitRxTimestamp);

            const size_t totalSize = _splitRxLength + payloadSize;
            _splitRxPending = false;

            Serial.printf("[LORA_IF] RX SPLIT reassembled: %d bytes total\n", (int)totalSize);

            if (totalSize > ON_AIR_MTU) {
                Serial.printf("[LORA_IF] RX SPLIT over MTU (%d) — dropped\n", (int)totalSize);
                _splitRxLength = 0;
                if (!drainTx() && !_txPending) _radio->receive();
                return;
            }
            memcpy(_splitRxBuffer.data() + _splitRxLength, raw + RNODE_HEADER_L, payloadSize);

            deliver(_splitRxBuffer.data(), totalSize);
            _splitRxLength = 0;

            if (!drainTx() && !_txPending) _radio->receive();
            return;
        } else {

            Serial.printf("[LORA_IF] RX SPLIT new seq (had 0x%02X, got 0x%02X), previous frame 2 lost\n",
                _splitRxSeq, seq);
            _splitRxSeq = seq;
            memcpy(_splitRxBuffer.data(), raw + RNODE_HEADER_L, payloadSize);
            _splitRxLength = payloadSize;
            _splitRxTimestamp = millis();
            _radio->receive();
            return;
        }
    }

    if (_splitRxPending) {
        Serial.printf("[LORA_IF] RX non-split %d bytes while awaiting split frame 2 (kept)\n", payloadSize);
    }

    Serial.printf("[LORA_IF] RX %d bytes (hdr=0x%02X, payload=%d, rns flags=0x%02X hops=%u), RSSI=%d, SNR=%.1f\n",
                  packetSize, header, payloadSize, payloadSize > 0 ? raw[RNODE_HEADER_L] : 0,
                  payloadSize > 1 ? unsigned(raw[RNODE_HEADER_L + 1]) : 0u, _lastRxRssi, _lastRxSnr);

    deliver(raw + RNODE_HEADER_L, payloadSize);

    if (!_txPending) {
        _radio->receive();
    }
}

float LoRaInterface::airtimeUtilization() const {
    if (_airtimeAccumMs <= 0) return 0;
    unsigned long elapsed = millis() - _airtimeWindowStart;
    if (elapsed == 0) elapsed = 1;
    float windowMs = std::min((float)elapsed, (float)AIRTIME_WINDOW_MS);
    return _airtimeAccumMs / windowMs;
}

unsigned long LoRaInterface::computeSplitRxTimeoutMs(float frameAirtimeMs) const {
    if (frameAirtimeMs <= 0) return SPLIT_RX_TIMEOUT_FLOOR_MS;

    if (!std::isfinite(frameAirtimeMs) || frameAirtimeMs >= SPLIT_RX_TIMEOUT_CEIL_MS)
        return SPLIT_RX_TIMEOUT_CEIL_MS;
    return handheld::radio_timing::splitReceiveTimeoutMs(
        static_cast<uint32_t>(ceilf(frameAirtimeMs)));
}

void LoRaInterface::refreshRadioTiming(bool forceLog) {
    if (!_radio || !_radio->isRadioOnline()) {
        if (_bitrate == 0) _bitrate = 1;
        return;
    }

    unsigned long now = millis();

    _lastTimingRefreshMs = now;

    uint32_t newBitrate = _radio->getBitrate();
    if (newBitrate == 0) newBitrate = (_bitrate > 0) ? _bitrate : 1;
    float newFrameAirtime = _radio->getAirtime(MAX_PACKET_SIZE);
    unsigned long newTimeout = computeSplitRxTimeoutMs(newFrameAirtime);

    bool changed = forceLog || newBitrate != _bitrate ||
                   newTimeout != _splitRxTimeoutMs ||
                   fabsf(newFrameAirtime - _singleFrameAirtimeMs) >= 1.0f;

    _bitrate = newBitrate;
    _singleFrameAirtimeMs = newFrameAirtime;
    _splitRxTimeoutMs = newTimeout;

    if (changed) {
        Serial.printf("[LORA_IF] timing: bitrate=%lu bps frame=%.0fms split_timeout=%lums ldro=%s\n",
                      (unsigned long)_bitrate,
                      _singleFrameAirtimeMs,
                      _splitRxTimeoutMs,
                      _radio->lowDataRateEnabled() ? "on" : "off");
    }
}

bool LoRaInterface::admitsVoice(size_t rawLength, uint32_t intervalMs, uint8_t hops) const {
    if (!isOnline() || _maintenance || _reconfigurePending || !hops || rawLength > RNODE_SINGLE_MTU || !intervalMs) return false;
    const float airtime = packetAirtimeMs(rawLength);
    return airtime > 0 && airtime * hops < intervalMs;
}

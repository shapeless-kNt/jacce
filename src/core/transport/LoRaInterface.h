#pragma once

#include <stdint.h>

#include <functional>
#include <array>
#include <atomic>

#include "radio/BoardRadio.h"
#include "radio/SX1262Timing.h"
#include "radio/RadioTimingPolicy.h"
#include "transport/TxLease.h"

class LoRaInterface {
public:
    LoRaInterface(BoardRadio* radio, const char* name = "LoRaInterface");
    ~LoRaInterface();

    bool start();

    void setTxAllowed(bool allowed) { _txAllowed.store(allowed); }
    bool txAllowed() const { return _txAllowed.load(); }
    void stop();
    void loop();

    bool pollBeforeBlockingWork();

    void beginMaintenance();
    void pollMaintenance();
    bool maintenanceDrained() const {
        return _maintenance && !_maintenanceTxFailed && !_txPending && !_splitTxPending && _txCount == 0;
    }
    bool maintenanceFailed() const { return _maintenanceTxFailed; }
    uint32_t maintenanceDroppedRaw() const { return _maintenanceDroppedRaw; }

    uint32_t queuedDropped() const { return _queuedDropped; }

    using RawSink = std::function<void(const uint8_t* data, size_t len)>;
    void setRawSink(RawSink sink) { _rawSink = sink; }

    bool sendRaw(const uint8_t* data, size_t len) { return accepted(send_outgoing(data, len)); }
    bool sendLeased(const uint8_t* data, size_t len, const handheld::TxLease& lease) {
        return accepted(offerLeased(data, len, lease));
    }
    handheld::TxOffer offerLeased(const uint8_t* data, size_t len, const handheld::TxLease& lease) {
        return send_outgoing(data, len, &lease);
    }
    using TxValidator = bool (*)(void*, const handheld::TxLease&);

    void setTxValidator(void* context, TxValidator validator);

    void setReceiptHook(void* context, handheld::TxReceiptHook hook);
    uint32_t generation() const { return _generation; }

    float airtimeUtilization() const;
    float packetAirtimeMs(size_t len) const;
    uint32_t transmittedMs() const { return _transmittedMs.load(std::memory_order_relaxed); }

    int lastRxRssi() const { return _lastRxRssi; }
    float lastRxSnr() const { return _lastRxSnr; }
    bool isOnline() const { return _online && _radio && _radio->isRadioOnline(); }

    void pauseForReconfigure(bool pause) { _reconfigurePending = pause; }
    bool beginNewNetwork();

    bool busy() const { return _txPending || _splitTxPending || _splitRxPending || _txCount != 0; }
    bool canReconfigure() const {
        return isOnline() && !_maintenance && !_changingOwner && !_notifying &&
               !_txPending && !_splitTxPending && !_splitRxPending && _txCount == 0;
    }
    unsigned long splitRxTimeoutMs() const { return _splitRxTimeoutMs; }
    float singleFrameAirtimeMs() const { return _singleFrameAirtimeMs; }

    bool admitsVoice(size_t rawLength, uint32_t intervalMs, uint8_t hops) const;
    uint32_t bitrate() const { return _bitrate; }

    uint32_t txWaitBudgetMs(uint32_t packets) const;

private:
    std::atomic<bool> _txAllowed{true};
    static bool accepted(handheld::TxOffer offer) {
        return offer == handheld::TxOffer::Queued || offer == handheld::TxOffer::Started;
    }
    handheld::TxOffer send_outgoing(const uint8_t* data, size_t len,
                                   const handheld::TxLease* lease = nullptr);
    bool transmitNow(const uint8_t* data, size_t len);
    void pollActiveTx(bool completionOnly, bool drainQueued = true);
    bool drainTx();
    void discardExpired();
    void removeQueued(size_t index, handheld::TxReceiptEvent event = handheld::TxReceiptEvent::Dropped,
                      const char* cause = "owner retired");
    void notifyReceipt(handheld::TxReceipt, handheld::TxReceiptEvent);
    bool pacingReady() const;
    void refreshRadioTiming(bool forceLog = false);
    unsigned long computeSplitRxTimeoutMs(float frameAirtimeMs) const;

    static constexpr size_t RETICULUM_MTU = 500;

    static constexpr size_t ON_AIR_MTU = 508;
    void deliver(const uint8_t* frame, size_t len);

    RawSink _rawSink;

    char _name[32] = {};
    bool _online = false;
    bool _maintenance = false, _maintenanceTxFailed = false;
    bool _reconfigurePending = false;
    uint32_t _maintenanceDroppedRaw = 0;
    uint32_t _queuedDropped = 0;
    uint32_t _generation = 0;
    uint32_t _bitrate = 0;

    BoardRadio* _radio;
    bool _txPending = false;
    std::array<uint8_t, ON_AIR_MTU> _txData{};
    size_t _txLength = 0;

    static constexpr int TX_QUEUE_MAX = 4;
    struct QueuedFrame {
        std::array<uint8_t, RETICULUM_MTU> data{};
        handheld::TxLease lease;
        uint32_t queuedAt = 0;
        uint16_t length = 0;
    };
    std::array<QueuedFrame, TX_QUEUE_MAX> _txQueue{};
    size_t _txCount = 0;
    void* _validatorContext = nullptr;
    TxValidator _validator = nullptr;
    void* _receiptContext = nullptr;
    handheld::TxReceiptHook _receiptHook = nullptr;
    bool _notifying = false, _changingOwner = false;
    bool queueLive(const QueuedFrame& frame) const;
    uint32_t _nextTxMs = 0;
    bool _pacingActive = false;

    bool _splitTxPending = false;
    uint8_t _splitTxHeader = 0;

    static constexpr unsigned long SPLIT_RX_TIMEOUT_FLOOR_MS = 5000;
    static constexpr unsigned long SPLIT_RX_TIMEOUT_CEIL_MS =
        handheld::radio_timing::MAX_SPLIT_RX_TIMEOUT_MS;
    bool _splitRxPending = false;
    uint8_t _splitRxSeq = 0;
    std::array<uint8_t, ON_AIR_MTU> _splitRxBuffer{};
    size_t _splitRxLength = 0;
    unsigned long _splitRxTimestamp = 0;
    unsigned long _splitRxTimeoutMs = SPLIT_RX_TIMEOUT_FLOOR_MS;
    float _singleFrameAirtimeMs = 0;
    unsigned long _lastTimingRefreshMs = 0;

    int _lastRxRssi = 0;
    float _lastRxSnr = 0;

    unsigned long _airtimeWindowStart = 0;
    float _airtimeAccumMs = 0;
    std::atomic<uint32_t> _transmittedMs{0};
    static constexpr unsigned long AIRTIME_WINDOW_MS = 60000;
public:

    bool airtimeLimited() const { return false; }
};

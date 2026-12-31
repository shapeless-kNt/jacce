#pragma once

#include <stddef.h>
#include <stdint.h>
#include "ratspeak_protocol.h"
#include "protocol/RustClock.h"
#include "transport/TxLease.h"

class LoRaInterface;
class TCPClientInterface;
class RnsAutoInterface;
class WiFiInterface;

class RustPumpSink {
public:
    virtual ~RustPumpSink() = default;
    virtual void onAnnounceEvent(const rs_handheld_announce_event_t& ev, uint8_t ifaceId) = 0;
    virtual void onPropagationAnnounce(const rs_handheld_announce_event_t&, uint8_t) {}
    virtual void onVoiceAnnounce(const rs_handheld_announce_event_t&, uint8_t) {}
    virtual void onRrcAnnounce(const rs_handheld_announce_event_t&, uint8_t) {}
    virtual void onLocalFrame(const rs_handheld_local_frame_t& f, uint8_t ifaceId) = 0;

    virtual void onOwnPathRequest(uint8_t ifaceId, const uint8_t tag[16], size_t tagLen) = 0;
    virtual void onEndpointPathRequest(uint8_t ifaceId, const uint8_t tag[16], size_t tagLen, uint32_t endpoint) {
        if (endpoint == 0) onOwnPathRequest(ifaceId, tag, tagLen);
    }
};

class RustInterfacePump {
public:
    static constexpr uint8_t LORA_IFACE_ID = 0;
    static constexpr uint8_t TCP_IFACE_BASE = 1;
    static constexpr size_t MAX_TCP = 4;
    static constexpr uint8_t AUTO_IFACE_ID = 5;
    static constexpr uint8_t WIFI_AP_IFACE_ID = 6;

    struct Counters {
        uint32_t rxFrames = 0;
        uint32_t rxAccepted = 0;
        uint32_t rxDuplicates = 0;
        uint32_t rxAnnounces = 0;
        uint32_t rxLocal = 0;
        uint32_t rxPathReqSelf = 0;
        uint32_t rxAnnounceIgnored = 0;
        uint32_t rxDropped = 0;
        uint32_t rxErrors = 0;
        uint32_t txFrames = 0;
        uint32_t txDropped = 0;
    };

    void begin(rs_handheld_rns_t* ctx, RustClock* clock);

    void stop();
    bool started() const { return _ctx != nullptr; }

    void setSink(RustPumpSink* sink) { _sink = sink; }

    void attachLoRa(LoRaInterface* lora);
    int attachTcp(TCPClientInterface* tcp);
    void detachTcpAll();
    void replaceTcp(size_t index);
    void replaceLoRa();
    void attachAuto(RnsAutoInterface* autoIface);
    void attachWifiAp(WiFiInterface* wifiAp);

    bool loraOnline() const;
    bool anyInterfaceOnline() const { return liveTargets() != 0; }
    bool loraTxAllowed() const;
    uint8_t transmitTargets() const {
        uint8_t mask = liveTargets();
        if (!loraTxAllowed()) mask &= uint8_t(~(1u << LORA_IFACE_ID));
        return mask;
    }
    void transmitGenerations(uint32_t (&out)[WIFI_AP_IFACE_ID + 1]) const {
        const uint8_t mask = transmitTargets();
        for (uint8_t id = 0; id <= WIFI_AP_IFACE_ID; ++id)
            out[id] = mask & (1u << id) ? _generations[id] : 0;
    }
    uint32_t liveGeneration(uint8_t id) const { return interfaceOnline(id) ? _generations[id] : 0; }
    bool interfaceOnline(uint8_t id) const { return id <= WIFI_AP_IFACE_ID && (liveTargets() & (1u << id)); }

    uint32_t interfaceBitrate(uint8_t ifaceId) const;
    bool admitsVoice(uint8_t ifaceId, size_t rawLength, uint32_t intervalMs, uint8_t hops) const;
    uint32_t interfaceTxWaitMs(uint8_t ifaceId, uint32_t packets) const;
    uint32_t interfaceGeneration(uint8_t ifaceId);
    int lastLoraRssi() const;
    float lastLoraSnr() const;

    void loop();
    bool pollRadioBeforeBlockingWork();

    bool sendTo(uint8_t ifaceId, const uint8_t* data, size_t len);
    bool sendAll(const uint8_t* data, size_t len);
    uint8_t sendTargets(const uint8_t* data, size_t len, uint8_t targets);

    bool captureLease(uint8_t ifaceId, const uint8_t* data, size_t len,
                      handheld::TxLease& lease);
    bool captureLeaseAt(uint8_t ifaceId, const uint8_t* data, size_t len,
                        uint64_t bornMs, uint32_t maxWaitMs, handheld::TxLease& lease);
    bool leaseLive(const handheld::TxLease& lease);
    bool sendLeased(const uint8_t* data, size_t len, const handheld::TxLease& lease);
    void setReceiptHook(handheld::TxReceiptHook hook, void* context);

    handheld::TxOffer offerReceipt(const uint8_t* data, size_t len,
                                  const handheld::TxLease& lease);

    bool sendRetainedTo(uint8_t ifaceId, const uint8_t* data, size_t len,
                        const handheld::TxLease& retained);

    const Counters& counters() const { return _counters; }

private:
    void ingest(const uint8_t* data, size_t len, uint8_t ifaceId);
    void drainOutbound();
    int32_t interfaceMode(uint8_t ifaceId) const;
    bool writeLeased(const uint8_t* data, size_t len, const handheld::TxLease& lease);
    uint8_t liveTargets() const;
    uint32_t syncGeneration(uint8_t ifaceId);
    bool syncInterfaceFacts();
    void invalidateInterface(uint8_t ifaceId);
    void replaceInterface(uint8_t ifaceId);
    static bool receiptHook(void*, handheld::TxReceipt, handheld::TxReceiptEvent);
    void* _receiptContext = nullptr;
    handheld::TxReceiptHook _receiptHook = nullptr;
    bool _changingReceiptHook = false;
    bool _stopping = false;
    uint32_t _generations[7] = {1, 1, 1, 1, 1, 1, 1};
    uint32_t _driverGenerations[7] = {};

    rs_handheld_rns_t* _ctx = nullptr;
    RustClock* _clock = nullptr;
    RustPumpSink* _sink = nullptr;
    LoRaInterface* _lora = nullptr;
    TCPClientInterface* _tcp[MAX_TCP] = {};
    size_t _tcpCount = 0;
    RnsAutoInterface* _auto = nullptr;
    WiFiInterface* _wifiAp = nullptr;
    Counters _counters;

    rs_handheld_announce_event_t _event;
    rs_handheld_local_frame_t _local;
    uint8_t _pathRequestTag[16] = {};
    struct PendingFrame {
        uint8_t data[500] = {};
        uint8_t token[handheld::TxLease::TokenBytes] = {};
        uint32_t generations[7] = {};
        uint16_t length = 0;
        uint8_t targets = 0;
    } _pending;

    PendingFrame _peek;
    uint64_t _peekIdentity = 0;
    uint32_t _drainEpoch = 1;
    uint32_t _prStampUs = 0;

    static constexpr uint32_t kTickMs = 100;
    uint32_t _lastTickMs = 0;
    bool _tickDue = true;
public:
    bool pathRequestStampBusy() const { return _prStampUs != 0; }
private:
    void stepPathRequestStamps();
    bool _draining = false;
    static_assert(sizeof(PendingFrame) <= 640, "Review pending-frame retention budget");
};

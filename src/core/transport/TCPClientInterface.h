#pragma once

#include "config/Config.h"
#include <NetworkClient.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <functional>
#include <atomic>
#include <cstddef>

class TCPClientInterface {
public:
    TCPClientInterface(const char* host, uint16_t port, const char* name);
    ~TCPClientInterface();

    bool start();
    void stop();

    void loop(unsigned long budgetMs = 25, size_t byteBudget = 1024);

    bool isConnected() {
        if (!reapConnectTask()) return false;
        return _client.connected();
    }
    bool canDestroy() { return reapConnectTask(); }
    uint32_t generation() const { return _generation; }
    const char* host() const { return _host; }
    uint16_t port() const { return _port; }

    using RawSink = std::function<void(const uint8_t* data, size_t len)>;
    void setRawSink(RawSink sink) { _rawSink = sink; }
    bool sendRaw(const uint8_t* data, size_t len) { return send_outgoing(data, len); }

    using LinkUp = bool (*)();
    static void setLinkUp(LinkUp f) { _linkUp = f; }

    bool retarget(const char* host, uint16_t port);

    void setInterfaceId(uint8_t id) { _ifaceId = id; }
    bool valid() const { return _valid; }

private:
    bool send_outgoing(const uint8_t* data, size_t len);
    void tryConnect();
    bool sendFrame(const uint8_t* data, size_t len);
    int readFrame(unsigned long start, unsigned long budgetMs, size_t& bytesLeft);
    static void connectTaskFn(void* arg);
    bool reapConnectTask();
    void waitForConnectTask();

    enum ConnectState : uint8_t {
        CS_IDLE       = 0,
        CS_CONNECTING = 1,
        CS_CONNECTED  = 2,
        CS_FAILED     = 3,
    };
    std::atomic<ConnectState> _connectState{CS_IDLE};
    TaskHandle_t _connectTask = nullptr;

    RawSink _rawSink;
    char _name[32] = {};
    bool _valid = false;
    std::atomic<bool> _online{false};
    uint32_t _generation = 0;

    NetworkClient _client;
    char _host[254] = {};
    uint16_t _port;
    unsigned long _lastAttempt = 0;
    unsigned long _lastRxTime = 0;

    static constexpr size_t CLEAR_MTU = 500;
    static constexpr size_t IFAC_MAX = 16;
    static constexpr size_t RX_BUFFER_SIZE = CLEAR_MTU + IFAC_MAX;
    static constexpr size_t WRAP_BUFFER_SIZE = CLEAR_MTU + 16;
    static constexpr size_t WIRE_MAX = WRAP_BUFFER_SIZE + IFAC_MAX;
    static constexpr size_t TX_BUFFER_SIZE = WIRE_MAX * 2 + 2;
    uint8_t _rxBuffer[RX_BUFFER_SIZE] = {};
    static uint8_t _txBuffer[TX_BUFFER_SIZE];
    static uint8_t _wrapBuffer[WRAP_BUFFER_SIZE];
    static uint8_t _ifacBuffer[WIRE_MAX];
    static uint8_t _clearBuffer[CLEAR_MTU];
    uint8_t _ifaceId = 1;

    unsigned long _reconnectBackoff = 1000;
    static inline LinkUp _linkUp = nullptr;

    uint8_t _hubTransportId[16] = {};
    bool _hubTransportIdKnown = false;

    unsigned long _hubRxCount = 0;
    unsigned long _txDropCount = 0;

    bool _inFrame = false;
    bool _escaped = false;
    size_t _rxPos = 0;

    static constexpr uint8_t FRAME_START = 0x7E;
    static constexpr uint8_t FRAME_ESC   = 0x7D;
    static constexpr uint8_t FRAME_XOR   = 0x20;

public:
    unsigned long lastRxTime() const { return _lastRxTime; }
    unsigned long hubRxCount() const { return _hubRxCount; }
};

#include "runtime/TaskOwner.h"
#include "TCPClientInterface.h"
#include "Ifac.h"
#include "config/Config.h"
#include "config/NetworkTiming.h"

#include <algorithm>
#include <lwip/sockets.h>
#include <cerrno>

uint8_t TCPClientInterface::_txBuffer[TX_BUFFER_SIZE] = {};
uint8_t TCPClientInterface::_wrapBuffer[WRAP_BUFFER_SIZE] = {};
uint8_t TCPClientInterface::_ifacBuffer[WIRE_MAX] = {};
uint8_t TCPClientInterface::_clearBuffer[CLEAR_MTU] = {};

bool TCPClientInterface::retarget(const char* host, uint16_t port) {
    handheld::assertDeviceOwner();
    stop();
    if (!reapConnectTask()) return false;
    if (_client.connected()) _client.stop();
    const size_t length = host ? strnlen(host, sizeof(_host)) : 0;
    _valid = length > 0 && length < sizeof(_host) && port != 0;
    memset(_host, 0, sizeof(_host));
    if (_valid) memcpy(_host, host, length + 1);
    _port = port;
    _hubTransportIdKnown = false;
    _inFrame = _escaped = false;
    _rxPos = 0;
    _reconnectBackoff = 1000;
    _lastAttempt = 0;
    return true;
}

TCPClientInterface::TCPClientInterface(const char* host, uint16_t port, const char* name)
    : _port(port)
{
    const size_t length = host ? strnlen(host, sizeof(_host)) : 0;
    _valid = length > 0 && length < sizeof(_host) && port != 0;
    if (_valid) memcpy(_host, host, length + 1);
    snprintf(_name, sizeof(_name), "%s", name ? name : "TCPClient");
}

TCPClientInterface::~TCPClientInterface() {
    stop();
    if (!reapConnectTask()) {
        Serial.printf("[TCP] Waiting for connect task before destroy: %s:%d\n",
                      _host, _port);
        waitForConnectTask();
    }
    if (_client.connected()) _client.stop();

}

bool TCPClientInterface::start() {
    handheld::assertDeviceOwner();
    if (!_valid) return false;
    _online = true;
    if (!_linkUp || _linkUp()) tryConnect();
    return true;
}

void TCPClientInterface::stop() {
    handheld::assertDeviceOwner();
    _online = false;
    if (!reapConnectTask()) {

        Serial.printf("[TCP] Stop deferred while connect task exits for %s:%d\n",
                      _host, _port);
        return;
    }
    if (_client.connected()) {
        _client.stop();
        Serial.printf("[TCP] Disconnected from %s:%d\n", _host, _port);
    }
}

void TCPClientInterface::waitForConnectTask() {
    while (!reapConnectTask()) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

bool TCPClientInterface::reapConnectTask() {
    handheld::assertDeviceOwner();
    if (_connectState == CS_CONNECTING) return false;
    if (!_connectTask) return true;

    if (eTaskGetState(_connectTask) != eSuspended) return false;
    const BaseType_t affinity = xTaskGetAffinity(_connectTask);
    if (affinity != tskNO_AFFINITY && affinity != xPortGetCoreID()) return false;
    vTaskDelete(_connectTask);
    _connectTask = nullptr;

    if (!_online) _client.stop();
    return true;
}

void TCPClientInterface::connectTaskFn(void* arg) {
    auto* self = static_cast<TCPClientInterface*>(arg);
    bool ok = self->_client.connect(self->_host, self->_port, TCP_CONNECT_TIMEOUT_MS);
    if (ok && self->_online) {
        const int enabled = 1;
        using namespace handheld::network_timing;
        ok = self->_client.setSocketOption(SOL_SOCKET, SO_KEEPALIVE, &enabled, sizeof(enabled)) == 0 &&
             self->_client.setSocketOption(IPPROTO_TCP, TCP_KEEPIDLE, &TcpKeepIdleSeconds, sizeof(int)) == 0 &&
             self->_client.setSocketOption(IPPROTO_TCP, TCP_KEEPINTVL, &TcpKeepIntervalSeconds, sizeof(int)) == 0 &&
             self->_client.setSocketOption(IPPROTO_TCP, TCP_KEEPCNT, &TcpKeepCount, sizeof(int)) == 0;
        if (!ok) {
            Serial.println("[TCP] Keepalive configuration failed; connection will retry");
            self->_client.stop();
        }
    }
    if (ok && !self->_online) {
        self->_client.stop();
        ok = false;
    }
    self->_connectState = ok ? CS_CONNECTED : CS_FAILED;

    for (;;) vTaskSuspend(nullptr);
}

void TCPClientInterface::tryConnect() {
    if (!reapConnectTask()) return;
    if (_generation == UINT32_MAX) { _online = false; return; }
    ++_generation;
    _lastAttempt = millis();
    _connectState = CS_CONNECTING;
    Serial.printf("[TCP] Connecting to %s:%d (async)...\n", _host, _port);
    BaseType_t ok = xTaskCreatePinnedToCore(connectTaskFn, "tcpconn", 4096,
                                          this, 1, &_connectTask, xPortGetCoreID());
    if (ok != pdPASS) {
        _connectState = CS_IDLE;
        _connectTask = nullptr;
        _reconnectBackoff = std::min(_reconnectBackoff * 2, (unsigned long)handheld::network_timing::ReconnectLimitMs);
        Serial.printf("[TCP] Failed to spawn connect task for %s:%d\n", _host, _port);
    }
}

void TCPClientInterface::loop(unsigned long budgetMs, size_t byteBudget) {
    handheld::assertDeviceOwner();
    if (!_online || budgetMs == 0 || byteBudget == 0) return;
    if (!reapConnectTask()) return;
    const unsigned long tcpStart = millis();

    if (_connectState == CS_CONNECTED) {
        _connectState = CS_IDLE;

        _inFrame = false;
        _escaped = false;
        _rxPos = 0;
        _hubTransportIdKnown = false;
        _lastRxTime = millis();
        _reconnectBackoff = 1000;

        _client.setNoDelay(true);

        Serial.printf("[TCP] Connected to %s:%d\n", _host, _port);
    } else if (_connectState == CS_FAILED) {
        _connectState = CS_IDLE;

        _lastAttempt = millis();

        _reconnectBackoff = std::min(_reconnectBackoff * 2, (unsigned long)handheld::network_timing::ReconnectLimitMs);
        _reconnectBackoff = std::min((unsigned long)handheld::network_timing::ReconnectLimitMs,
            _reconnectBackoff + (unsigned long)random(_reconnectBackoff / 5));
        Serial.printf("[TCP] Failed to connect to %s:%d (next retry in %lus)\n",
                      _host, _port, _reconnectBackoff / 1000);
    }

    if (_connectState == CS_CONNECTING) return;

    if (!_client.connected()) {
        if (_linkUp && !_linkUp()) return;
        if (millis() - _lastAttempt >= _reconnectBackoff) {
            tryConnect();
        }
        return;
    }

    for (int i = 0; i < 15 && byteBudget && _client.available() &&
         (millis() - tcpStart < budgetMs); i++) {
        unsigned long rxStart = millis();
        int len = readFrame(tcpStart, budgetMs, byteBudget);
        const uint8_t* frame = _rxBuffer;
        if (len > 0 && handheld::ifac::hooks.unmask) {

            size_t n = 0;
            if (!handheld::ifac::hooks.unmask(_ifaceId, _rxBuffer, size_t(len), _clearBuffer, sizeof _clearBuffer, &n) ||
                n == 0) {
                Serial.printf("[TCP] RX %d bytes dropped: IFAC mismatch\n", len);
                continue;
            }
            frame = _clearBuffer;
            len = int(n);
        } else if (len > int(CLEAR_MTU)) {
            continue;
        }
        if (len > 0) {
            _lastRxTime = millis();
            _hubRxCount++;

            if (len >= 35) {
                uint8_t flags = frame[0];
                uint8_t header_type = (flags >> 6) & 0x01;
                if (header_type == 1 && !_hubTransportIdKnown) {
                    memcpy(_hubTransportId, frame + 2, 16);
                    _hubTransportIdKnown = true;
                    char hex[33];
                    for (int j = 0; j < 16; j++) snprintf(hex + j*2, sizeof(hex) - j*2, "%02x", _hubTransportId[j]);
                    Serial.printf("[TCP] Learned hub transport_id: %.8s\n", hex);
                }
            }

            Serial.printf("[TCP] RX %d bytes from %s:%d (%lums)\n",
                          len, _host, _port, millis() - rxStart);
            if (_rawSink) {
                _rawSink(frame, (size_t)len);
            }
        } else {
            break;
        }
    }
}

bool TCPClientInterface::send_outgoing(const uint8_t* rawData, size_t rawLen) {
    handheld::assertDeviceOwner();
    struct View { const uint8_t* p; size_t n; const uint8_t* data() const { return p; } size_t size() const { return n; } };
    View data{rawData, rawLen};
    if (!rawData || rawLen == 0 || rawLen > CLEAR_MTU) return false;
    if (!_online) {
        Serial.printf("[TCP] TX BLOCKED (offline) %d bytes to %s:%d\n", (int)data.size(), _host, _port);
        return false;
    }
    if (_connectState == CS_CONNECTING) {
        Serial.printf("[TCP] TX BLOCKED (connecting) %d bytes to %s:%d\n", (int)data.size(), _host, _port);
        return false;
    }
    if (!_client.connected()) {
        Serial.printf("[TCP] TX BLOCKED (disconnected) %d bytes to %s:%d\n", (int)data.size(), _host, _port);
        return false;
    }

    if (_hubTransportIdKnown && data.size() >= 19) {
        uint8_t flags = data.data()[0];
        uint8_t header_type = (flags >> 6) & 0x01;
        uint8_t destination_type = (flags >> 2) & 0x03;
        uint8_t packet_type = flags & 0x03;
        bool link_packet = destination_type == 0x03;

        static const char* pt_names[] = {"DATA", "ANNOUNCE", "LINKREQ", "PROOF"};
        Serial.printf("[TCP-DIAG] send: %d bytes ht=%d dt=%d pt=%s(%d) to %s:%d\n",
            (int)data.size(), header_type, destination_type,
            (packet_type < 4) ? pt_names[packet_type] : "?", packet_type,
            _host, _port);
        if (packet_type == 0x03) {
            Serial.printf("[TCP-DIAG] *** PROOF packet being sent via TCP! ***\n");
        }

        if (packet_type != 0x01 && !link_packet) {
            if (header_type == 0) {

                uint8_t new_flags = flags | 0x50;

                size_t new_len = data.size() + 16;
                if (new_len > WRAP_BUFFER_SIZE) {
                    Serial.printf("[TCP] H1->H2 wrap too large (%d bytes), dropping\n", (int)new_len);
                    _txDropCount++;
                    return false;
                }
                _wrapBuffer[0] = new_flags;
                _wrapBuffer[1] = data.data()[1];
                memcpy(_wrapBuffer + 2, _hubTransportId, 16);
                memcpy(_wrapBuffer + 18, data.data() + 2, data.size() - 2);

                Serial.printf("[TCP] TX %d->%d bytes (H1->H2 wrap) to %s:%d\n",
                              (int)data.size(), (int)new_len, _host, _port);
                return sendFrame(_wrapBuffer, new_len);
            }
            else if (data.size() >= 35 && memcmp(data.data() + 2, _hubTransportId, 16) != 0) {

                memcpy(_wrapBuffer, data.data(), data.size());
                memcpy(_wrapBuffer + 2, _hubTransportId, 16);

                Serial.printf("[TCP] TX %d bytes (H2 transport_id fixed) to %s:%d\n",
                              (int)data.size(), _host, _port);
                return sendFrame(_wrapBuffer, data.size());
            }
        }
    }

    if (!_hubTransportIdKnown) {
        bool accepted = sendFrame(data.data(), data.size());
        Serial.printf("[TCP] TX %d bytes (hub ID pending) to %s:%d\n",
                      (int)data.size(), _host, _port);
        return accepted;
    } else {

        bool accepted = sendFrame(data.data(), data.size());
        Serial.printf("[TCP] TX %d bytes (passthrough) to %s:%d\n", (int)data.size(), _host, _port);
        return accepted;
    }
}

bool TCPClientInterface::sendFrame(const uint8_t* data, size_t len) {
    if (!data || len == 0 || len > WRAP_BUFFER_SIZE) return false;
    if (handheld::ifac::hooks.mask) {

        size_t masked = 0;
        if (!handheld::ifac::hooks.mask(_ifaceId, data, len, _ifacBuffer, sizeof _ifacBuffer, &masked) || !masked) {
            Serial.printf("[TCP] TX %d bytes dropped: IFAC mask failed\n", (int)len);
            _txDropCount++;
            return false;
        }
        data = _ifacBuffer;
        len = masked;
    }

    size_t maxFrameLen = len * 2 + 2;
    if (maxFrameLen > TX_BUFFER_SIZE) {
        Serial.printf("[TCP] TX frame too large (%d bytes), dropping\n", (int)len);
        _txDropCount++;
        return false;
    }
    size_t pos = 0;
    _txBuffer[pos++] = FRAME_START;
    for (size_t i = 0; i < len && pos < TX_BUFFER_SIZE - 2; i++) {
        if (data[i] == FRAME_START || data[i] == FRAME_ESC) {
            _txBuffer[pos++] = FRAME_ESC;
            _txBuffer[pos++] = data[i] ^ FRAME_XOR;
        } else {
            _txBuffer[pos++] = data[i];
        }
    }
    _txBuffer[pos++] = FRAME_START;
    const int written = ::send(_client.fd(), _txBuffer, pos, MSG_DONTWAIT);
    if (written != static_cast<int>(pos)) {
        _txDropCount++;

        if (written >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR))
            _client.stop();
        Serial.printf("[TCP] TX short write (%d/%d bytes)\n", (int)written, (int)pos);
        return false;
    }

    return true;
}

int TCPClientInterface::readFrame(unsigned long start, unsigned long budgetMs, size_t& bytesLeft) {
    if (!_client.available()) return 0;

    while (bytesLeft && millis() - start < budgetMs && _client.available()) {
        const int value = _client.read();
        if (value < 0) break;
        const uint8_t b = (uint8_t)value;
        --bytesLeft;

        if (b == FRAME_START) {
            if (_inFrame && _rxPos > 0) {

                size_t frameLen = _rxPos;
                _inFrame = false;
                _escaped = false;
                _rxPos = 0;
                return frameLen;
            }
            _inFrame = true;
            _rxPos = 0;
            _escaped = false;
            continue;
        }

        if (!_inFrame) continue;

        if (b == FRAME_ESC) {
            _escaped = true;
            continue;
        }

        if (_rxPos == RX_BUFFER_SIZE) {

            _inFrame = false;
            _escaped = false;
            _rxPos = 0;
            continue;
        }
        if (_escaped) {
            _rxBuffer[_rxPos++] = b ^ FRAME_XOR;
            _escaped = false;
        } else {
            _rxBuffer[_rxPos++] = b;
        }
    }

    return 0;
}

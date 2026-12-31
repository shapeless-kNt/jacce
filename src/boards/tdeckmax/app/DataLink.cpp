#include "app/DataLink.h"

#include <Arduino.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_netif_ppp.h>

#include <atomic>
#include <mutex>
#include "app/LinkDns.h"

namespace jacce::fw::datalink {
namespace {

struct Driver {
    esp_netif_driver_base_t base;
};

esp_netif_t* netif = nullptr;
// init() runs on the modem task. Publish only a fully attached, long-lived
// interface to network consumers and the asynchronous event handlers.
std::atomic<esp_netif_t*> published{nullptr};
void (*wakeOwner)() = nullptr;
std::mutex lifecycle;
uint32_t session = 0;
Driver driver{};
Writer writer;
portMUX_TYPE trafficLock=portMUX_INITIALIZER_UNLOCKED;
utility::Bytes traffic;
void account(size_t n,bool rx){portENTER_CRITICAL(&trafficLock);auto& v=rx?traffic.rx:traffic.tx;v=utility::saturatingAdd(v,n);portEXIT_CRITICAL(&trafficLock);}
std::atomic<State> st{State::Down};
std::atomic<bool> closingNow{false};
std::atomic<uint32_t> ip{0};
std::atomic<uint32_t> modemDns[2] = {{0}, {0}};
std::atomic<uint32_t> linkDns[2] = {{0}, {0}};

bool active() {
    const auto state = st.load();
    return state == State::Starting || state == State::Up;
}

void clearAddress() {
    ip = 0;
    linkDns[0] = linkDns[1] = 0;
}

void ended(bool requested) {
    {
        std::lock_guard<std::mutex> lock(lifecycle);
        if (!active() && !closingNow) return;
        st = requested || closingNow ? State::Down : State::Failed;
        clearAddress();
        closingNow = false;
    }
    if (wakeOwner) wakeOwner();
}

esp_err_t transmit(void*, void* buffer, size_t len) {
    std::lock_guard<std::mutex> lock(lifecycle);
    if ((!active() && !closingNow) || !writer) return ESP_FAIL;
    writer(static_cast<const uint8_t*>(buffer), len);
    account(len,false);
    return ESP_OK;
}

esp_err_t postAttach(esp_netif_t* esp_netif, void* args) {
    auto* d = static_cast<Driver*>(args);
    d->base.netif = esp_netif;
    esp_netif_driver_ifconfig_t cfg = {};
    cfg.handle = d;
    cfg.transmit = transmit;
    esp_err_t result = esp_netif_set_driver_config(esp_netif, &cfg);
    if (result != ESP_OK) return result;
    esp_netif_ppp_config_t ppp = {};
    result = esp_netif_ppp_get_params(esp_netif, &ppp);
    if (result != ESP_OK) return result;
    ppp.ppp_error_event_enabled = true;
    ppp.ppp_phase_event_enabled = false;
    return esp_netif_ppp_set_params(esp_netif, &ppp);
}

void onIp(void*, esp_event_base_t, int32_t id, void* data) {
    if (!data || (id != IP_EVENT_PPP_GOT_IP && id != IP_EVENT_PPP_LOST_IP)) return;
    auto* e = static_cast<ip_event_got_ip_t*>(data);
    if (!e->esp_netif || e->esp_netif != published.load()) return;
    if (id == IP_EVENT_PPP_GOT_IP) {
        uint32_t current;
        {
            std::lock_guard<std::mutex> lock(lifecycle);
            if (!active() || !e->ip_info.ip.addr) return;
            current = session;
        }

        esp_netif_dns_info_t d1 = {}, d2 = {};
        esp_netif_get_dns_info(netif, ESP_NETIF_DNS_MAIN, &d1);
        esp_netif_get_dns_info(netif, ESP_NETIF_DNS_BACKUP, &d2);
        if (d1.ip.type != ESP_IPADDR_TYPE_V4) d1 = {};
        if (d2.ip.type != ESP_IPADDR_TYPE_V4) d2 = {};
        if (!d1.ip.u_addr.ip4.addr && d2.ip.u_addr.ip4.addr) {
            d1 = d2;
            d2 = {};
#if CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF
            esp_netif_set_dns_info(netif, ESP_NETIF_DNS_MAIN, &d1);
#endif
        }
        if (d1.ip.u_addr.ip4.addr == 0) {

            const uint32_t quad9[2] = {ESP_IP4TOADDR(9, 9, 9, 9), ESP_IP4TOADDR(149, 112, 112, 112)};
            const bool fromModem = modemDns[0] != 0;
            const esp_netif_dns_type_t kind[2] = {ESP_NETIF_DNS_MAIN, ESP_NETIF_DNS_BACKUP};
            esp_netif_dns_info_t* out[2] = {&d1, &d2};
            for (int i = 0; i < 2; ++i) {
                const uint32_t a = fromModem ? modemDns[i].load() : quad9[i];
                if (!a) continue;
                out[i]->ip.type = ESP_IPADDR_TYPE_V4;
                out[i]->ip.u_addr.ip4.addr = a;
                esp_netif_set_dns_info(netif, kind[i], out[i]);
            }
            Serial.println(fromModem ? "[lte] no DNS from IPCP: using the bearer's resolvers (AT+CGCONTRDP)"
                                     : "[lte] the network gave no DNS: using Quad9");
        }
        {
            // esp_netif calls above can block while the modem task stops PPP.
            std::lock_guard<std::mutex> lock(lifecycle);
            if (session != current || !active()) return;
            ip = e->ip_info.ip.addr;
            linkDns[0] = d1.ip.u_addr.ip4.addr;
            linkDns[1] = d2.ip.u_addr.ip4.addr;
            st = State::Up;
        }
        if (wakeOwner) wakeOwner();

        Serial.printf("[lte] PPP up (IPv4 assigned), DNS " IPSTR " / " IPSTR ", default netif %s\n",
                      IP2STR(&d1.ip.u_addr.ip4), IP2STR(&d2.ip.u_addr.ip4),
                      esp_netif_get_default_netif() == netif ? "PPP" : "OTHER");
    } else if (id == IP_EVENT_PPP_LOST_IP) {
        // PPPERR_CONNECT posts LOST_IP in place of a status error.
        ended(false);
        Serial.println("[lte] PPP lost its IP");
    }
}

void onPpp(void*, esp_event_base_t, int32_t id, void* data) {
    if (!data || !published.load() || *static_cast<esp_netif_t**>(data) != published.load()) return;
    if (id > NETIF_PPP_ERRORNONE && id < NETIF_PP_PHASE_OFFSET) {
        Serial.printf("[lte] PPP ended (status %ld)\n", long(id));
        ended(id == NETIF_PPP_ERRORUSER);
    }
}

}

utility::Bytes takeTraffic(){portENTER_CRITICAL(&trafficLock);auto b=traffic;traffic={};portEXIT_CRITICAL(&trafficLock);return b;}
bool init(void (*notifyOwner)()) {
    if (netif) return true;
    esp_err_t e = esp_netif_init();
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return false;
    e = esp_event_loop_create_default();
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return false;
    esp_netif_config_t cfg = ESP_NETIF_DEFAULT_PPP();
    netif = esp_netif_new(&cfg);
    if (!netif) return false;
    driver.base.post_attach = postAttach;
    if (esp_netif_attach(netif, &driver) == ESP_OK &&
        esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID, onIp, nullptr) == ESP_OK) {
        if (esp_event_handler_register(NETIF_PPP_STATUS, ESP_EVENT_ANY_ID, onPpp, nullptr) == ESP_OK) {
            wakeOwner = notifyOwner;
            published = netif;
            return true;
        }
        esp_event_handler_unregister(IP_EVENT, ESP_EVENT_ANY_ID, onIp);
    }
    esp_netif_destroy(netif);
    netif = nullptr;
    driver = {};
    return false;
}

void start(Writer toModem) {
    if (!netif) return;
    {
        std::lock_guard<std::mutex> lock(lifecycle);
        if (active() || closingNow) return;
        ++session;
        writer = std::move(toModem);
        clearAddress();
        st = State::Starting;
    }
#if CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF
    linkdns::clear(netif);
#endif
    esp_netif_action_start(netif, nullptr, 0, nullptr);
}

void input(const uint8_t* data, size_t len) {
    if (netif && (active() || closingNow.load())) {account(len,true);esp_netif_receive(netif, const_cast<uint8_t*>(data), len, nullptr);}
}

bool stop(bool onlyIfStarting) {
    {
        std::lock_guard<std::mutex> lock(lifecycle);
        // An IP event may have won the race with a negotiation timeout.
        if (!netif || st == State::Down || (onlyIfStarting && st != State::Starting)) return false;
        closingNow = active();
        st = State::Down;
        clearAddress();
    }
    // Release the lifecycle lock before calling the network stack. LCP termination can call transmit().
    esp_netif_action_stop(netif, nullptr, 0, nullptr);
    return true;
}

bool closing() { return closingNow.load(); }
void closeDone() { closingNow = false; }

void setModemDns(uint32_t primary, uint32_t secondary) {
    modemDns[0] = primary;
    modemDns[1] = secondary;
}

bool dns(uint32_t out[2]) {
    std::lock_guard<std::mutex> lock(lifecycle);
    out[0] = st == State::Up ? linkDns[0].load() : 0;
    out[1] = st == State::Up ? linkDns[1].load() : 0;
    return out[0] != 0;
}
esp_netif_obj* pppNetif() { return published.load(); }

State state() { return st.load(); }
uint32_t ipv4() { return st == State::Up ? ip.load() : 0; }

}

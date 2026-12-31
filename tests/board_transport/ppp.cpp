// Run the data link driver with a synchronous event dispatcher.
#include "Arduino.h"
#include "app/DataLink.h"
using esp_err_t = int;
using esp_event_base_t = int;
using esp_netif_dns_type_t = int;
using portMUX_TYPE = int;
enum {
    ESP_OK, ESP_FAIL, ESP_ERR_INVALID_STATE, IP_EVENT, NETIF_PPP_STATUS,
    ESP_EVENT_ANY_ID, IP_EVENT_PPP_GOT_IP, IP_EVENT_PPP_LOST_IP,
    ESP_NETIF_DNS_MAIN, ESP_NETIF_DNS_BACKUP, NETIF_PPP_ERRORNONE,
    NETIF_PPP_ERRORUSER, NETIF_PP_PHASE_OFFSET
};
constexpr int ESP_IPADDR_TYPE_V4 = 0, portMUX_INITIALIZER_UNLOCKED = 0;
void portENTER_CRITICAL(int*) {}
void portEXIT_CRITICAL(int*) {}
#define IPSTR "%u"
#define IP2STR(a) ((a)->addr)
#define ESP_IP4TOADDR(a,b,c,d) ((a) | (b)<<8 | (c)<<16 | uint32_t(d)<<24)
#define ESP_NETIF_DEFAULT_PPP() {}
struct esp_netif_obj {} device, other;
using esp_netif_t = esp_netif_obj;
struct esp_netif_config_t {};
struct esp_netif_ppp_config_t { bool ppp_error_event_enabled, ppp_phase_event_enabled; };
struct esp_netif_driver_base_t {
    esp_netif_t* netif;
    esp_err_t (*post_attach)(esp_netif_t*, void*);
};
struct esp_netif_driver_ifconfig_t {
    void* handle;
    esp_err_t (*transmit)(void*, void*, size_t);
} output;
struct Ip { uint32_t addr; };
struct ip_event_got_ip_t { esp_netif_t* esp_netif; struct { Ip ip; } ip_info; };
struct esp_netif_dns_info_t { struct { int type; struct { Ip ip4; } u_addr; } ip; };
using Handler = void(*)(void*, int, int32_t, void*);
Handler ipHandler, statusHandler;
bool failRegistration = true, stopWhileReading = false;
int esp_netif_init() { return ESP_OK; }
int esp_event_loop_create_default() { return ESP_OK; }
esp_netif_t* esp_netif_new(esp_netif_config_t*) { return &device; }
esp_netif_t* esp_netif_get_default_netif() { return &device; }
void esp_netif_destroy(esp_netif_t*) { assert(!ipHandler && !statusHandler); }
int esp_netif_attach(esp_netif_t* n, void* d) {
    return static_cast<esp_netif_driver_base_t*>(d)->post_attach(n, d);
}
int esp_netif_set_driver_config(esp_netif_t*, esp_netif_driver_ifconfig_t* cfg) {
    output = *cfg;
    return ESP_OK;
}
int esp_netif_ppp_get_params(esp_netif_t*, esp_netif_ppp_config_t*) { return ESP_OK; }
int esp_netif_ppp_set_params(esp_netif_t*, esp_netif_ppp_config_t* cfg) {
    assert(cfg->ppp_error_event_enabled);
    return ESP_OK;
}
int esp_event_handler_register(int base, int, Handler h, void*) {
    if (base == NETIF_PPP_STATUS && failRegistration) return ESP_FAIL;
    (base == IP_EVENT ? ipHandler : statusHandler) = h;
    return ESP_OK;
}
void esp_event_handler_unregister(int base, int, Handler) {
    (base == IP_EVENT ? ipHandler : statusHandler) = nullptr;
}
void esp_netif_get_dns_info(esp_netif_t*, int kind, esp_netif_dns_info_t* out) {
    if (stopWhileReading) jacce::fw::datalink::stop();
    if (kind == ESP_NETIF_DNS_MAIN) out->ip.u_addr.ip4.addr = 42;
}
void esp_netif_set_dns_info(esp_netif_t*, int, esp_netif_dns_info_t*) {}
void esp_netif_action_start(esp_netif_t*, void*, int, void*) {}
void esp_netif_action_stop(esp_netif_t*, void*, int, void*) {}
void esp_netif_receive(esp_netif_t*, void*, size_t, void*) {}

#include "app/DataLink.cpp"
int main() {
    namespace dl = jacce::fw::datalink;
    using State = dl::State;
    assert(!dl::init() && !dl::pppNetif());
    failRegistration = false;
    static unsigned wakes = 0;
    assert(dl::init([] { ++wakes; }) && dl::pppNetif() == &device);
    ip_event_got_ip_t event{&device, {{123}}}, foreign{&other, {{456}}};
    uint32_t servers[2]{};
    uint8_t frame = 0x7e;
    auto write = [](const uint8_t*, size_t) {};
    auto send = [&] { return output.transmit(output.handle, &frame, 1); };
    auto got = [&] { ipHandler(nullptr, IP_EVENT, IP_EVENT_PPP_GOT_IP, &event); };
    dl::start(write);
    assert(dl::state() == State::Starting && send() == ESP_OK);
    got();
    assert(dl::state() == State::Up && dl::ipv4() == 123 && dl::dns(servers) && servers[0] == 42);
    ipHandler(nullptr, IP_EVENT, IP_EVENT_PPP_LOST_IP, &foreign);
    assert(dl::state() == State::Up && wakes == 1);
    ipHandler(nullptr, IP_EVENT, IP_EVENT_PPP_LOST_IP, &event);
    got(); // stale event must not resurrect the failed session
    assert(dl::state() == State::Failed && !dl::ipv4() && !dl::dns(servers) && !servers[0]);
    assert(send() == ESP_FAIL && wakes == 2);
    dl::start(write);
    stopWhileReading = true;
    got();
    assert(dl::state() == State::Down && !dl::ipv4() && !dl::dns(servers));
    assert(dl::closing() && send() == ESP_OK); // LCP terminate
    auto* handle = &device;
    statusHandler(nullptr, NETIF_PPP_STATUS, NETIF_PPP_ERRORUSER, &handle);
    assert(!dl::closing() && send() == ESP_FAIL && wakes == 3);
    stopWhileReading = false;
    dl::start(write);
    got();
    assert(dl::state() == State::Up && wakes == 4);
    puts("simulated board PASS ppp-lifecycle");
}

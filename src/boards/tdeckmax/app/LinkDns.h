#pragma once

#include <esp_netif.h>

#if CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF
#include <cstring>
#include <initializer_list>
#include <esp_netif_net_stack.h>
#include <lwip/dns.h>

namespace jacce::fw::linkdns {

// DHCP and IPCP can supply fewer servers than the previous lease. Clear
// only this interface's slots, on the TCP/IP task, before negotiating.
inline void clear(esp_netif_t* nif) {
    if (!nif) return;
    esp_netif_tcpip_exec([](void* context) -> esp_err_t {
        auto* n = static_cast<struct netif*>(esp_netif_get_netif_impl(static_cast<esp_netif_t*>(context)));
        if (!n) return ESP_FAIL;
        ip_addr_t empty{};
        ip_addr_set_ip4_u32_val(empty, 0);
        for (uint8_t i = 0; i < 2; ++i) dns_setserver_with_netif(n, i, &empty);
        return ESP_OK;
    }, nif);
}

// A DHCP renewal can change the stored addresses without a change of
// route. A DHCP start on a different link can also clear the global list.
inline void activate(esp_netif_t* nif) {
    if (!nif) return;
    if (esp_netif_get_default_netif() == nif) {
        bool same = true;
        for (const auto kind : {ESP_NETIF_DNS_MAIN, ESP_NETIF_DNS_BACKUP}) {
            esp_netif_dns_info_t own{}, active{};
            if (esp_netif_get_dns_info(nif, kind, &own) != ESP_OK ||
                esp_netif_get_dns_info(nullptr, kind, &active) != ESP_OK) return;
            if (own.ip.type != active.ip.type ||
                (own.ip.type == ESP_IPADDR_TYPE_V4
                     ? own.ip.u_addr.ip4.addr != active.ip.u_addr.ip4.addr
                     : std::memcmp(own.ip.u_addr.ip6.addr, active.ip.u_addr.ip6.addr,
                                   sizeof own.ip.u_addr.ip6.addr) != 0)) {
                same = false;
                break;
            }
        }
        if (same) return;
    }
    esp_netif_set_default_netif(nif);
}

} // namespace jacce::fw::linkdns
#endif

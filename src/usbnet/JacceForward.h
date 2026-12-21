#pragma once
// Executed on the lwIP thread. Default is deny even when no USB session exists.
struct netif;
struct pbuf;
#ifdef __cplusplus
extern "C" {
#endif
int jacce_ipv4_input(struct pbuf *, struct netif *);
int jacce_ipv4_forward(struct pbuf *);
#ifdef __cplusplus
}
#endif
#define LWIP_HOOK_IP4_INPUT(p, n) jacce_ipv4_input((p), (n))
#define LWIP_HOOK_IP4_CANFORWARD(p, addr) jacce_ipv4_forward(p)

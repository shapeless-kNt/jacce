#include "UsbNetwork.h"
#include "ForwardPolicy.h"
#include "JacceForward.h"
#include "app/DataLink.h"
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <esp_mac.h>
#include <esp_netif.h>
#include <esp_pm.h>
#include <esp_private/usb_phy.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <lwip/ip.h>
#include <lwip/ip4.h>
#include <lwip/netif.h>
#include <lwip/prot/ip4.h>
#include "tusb.h"

extern void usbBusAttach(bool);
extern "C" void jacce_usb_descriptors(bool,const uint8_t*);
namespace jacce::fw::usbnet {
namespace {
std::atomic<uint8_t> selected{Off};
std::atomic<Status> progress{Status::Off};
std::atomic<bool> enabled{false}, permitted{false}, ending{false};
std::atomic<int> lanId{0}, wanId{0};
std::atomic<uint32_t> wanIp{0};
esp_netif_t* lan=nullptr;
QueueHandle_t outgoing=nullptr;
esp_pm_lock_handle_t noSleep=nullptr;
usb_phy_handle_t phy=nullptr;
struct Frame { uint16_t n; uint8_t bytes[CFG_TUD_NET_MTU]; };

// lwIP must never wait for the USB task, including while the host is suspended.
esp_err_t send(void*, void* p, size_t n) {
    if (!enabled || !permitted || n<14 || n>CFG_TUD_NET_MTU) return ESP_FAIL;
    auto* f=static_cast<Frame*>(malloc(sizeof(Frame)));
    if (!f) return ESP_ERR_NO_MEM;
    f->n=static_cast<uint16_t>(n);
    memcpy(f->bytes,p,n);
    if (xQueueSend(outgoing,&f,0)==pdTRUE) return ESP_OK;
    free(f);
    return ESP_ERR_NO_MEM;
}
void releaseFrame(void*, void* p) { free(p); }
void flushQueue() {
    Frame* f;
    while (outgoing && xQueueReceive(outgoing,&f,0)==pdTRUE) free(f);
}
bool link(uint32_t& ip, uint32_t& dns) {
    auto* p=datalink::pppNetif();
    uint32_t servers[2]{};
    ip=datalink::ipv4();
    if (!permitted || !p || !ip || local(ntohl(ip)) || esp_netif_get_default_netif()!=p ||
        !esp_netif_is_netif_up(p) || !datalink::dns(servers)) return false;
    dns=servers[0];
    return dns && !local(ntohl(dns));
}
bool createLan(const uint8_t* mac, uint32_t dns) {
    esp_netif_ip_info_t address{};
    address.ip.addr=address.gw.addr=htonl(subnet+1);
    address.netmask.addr=htonl(0xffffff00u);
    esp_netif_inherent_config_t cfg=ESP_NETIF_INHERENT_DEFAULT_ETH();
    cfg.flags=static_cast<esp_netif_flags_t>(ESP_NETIF_DHCP_SERVER|ESP_NETIF_FLAG_AUTOUP);
    cfg.ip_info=&address;
    cfg.if_key="JACCE_USB";
    cfg.if_desc="usb-lan";
    cfg.route_prio=1;
    cfg.get_ip_event=cfg.lost_ip_event=0;
    memcpy(cfg.mac,mac,6);
    esp_netif_driver_ifconfig_t driver{};
    driver.handle=&lan;
    driver.transmit=send;
    driver.driver_free_rx_buffer=releaseFrame;
    esp_netif_config_t ncfg{};
    ncfg.base=&cfg;
    ncfg.driver=&driver;
    ncfg.stack=ESP_NETIF_NETSTACK_DEFAULT_ETH;
    lan=esp_netif_new(&ncfg);
    if (!lan) return false;
    esp_netif_dns_info_t d{};
    d.ip.type=ESP_IPADDR_TYPE_V4;
    d.ip.u_addr.ip4.addr=dns;
    uint8_t offer=1;
    if (esp_netif_dhcps_option(lan,ESP_NETIF_OP_SET,ESP_NETIF_DOMAIN_NAME_SERVER,&offer,sizeof offer)!=ESP_OK ||
        esp_netif_set_dns_info(lan,ESP_NETIF_DNS_MAIN,&d)!=ESP_OK) return false;
    esp_netif_action_start(lan,nullptr,0,nullptr);
    esp_netif_dhcp_status_t dhcp{};
    if (!esp_netif_is_netif_up(lan) || esp_netif_dhcps_get_status(lan,&dhcp)!=ESP_OK ||
        dhcp!=ESP_NETIF_DHCP_STARTED || esp_netif_napt_enable(lan)!=ESP_OK) return false;
    lanId=esp_netif_get_netif_impl_index(lan);
    wanId=esp_netif_get_netif_impl_index(datalink::pppNetif());
    return lanId>0 && wanId>0 && lanId!=wanId;
}
bool begin(uint32_t& ip, uint32_t& dns) {
    uint8_t mac[6];
    if (!link(ip,dns) || esp_read_mac(mac,ESP_MAC_BASE)!=ESP_OK) return false;
    mac[0]=(mac[0]|2u)&0xfeu;
    mac[5]^=0x40;
    outgoing=xQueueCreate(8,sizeof(Frame*));
    if (!outgoing || !createLan(mac,dns)) return false;
    if (esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP,0,"usb-lte",&noSleep)!=ESP_OK ||
        esp_pm_lock_acquire(noSleep)!=ESP_OK) return false;
    jacce_usb_descriptors(selected==Ecm,mac);
    usbBusAttach(false);
    vTaskDelay(pdMS_TO_TICKS(350));
    usb_phy_config_t cfg{};
    cfg.controller=USB_PHY_CTRL_OTG;
    cfg.target=USB_PHY_TARGET_INT;
    cfg.otg_mode=USB_OTG_MODE_DEVICE;
    cfg.otg_speed=USB_PHY_SPEED_FULL;
    if (usb_new_phy(&cfg,&phy)!=ESP_OK) return false;
    tusb_rhport_init_t init{};
    init.role=TUSB_ROLE_DEVICE;
    init.speed=TUSB_SPEED_FULL;
    return tusb_init(0,&init);
}
void run(void*) {
    uint32_t ip=0,dns=0;
    bool ok=begin(ip,dns);
    if (ok) {
        wanIp=ip;
        progress=Status::Waiting;
        int64_t check=0;
        bool seen=false;
        while (!ending && permitted) {
            const auto now=esp_timer_get_time();
            if (now>=check) {
                uint32_t current=0,server=0;
                if (!link(current,server) || current!=ip || server!=dns) break;
                check=now+250000;
            }
            tud_task_ext(2,false);
            if (tud_mounted()) seen=true;
            if (seen && !tud_mounted()) break;
            enabled=tud_ready() && !ending && permitted;
            progress=enabled ? Status::Sharing : Status::Waiting;
            Frame* f=nullptr;
            if (enabled && tud_network_can_xmit(CFG_TUD_NET_MTU) &&
                xQueueReceive(outgoing,&f,0)==pdTRUE) {
                tud_network_xmit(f->bytes,f->n);
                free(f);
            }
        }
        enabled=false;
        tud_disconnect();
        tud_deinit(0);
    }
    enabled=false;
    if (lan) {
        if (esp_netif_is_netif_up(lan)) {
            esp_netif_napt_disable(lan);
            esp_netif_action_stop(lan,nullptr,0,nullptr);
        }
        esp_netif_destroy(lan);
        lan=nullptr;
    }
    flushQueue();
    if (outgoing) { vQueueDelete(outgoing); outgoing=nullptr; }
    if (noSleep) { esp_pm_lock_release(noSleep); esp_pm_lock_delete(noSleep); }
    if (phy) usb_del_phy(phy);
    // One session per boot. A normal restart restores the Serial/JTAG PHY.
    progress=ok ? Status::Stopped : Status::Failed;
    vTaskDelete(nullptr);
}
}
uint8_t mode() { return selected.load(); }
Status status() { return progress.load(); }
bool start(uint8_t requested) {
    if ((requested!=Rndis && requested!=Ecm) || selected!=Off) return false;
    uint32_t ip,dns;
    permitted=true;
    if (!link(ip,dns)) { permitted=false; return false; }
    selected=requested;
    progress=Status::Starting;
    if (xTaskCreatePinnedToCore(run,"usb-lte",6144,nullptr,5,nullptr,0)!=pdPASS) {
        selected=Off; progress=Status::Off; permitted=false; return false;
    }
    return true;
}
void stop() { if (selected!=Off) { ending=true; permitted=false; enabled=false; } }
void observe(bool onLte,bool cable) { if (!onLte || !cable) stop(); }
} // namespace jacce::fw::usbnet

using namespace jacce::fw::usbnet;
// Both hooks run on lwIP's serialized input path. Remember the address before
// reverse NAT so unsolicited WAN packets cannot be routed to the USB peer.
static const pbuf* inputPacket;
static int inputId;
static uint32_t before;
extern "C" int jacce_ipv4_input(pbuf* p,netif* n) {
    inputPacket=nullptr;
    if (enabled && p && p->len>=sizeof(ip_hdr) && n) {
        inputPacket=p;
        inputId=netif_get_index(n);
        const auto* hdr=static_cast<const ip_hdr*>(p->payload);
        before=hdr->dest.addr;
    }
    return 0;
}
extern "C" int jacce_ipv4_forward(pbuf* p) {
    if (!enabled || !permitted || p!=inputPacket || !netif_default ||
        netif_ip4_addr(netif_default)->addr!=wanIp || !netif_is_up(netif_default) ||
        !netif_is_link_up(netif_default)) return 0;
    auto* out=ip4_route_src(ip4_current_src_addr(),ip4_current_dest_addr());
    if (!out) return 0;
    auto dest=ip4_current_dest_addr()->addr;
    bool accept=canRoute(true,lanId,wanId,netif_get_index(netif_default),inputId,
        netif_get_index(out),ntohl(ip4_current_src_addr()->addr),ntohl(dest),before==wanIp && dest!=before);
    return accept ? -1 : 0; // keep lwIP multicast/broadcast restrictions
}
extern "C" bool tud_network_recv_cb(const uint8_t* data,uint16_t n) {
    if (enabled && permitted && lan && n>=14 && n<=CFG_TUD_NET_MTU &&
        data[12]==8 && (data[13]==0 || data[13]==6)) {
        void* copy=malloc(n);
        if (copy) {
            memcpy(copy,data,n);
            esp_netif_receive(lan,copy,n,copy); // ethernetif owns the copy, including on failure
        }
    }
    return false; // have TinyUSB immediately rearm its receive buffer
}
extern "C" uint16_t tud_network_xmit_cb(uint8_t* dst,void* src,uint16_t len) {
    if (len>CFG_TUD_NET_MTU) return 0;
    memcpy(dst,src,len);
    return len;
}
extern "C" void tud_network_init_cb(void) {}
extern "C" uint32_t tusb_time_millis_api(void) { return static_cast<uint32_t>(esp_timer_get_time()/1000); }

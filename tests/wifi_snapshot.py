"""Exercise the MAX Wi-Fi driver with deterministic station responses."""
from pathlib import Path
import tempfile, subprocess
src=Path(__file__).resolve().parents[1]/'src'
board=src/'boards/tdeckmax'
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    (root/'lwip').mkdir()
    for name in ['Arduino.h','WiFi.h','esp_netif.h','esp_wifi.h','Text.h','esp_netif_net_stack.h','lwip/dns.h']:
        (root/name).touch()
    code=root/'driver.cpp'
    code.write_text(r'''
#include <cassert>
#include <cstdio>
#include <string>
#include <cstdint>
int sanitized=0, formats=0, ips=0, signals=0, dnsReads=0;
namespace jacce::text {
std::string sanitizeUntrusted(const std::string& raw,size_t n){
    ++sanitized;return raw.substr(0,n)+"!";
}
}
enum {WIFI_STA=1,WIFI_OFF=0,WL_CONNECTED=3,WIFI_SCAN_RUNNING=-1,WIFI_AUTH_OPEN=0};
struct IPAddress{
    uint32_t v;
    IPAddress(uint32_t x):v(x){}
    operator uint32_t()const{return v;}
    std::string toString()const{++formats;return std::to_string(v);}
    void fromString(const char*){}
};
struct {
    void println(const char*){}
    void printf(const char*,...){}
} Serial;
void esp_wifi_scan_stop(){}
using wifi_ps_type_t=int;
enum {ESP_OK=0,WIFI_PS_NONE=0,WIFI_PS_MIN_MODEM=1,WIFI_PS_MAX_MODEM=2};
using esp_err_t=int;
enum {ESP_FAIL=-1,ESP_NETIF_DNS_MAIN=0,ESP_NETIF_DNS_BACKUP=1,ESP_IPADDR_TYPE_V4=0};
struct ip_addr_t{
    int type=0;
    struct {
        struct {uint32_t addr=0;} ip4;
        struct {uint32_t addr[4]={};} ip6;
    } u_addr;
};
struct esp_netif_dns_info_t{ip_addr_t ip;};
struct netif{esp_netif_dns_info_t dns[2];};
struct esp_netif_t{struct netif impl;} wifiNet, cellular;
esp_netif_t* current=nullptr;
esp_netif_dns_info_t shared[2];
bool failDns=false,onStack=false;
int switches=0,clears=0;
esp_netif_t* esp_netif_get_default_netif(){return current;}
void esp_netif_set_default_netif(esp_netif_t* n){
    ++switches;current=n;
    for(int i=0;i<2;++i)shared[i]=n->impl.dns[i];
}
int esp_netif_get_dns_info(esp_netif_t* n,int i,esp_netif_dns_info_t* out){
    if(failDns)return ESP_FAIL;
    *out=n?n->impl.dns[i]:shared[i];return ESP_OK;
}
int esp_netif_tcpip_exec(int(*fn)(void*),void* ctx){
    onStack=true;int result=fn(ctx);onStack=false;return result;
}
void* esp_netif_get_netif_impl(esp_netif_t* n){assert(onStack);return &n->impl;}
void ip_addr_set_ip4_u32_val(ip_addr_t& out,uint32_t a){out.u_addr.ip4.addr=a;}
void dns_setserver_with_netif(struct netif* n,uint8_t i,const ip_addr_t* addr){
    assert(onStack && i<2);++clears;n->dns[i].ip=*addr;
}
uint32_t clockMs=0;
uint32_t millis(){return clockMs;}
int actualPs=0,psReads=0,psWrites=0,modeCalls=0,driverMode=0;
bool failMode=false,ignoreSleep=false,failQuery=false;
int esp_wifi_get_ps(int* value){++psReads;*value=actualPs;return failQuery?-1:ESP_OK;}
struct {
    bool up=false;
    int strength=-47;
    uint32_t ip=42,resolver=9;
    std::string name;
    struct {
        esp_netif_t* netif(){return &wifiNet;}
        bool config(IPAddress,IPAddress,IPAddress,IPAddress,IPAddress){return true;}
    } STA;
    void persistent(bool){}
    bool mode(int value){++modeCalls;if(failMode)return false;driverMode=value;return true;}
    void setAutoReconnect(bool){}
    bool setSleep(bool){++psWrites;if(!ignoreSleep)actualPs=WIFI_PS_MIN_MODEM;return true;}
    void disconnect(bool=false){up=false;}
    void begin(const char* s,const char*){name=s;}
    int status(){return up?WL_CONNECTED:0;}
    IPAddress localIP(){++ips;return ip;}
    IPAddress dnsIP(int i){++dnsReads;return resolver+i;}
    std::string SSID(int=-1){return name;}
    int RSSI(int=-1){++signals;return strength;}
    void scanDelete(){}
    int scanCode=WIFI_SCAN_RUNNING;
    int scanNetworks(bool,bool){return scanCode;}
    int scanComplete(){return 0;}
    int encryptionType(int){return 0;}
} WiFi;
#include "app/WifiLink.cpp"
int main(){
    using namespace jacce::fw::wifi;
    uint32_t servers[2]={};
    auto absent=[&](){assert(address().empty() && rssi()==0);assert(!dns(servers)&&!servers[0]&&!servers[1]);};
#if CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF
    namespace link=jacce::fw::linkdns;
    link::activate(nullptr);link::clear(nullptr);assert(!switches&&!clears);
    wifiNet.impl.dns[0].ip.u_addr.ip4.addr=9;
    wifiNet.impl.dns[1].ip.u_addr.ip4.addr=10;
    cellular.impl.dns[0].ip.u_addr.ip4.addr=21;
    link::activate(&wifiNet);assert(switches==1&&shared[1].ip.u_addr.ip4.addr==10);
    link::activate(&cellular);assert(switches==2&&!shared[1].ip.u_addr.ip4.addr);
    shared[0]={};
    failDns=true;link::activate(&cellular);assert(switches==2);
    failDns=false;link::activate(&cellular);assert(switches==3&&shared[0].ip.u_addr.ip4.addr==21);
    cellular.impl.dns[1].ip.type=6;
    link::activate(&cellular);assert(switches==4&&shared[1].ip.type==6);
    cellular.impl.dns[1].ip.u_addr.ip6.addr[3]=11;
    link::activate(&cellular);assert(switches==5&&shared[1].ip.u_addr.ip6.addr[3]==11);
    for(int i=0;i<1000;++i)link::activate(&cellular);
    assert(switches==5);
#endif
    for(int i=0;i<100;++i)poll(i);
    absent();assert(!ips && !signals && !formats && !sanitized);
    setNetworks({{"home","",{}}});setAllowed(true);poll(100);
#if CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF
    assert(clears==2&&!wifiNet.impl.dns[0].ip.u_addr.ip4.addr&&!wifiNet.impl.dns[1].ip.u_addr.ip4.addr);
    assert(current==&cellular&&shared[0].ip.u_addr.ip4.addr==21&&cellular.impl.dns[0].ip.u_addr.ip4.addr==21);
#endif
    assert(state()==State::Connecting && displaySsid()=="home!");
    WiFi.up=true;
    for(int i=0;i<1000;++i){
        WiFi.strength=-40-i%35;
        poll(101+i);
        assert(state()==State::Connected && !requiresAwake());
        assert(address()=="42" && displaySsid()=="home!" && rssi()==WiFi.strength);
    }
    assert(ips==1000 && signals==1000 && formats==1 && sanitized==1);
    assert(dnsReads==2&&dns(servers)&&servers[0]==9&&servers[1]==10);
    assert(psReads==1);
    printf("1000 linked polls: IP %d, RSSI %d, IP formats %d, SSID cleanups %d\n",ips,signals,formats,sanitized);
    WiFi.ip=43;WiFi.resolver=12;poll(1101);assert(address()=="43" && formats==2);
    assert(dnsReads==4&&dns(servers)&&servers[0]==12&&servers[1]==13);
    WiFi.ip=0;poll(1102);absent();assert(state()==State::Connecting);
    WiFi.up=true;WiFi.ip=43;poll(1103);assert(address()=="43");
    WiFi.name="other";poll(1104);absent();
    setNetworks({{"office","",{}}});poll(1105);
    assert(displaySsid()=="office!");
    WiFi.up=true;WiFi.ip=99;poll(1106);
    assert(address()=="99" && displaySsid()=="office!");
    WiFi.up=false;poll(1107);absent();
    setAllowed(false);poll(1108);absent();assert(displaySsid().empty());
    puts("PASS: off, joining, RSSI, DHCP, zero IP, SSID mismatch, new network, loss, off");
    assert(psReads>0 && psReads<10);
    for (unsigned p=0;p<3;++p){
        setEnergyPolicy({jacce::model::EnergyProfile(p),true});
        setNetworks({});
        auto calls=modeCalls;
        setAllowed(true);poll(clockMs);
        assert(driverMode==WIFI_OFF && modeCalls==calls);
        assert(startScan() && requiresAwake());
        std::vector<ScanResult> out;
        assert(scanResult(out));
        WiFi.scanCode=-2;
        assert(!startScan() && !requiresAwake() && driverMode==WIFI_OFF);
        WiFi.scanCode=WIFI_SCAN_RUNNING;
        assert(startScan());
        failMode=true;
        assert(cancelScan() && requiresAwake());
        failMode=false;
        assert(startScan() && driverMode==WIFI_STA);
        assert(cancelScan() && !cancelScan());
        assert(driverMode==WIFI_OFF && !requiresAwake());
        setNetworks({{"home","",{}}});
        failMode=true;poll(clockMs);calls=modeCalls;
        assert(state()==State::NoNetwork);
        for(int i=0;i<999;++i){++clockMs;poll(clockMs);}
        assert(modeCalls==calls);
        failMode=false;ignoreSleep=true;actualPs=WIFI_PS_NONE;
        ++clockMs;poll(clockMs);assert(state()==State::Connecting);
        WiFi.up=true;poll(clockMs);
        assert(state()==State::Connected && requiresAwake());
        auto reads=psReads;
        for(int i=0;i<999;++i){++clockMs;poll(clockMs);}
        assert(psReads==reads);
        ignoreSleep=false;++clockMs;poll(clockMs);
        assert(!requiresAwake() && actualPs==WIFI_PS_MIN_MODEM);
        WiFi.up=false;poll(++clockMs);
        WiFi.up=true;failQuery=true;poll(++clockMs);
        assert(requiresAwake());
        clockMs+=1000;failQuery=false;poll(clockMs);
        assert(!requiresAwake());
        const unsigned interval = p==2 ? 15000 : p==1 ? 5000 : 3000;
        clockMs=UINT32_MAX-2000;
        WiFi.strength=-51;++WiFi.ip;poll(clockMs);
        assert(rssi()==-51);
        const auto readings=signals;
        WiFi.strength=-66;
        for(unsigned i=1;i<interval;++i)poll(++clockMs);
        assert(rssi()==-51 && signals==readings);
        poll(++clockMs);assert(rssi()==-66 && signals==readings+1);
        WiFi.strength=-45;++WiFi.ip;poll(++clockMs);
        assert(rssi()==-45 && signals==readings+2);
        WiFi.up=false;poll(++clockMs);absent();
        WiFi.strength=-72;WiFi.up=true;poll(++clockMs);
        assert(rssi()==-72 && signals==readings+3);
        setEnergyPolicy({jacce::model::EnergyProfile(p),false});
        WiFi.strength=-57;poll(++clockMs);
        assert(rssi()==-57 && signals==readings+4);
        setEnergyPolicy({jacce::model::EnergyProfile(p),true});
        failMode=true;clockMs=UINT32_MAX-499;
        setAllowed(false);calls=modeCalls;
        assert(requiresAwake() && driverMode==WIFI_STA);
        clockMs=499;poll(clockMs);assert(modeCalls==calls);
        failMode=false;clockMs=500;poll(clockMs);
        assert(!requiresAwake() && driverMode==WIFI_OFF);
    }
    puts("PASS: all profiles, no idle start, scan completion/failure/cancel/reversal, start/stop failure, deferred sleep, failed readback, wrap");
}
''')
    exe=root/'wifi'
    for mode in ('0','1'):
        subprocess.run(['g++','-std=c++17','-DCONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF='+mode,'-I'+str(root),'-I'+str(board),'-I'+str(src),'-fsanitize=address,undefined','-no-pie',str(code),'-o',str(exe)],check=True)
        subprocess.run([str(exe)],check=True,timeout=10)

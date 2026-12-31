#include "app/WifiLink.h"

#include <Arduino.h>
#include <WiFi.h>

#include <algorithm>
#include <esp_netif.h>
#include <esp_wifi.h>

#include "Text.h"
#include "app/LinkDns.h"

namespace jacce::fw::wifi {
namespace {

constexpr uint32_t kJoinTimeoutMs = 15000;

std::vector<Network> nets;
bool allowed = false;
bool radioOn = false;
State st = State::Off;
size_t tryIdx = 0;
size_t triedInRound = 0;
uint32_t attemptAt = 0;
uint32_t roundEndAt = 0;
bool waitingRound = false;
power::EnergyPolicy energy{model::EnergyProfile::Balanced, false};
bool managedSleep = false;
uint8_t failedRounds = 0;
std::string joined, displayName, displayIp;
const std::string empty;
uint32_t lastIp = 0;
int8_t lastRssi = 0;
uint32_t rssiAt = 0;
uint32_t dnsAddr[2] = {0, 0};
bool scanning = false;
constexpr uint32_t kRecoveryMs = 1000;
bool transitionPending = false;
bool requestedOn = false;
uint32_t attemptedAt = 0;
uint32_t sleepAttemptAt = 0;

bool radio(bool on) {
    if (!transitionPending && radioOn == on) return true;
    const uint32_t now = millis();
    if (transitionPending && requestedOn == on && now - attemptedAt < kRecoveryMs) return false;
    requestedOn = on;
    attemptedAt = now;
    managedSleep = false;
    if (on) WiFi.persistent(false);
    else WiFi.disconnect(true);
    transitionPending = !WiFi.mode(on ? WIFI_STA : WIFI_OFF);
    if (transitionPending) return false;
    radioOn = on;
    if (on) {
        WiFi.setAutoReconnect(false);
        WiFi.setSleep(true);
        Serial.println("[wifi] station on");
    } else {
        Serial.println("[wifi] off");
    }
    return true;
}

bool psConfirmed() {
    wifi_ps_type_t ps;
    return esp_wifi_get_ps(&ps) == ESP_OK &&
           (ps == WIFI_PS_MIN_MODEM || ps == WIFI_PS_MAX_MODEM);
}

void finishScan() {
    scanning = false;
    if (!allowed || (energy.batch() && (nets.empty() || waitingRound))) radio(false);
}

void begin(size_t i, uint32_t now) {
    tryIdx = i;
    attemptAt = now;
    st = State::Connecting;
    joined = nets[i].ssid;
    displayName = text::sanitizeUntrusted(joined, 32);
    WiFi.disconnect();
#if CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF
    linkdns::clear(WiFi.STA.netif());
#endif
    const auto& ip=nets[i].ip;
    auto parse=[](const std::string& v){ IPAddress a(uint32_t(0)); if(!v.empty())a.fromString(v.c_str());return a; };
    const IPAddress zero(uint32_t(0));

    const bool ok=ip.manual ? ip.valid() && WiFi.STA.config(parse(ip.address),parse(ip.gateway),parse(ip.mask),parse(ip.dns),parse(ip.dns2))
                            : WiFi.STA.config(zero,zero,zero,zero,zero);
    if(!ok){ Serial.println("[wifi] IP configuration failed"); attemptAt=now-kJoinTimeoutMs;return; }
    WiFi.begin(nets[i].ssid.c_str(), nets[i].password.empty() ? nullptr : nets[i].password.c_str());
    Serial.printf("[wifi] joining saved network %u of %u\n", unsigned(i + 1), unsigned(nets.size()));
}

}

void setEnergyPolicy(power::EnergyPolicy policy) {
    if (energy.batch() && !policy.batch()) {
        failedRounds = 0;
        if (waitingRound) { waitingRound = false; triedInRound = 0; }
    }
    energy = policy;
}

bool requiresAwake() {
    return transitionPending || scanning || (radioOn && (st != State::Connected || !managedSleep));
}

void setNetworks(const std::vector<Network>& n) {
    bool same = n.size() == nets.size();
    for (size_t i = 0; same && i < n.size(); ++i) same = n[i].ssid == nets[i].ssid && n[i].password == nets[i].password && nets[i].ip == n[i].ip;
    if (same) return;

    bool keep=false;
    for(const auto& old:nets) if(old.ssid==joined)
        for(const auto& x:n) if(x.ssid==joined && x.password==old.password && x.ip==old.ip)keep=true;
    nets = n;
    waitingRound = false;
    failedRounds = 0;
    triedInRound = 0;
    if (st == State::Connecting || st == State::NoNetwork) {
        WiFi.disconnect();
        st = State::NoNetwork;
        attemptAt = 0;
    }
    if (st == State::Connected) {
        if (!keep) {
            WiFi.disconnect();
            st = State::NoNetwork;
        }
    }
}

void setAllowed(bool on) {
    if (on == allowed) return;
    allowed = on;
    failedRounds = 0;
    if (!on) {
        if (!scanning) radio(false);
        st = State::Off;
        joined.clear();
    } else {
        if (!nets.empty() || !energy.batch()) radio(true);
        st = State::NoNetwork;
        triedInRound = 0;
        waitingRound = false;
        attemptAt = 0;
    }
}

void poll(uint32_t now) {
    if (!allowed) {
        if (!scanning) radio(false);
        return;
    }
    // Validate the live association every pass. Reuse that same IPv4
    // sample for the UI so DHCP changes and link state stay coherent.
    const bool associated = (st == State::Connecting || st == State::Connected) &&
                            WiFi.status() == WL_CONNECTED;
    const IPAddress ip = associated ? WiFi.localIP() : IPAddress(uint32_t(0));
    if (uint32_t(ip) && WiFi.SSID().c_str() == joined) {
        const bool changed = st != State::Connected || uint32_t(ip) != lastIp;
        if (changed) {
            dnsAddr[0] = uint32_t(WiFi.dnsIP(0));
            dnsAddr[1] = uint32_t(WiFi.dnsIP(1));
        }
        if (uint32_t(ip) != lastIp) {
            displayIp = ip.toString().c_str();
            lastIp = displayIp.empty() ? 0 : uint32_t(ip);
        }
        // Only signal strength may be cached between standby passes.
        const uint32_t interval = energy.maximum() ? 15000u : energy.rapid() ? 3000u : 5000u;
        if (!energy.batch() || changed || scanning || now - rssiAt >= interval) {
            lastRssi = int8_t(WiFi.RSSI());
            rssiAt = now;
        }
        // A pre-start setSleep may update only the cached setting.
        if (st != State::Connected || (!managedSleep && now - sleepAttemptAt >= kRecoveryMs)) {
            sleepAttemptAt = now;
            managedSleep = psConfirmed() || (WiFi.setSleep(true) && psConfirmed());
        }
        if (st != State::Connected) {
            st = State::Connected;
            failedRounds = 0;
            triedInRound = 0;
            Serial.printf("[wifi] connected, RSSI %d dBm\n", int(lastRssi));
        }
        return;
    }
    if (st == State::Connected) {
        Serial.println("[wifi] connection lost");
        st = State::NoNetwork;
        triedInRound = 0;
        attemptAt = 0;
    }
    if (nets.empty() && !scanning) radio(!energy.batch());
    if (nets.empty() || scanning) {
        if (st != State::NoNetwork) st = State::NoNetwork;
        return;
    }
    if (waitingRound) {
        const uint32_t retry = energy.wifiRetryMs(failedRounds);
        if (now - roundEndAt < retry) {
            if (energy.batch()) radio(false);
            return;
        }
        waitingRound = false;
        triedInRound = 0;
    }
    if (!radio(true)) return;
    if (st == State::Connecting && now - attemptAt < kJoinTimeoutMs) return;
    if (st == State::Connecting) ++triedInRound;
    if (triedInRound >= nets.size()) {
        WiFi.disconnect();
        st = State::NoNetwork;
        waitingRound = true;
        roundEndAt = now;
        if (energy.batch() && failedRounds < 4) ++failedRounds;
        if (energy.batch()) radio(false);
        Serial.println("[wifi] no saved network in reach; waiting before retry");
        return;
    }
    const size_t next = st == State::Connecting ? (tryIdx + 1) % nets.size() : triedInRound % nets.size();
    begin(next, now);
}

State state() { return st; }
const std::string& displaySsid() { return st == State::Connected || st == State::Connecting ? displayName : empty; }
const std::string& address() { return st == State::Connected ? displayIp : empty; }
int8_t rssi() { return st == State::Connected ? lastRssi : 0; }
esp_netif_obj* netif() { return radioOn ? reinterpret_cast<esp_netif_obj*>(WiFi.STA.netif()) : nullptr; }
bool dns(uint32_t out[2]) {
    out[0] = st == State::Connected ? dnsAddr[0] : 0;
    out[1] = st == State::Connected ? dnsAddr[1] : 0;
    return out[0] != 0;
}

bool cancelScan() {
    if (!scanning) return false;
    esp_wifi_scan_stop();
    WiFi.scanDelete();
    finishScan();
    return true;
}

bool startScan() {
    if (scanning) return true;
    if (!radio(true)) return false;
    if (st == State::Connecting) WiFi.disconnect();
    scanning = WiFi.scanNetworks(true  , false  ) == WIFI_SCAN_RUNNING;
    if (!scanning) finishScan();
    return scanning;
}

bool scanResult(std::vector<ScanResult>& out) {
    if (!scanning) return false;
    const int16_t n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return false;
    out.clear();
    for (int16_t i = 0; i < n; ++i) {
        ScanResult r;
        r.ssid = text::sanitizeUntrusted(WiFi.SSID(i).c_str(), 32);
        if (r.ssid.empty()) continue;
        r.rssi = int8_t(WiFi.RSSI(i));
        r.secure = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
        bool dup = false;
        for (auto& x : out)
            if (x.ssid == r.ssid) {
                dup = true;
                if (r.rssi > x.rssi) x.rssi = r.rssi;
            }
        if (!dup) out.push_back(r);
    }
    WiFi.scanDelete();
    std::sort(out.begin(), out.end(), [](const ScanResult& a, const ScanResult& b) { return a.rssi > b.rssi; });
    Serial.printf("[wifi] scan: %d networks\n", int(out.size()));

    finishScan();
    if (allowed) attemptAt = 0;
    return true;
}

}

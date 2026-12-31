#include "app/Mesh.h"
#include "power/PowerTransition.h"

#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <esp_random.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>

#include "config/BoardConfig.h"
#include "config/SettingsTransaction.h"
#include "config/UserConfig.h"
#include "hal/SharedSPIBus.h"
#include "protocol/ProtocolRuntime.h"
#include "radio/BoardRadio.h"
#include "radio/RadioSettings.h"
#include "reticulum/AnnounceManager.h"
#include "reticulum/IdentityManager.h"
#include "reticulum/LXMFManager.h"
#include "runtime/AnnounceScheduler.h"
#include "runtime/DeviceService.h"
#include "runtime/DiscoveryStartup.h"
#include "runtime/ServiceClient.h"
#include "runtime/ServiceRunner.h"
#include "runtime/ServiceWake.h"
#include <esp_timer.h>
#include "app/PowerManager.h"
#include "storage/FlashStore.h"
#include "storage/Hex.h"
#include "storage/MessageStore.h"
#include "storage/SDStore.h"
#include "app/DataLink.h"
#include "config/Timezones.h"
#include "hal/ClockConfidence.h"
#include "hal/GPSManager.h"
#include "power/GnssPolicy.h"
#include "power/LoRaRest.h"
#include "transport/LoRaInterface.h"
#include "transport/Ifac.h"
#include "transport/TCPClientInterface.h"
#include "util/AnnounceData.h"

bool jacceGnssPower(bool on);

namespace jacce::fw::mesh {
namespace {

BoardRadio radio(&SPI, LORA_CS, SPI_SCK, SPI_MOSI, SPI_MISO, LORA_RST, LORA_IRQ, LORA_BUSY, LORA_RXEN, LORA_HAS_TCXO,
                 LORA_DIO2_AS_RF_SWITCH);
FlashStore flash;
SDStore sdStore;
MessageStore messageStore;
LXMFManager lxmf;

EXT_RAM_BSS_ATTR ProtocolRuntime protocolRuntime;
ProtocolBackend* backend = &protocolRuntime;
LoRaInterface loraIface(&radio);
AnnounceManager* announceManager = nullptr;
UserConfig userConfig;
IdentityManager identities;
handheld::DeviceService deviceService(*backend, messageStore, userConfig, identities, flash, sdStore);
handheld::ServiceClient serviceClient(deviceService.mailbox());
handheld::ServiceRunner serviceRunner(deviceService);
handheld::AnnounceScheduler announceScheduler;

TCPClientInterface* hub = nullptr;
int hubId = -1;
std::atomic<bool> hubUp{false};
std::atomic<bool> hubSet{false};
std::atomic<net::Uplink> requestedUplink{net::Uplink::None};
// Only the protocol owner may retire TCP generations or change route weights.
net::Uplink appliedUplink = net::Uplink::None;
bool switchingUplink = false;
std::atomic<bool> addressChanged{false};
bool importRrc = false;

std::mutex netLock;
NetSettings pendingNet;
std::atomic<bool> netPending{false};
NetSettings current;
bool ifacOn[RS_HANDHELD_IFAC_SLOTS] = {};

static void readNetworkText(Preferences& p, const char* key, std::string& value) {
    value = p.getString(key, "").c_str();
}

NetSettings loadNet() {
    NetSettings ns;
    Preferences p;
    if (p.begin("jacce_lte", false)) {
        readNetworkText(p, "host", ns.hub_host);
        ns.hub_port = p.getUShort("port", 0);
        p.end();
    }
    if (p.begin("jacce_net", false)) {
        readNetworkText(p, "l_net", ns.lora_ifac_name);
        readNetworkText(p, "l_pass", ns.lora_ifac_pass);
        readNetworkText(p, "h_net", ns.hub_ifac_name);
        readNetworkText(p, "h_pass", ns.hub_ifac_pass);
        ns.gravity_lora = p.getInt("g_lora", 0);
        ns.gravity_wifi = p.getInt("g_wifi", 0);
        ns.gravity_lte = p.getInt("g_lte", 0);
        ns.stamps_enforced = p.getBool("stamps", false);
        ns.ratchets_enforced = p.getBool("ratchets", true);
        p.end();
    }
    return ns;
}

void storeNet(const NetSettings& ns) {
    Preferences p;
    if (p.begin("jacce_lte", false)) {
        p.putString("host", ns.hub_host.c_str());
        p.putUShort("port", ns.hub_port);
        p.end();
    }
    if (p.begin("jacce_net", false)) {
        p.putString("l_net", ns.lora_ifac_name.c_str());
        p.putString("l_pass", ns.lora_ifac_pass.c_str());
        p.putString("h_net", ns.hub_ifac_name.c_str());
        p.putString("h_pass", ns.hub_ifac_pass.c_str());
        p.putInt("g_lora", ns.gravity_lora);
        p.putInt("g_wifi", ns.gravity_wifi);
        p.putInt("g_lte", ns.gravity_lte);
        p.putBool("stamps", ns.stamps_enforced);
        p.putBool("ratchets", ns.ratchets_enforced);
        p.end();
    }
}

bool ifacMask(uint8_t id, const uint8_t* in, size_t n, uint8_t* out, size_t cap, size_t* outLen) {
    rs_handheld_rns_t* ctx = protocolRuntime.context();
    if (!ctx || id >= RS_HANDHELD_IFAC_SLOTS || !ifacOn[id]) {
        if (n > cap) return false;
        std::memcpy(out, in, n);
        *outLen = n;
        return true;
    }
    return rs_handheld_rns_ifac_mask(ctx, id, in, n, out, cap, outLen) == RS_HANDHELD_OK;
}
bool ifacUnmask(uint8_t id, const uint8_t* in, size_t n, uint8_t* out, size_t cap, size_t* outLen) {
    rs_handheld_rns_t* ctx = protocolRuntime.context();
    if (!ctx) {
        if (n > cap) return false;
        std::memcpy(out, in, n);
        *outLen = n;
        return true;
    }
    return rs_handheld_rns_ifac_unmask(ctx, id, in, n, out, cap, outLen) == RS_HANDHELD_OK;
}

void configureIfac(uint8_t id, const std::string& name, const std::string& pass, size_t tag) {
    rs_handheld_rns_t* ctx = protocolRuntime.context();
    if (!ctx || id >= RS_HANDHELD_IFAC_SLOTS) return;
    const auto st = rs_handheld_rns_ifac_configure(ctx, id, reinterpret_cast<const uint8_t*>(name.data()),
                                                   name.size(), reinterpret_cast<const uint8_t*>(pass.data()),
                                                   pass.size(), uint8_t(tag));
    uint8_t size = 0;
    ifacOn[id] = st == RS_HANDHELD_OK && rs_handheld_rns_ifac_size(ctx, id, &size) == RS_HANDHELD_OK && size > 0;
    if (st != RS_HANDHELD_OK) Serial.printf("[rns] IFAC on interface %u: configure failed (%d)\n", id, int(st));
}

void applyGravity(const NetSettings& ns) {
    auto* ctx = protocolRuntime.context();
    if (!ctx) return;
    const auto rc = rs_handheld_rns_set_interface_gravity(ctx, RustInterfacePump::LORA_IFACE_ID, ns.gravity_lora);
    const int32_t tcp = appliedUplink == net::Uplink::Wifi ? ns.gravity_wifi :
                        appliedUplink == net::Uplink::Lte ? ns.gravity_lte : 0;
    if (rc != RS_HANDHELD_OK || (hubId >= 0 &&
        rs_handheld_rns_set_interface_gravity(ctx, uint8_t(hubId), tcp) != RS_HANDHELD_OK))
        Serial.println("[rns] interface gravity unavailable");
}

void applyPolicy(const NetSettings& ns) {
    applyGravity(ns);
    rs_handheld_rns_t* ctx = protocolRuntime.context();
    if (!ctx) return;
    configureIfac(RustInterfacePump::LORA_IFACE_ID, ns.lora_ifac_name, ns.lora_ifac_pass, handheld::ifac::LoraTagBytes);
    if (hubId >= 0) configureIfac(uint8_t(hubId), ns.hub_ifac_name, ns.hub_ifac_pass, handheld::ifac::TcpTagBytes);
    rs_handheld_stamp_policy_t sp{};
    if (rs_handheld_rns_get_stamp_policy(ctx, &sp) == RS_HANDHELD_OK) {
        sp.stamps_enforced = ns.stamps_enforced ? 1 : 0;
        if (ns.stamps_enforced) sp.stamps_enabled = 1;
        rs_handheld_rns_set_stamp_policy(ctx, &sp);
    }
    rs_handheld_rns_set_enforce_ratchets(ctx, ns.ratchets_enforced ? 1 : 0);
    Serial.printf("[rns] network policy: IFAC LoRa %s, hub %s; stamps %senforced; ratchets %senforced\n",
                  ifacOn[0] ? "on" : "off", hubId >= 0 && ifacOn[hubId] ? "on" : "off",
                  ns.stamps_enforced ? "" : "not ", ns.ratchets_enforced ? "" : "not ");
}

bool applyHub(const NetSettings& ns) {
    hubSet = !ns.hub_host.empty() && ns.hub_port;
    if (!hub) {
        if (!hubSet) {
            Serial.println("[lte] no Reticulum hub set (Settings > Connections > Reticulum, or console: hub <host> <port>)");
            return true;
        }
        TCPClientInterface::setLinkUp([] { return appliedUplink != net::Uplink::None && !switchingUplink; });
        hub = new TCPClientInterface(ns.hub_host.c_str(), ns.hub_port, "Reticulum hub");
        hubId = protocolRuntime.pump().attachTcp(hub);
        const bool ok = hubId >= 0 && hub->start();
        Serial.printf("[lte] Reticulum TCP interface %s (connects over the active uplink)\n",
                      ok ? "ready" : "FAILED");
        return true;
    }
    if (std::strcmp(hub->host(), ns.hub_host.c_str()) == 0 && hub->port() == ns.hub_port) return true;
    if (!hub->canDestroy() || !hub->retarget(ns.hub_host.c_str(), ns.hub_port)) return false;
    protocolRuntime.pump().replaceTcp(size_t(hubId - RustInterfacePump::TCP_IFACE_BASE));
    hubUp = false;
    if (hub->valid()) hub->start();
    Serial.printf("[net] hub %s\n", hub->valid() ? "changed (applied live)" : "removed");
    return true;
}

void pollNetSettings() {
    if (!netPending) return;
    NetSettings want;
    {
        std::lock_guard<std::mutex> g(netLock);
        want = pendingNet;
    }
    if (!applyHub(want)) return;
    applyPolicy(want);
    std::lock_guard<std::mutex> g(netLock);
    current = want;
    if (pendingNet == want) netPending = false;
}

GPSManager gps;
jacce::power::GnssPolicy gnssPolicy;

std::atomic<uint16_t> gnssState{0x00FF};
std::atomic<bool> fallLocationWanted{false};
std::mutex fallFixLock;
jacce::motion::Fix fallFix;
std::atomic<bool> navWanted{false};
jacce::motion::Fix navFix;uint32_t navFixAt=0;
bool fallSampling=false,fallLocationWas=false;
uint32_t fallWindowStart=0,fallNext=0;

std::atomic<uint32_t> gnssHoldMs{0};
std::atomic<bool> gnssRelease{false};

std::atomic<uint8_t> gnssWhy{0};
std::atomic<uint32_t> gnssNextMin{0};
jacce::power::PowerTransition gnssRail;

const char* posixTz() {
    const auto& s = userConfig.settings();

    if (s.timezoneSet && s.timezoneIdx < TIMEZONE_COUNT) return TIMEZONE_TABLE[s.timezoneIdx].posixTZ;
    return "CET-1CEST,M3.5.0,M10.5.0/3";
}

// Keep normal operation distinct from all three locked profiles.
std::atomic<uint8_t> idleProfile{UINT8_MAX};
power::EnergyPolicy currentEnergy() {
    const auto value = idleProfile.load();
    return {power::profileFromStorage(value), value != UINT8_MAX};
}
std::atomic<bool> loraAllowed{true},gnssAllowed{true};
// Only the mesh task reads radio configuration. Export the cost of each
// padded link-packet length for BitchR without touching SPI while typing.
std::atomic<uint32_t> rrcCosts[27]{};
bool radioOnline = false;
bool started = false;
std::atomic<bool> announceRequested{false};

void refreshRadioCosts() {
    for (unsigned i = 0; i < 27; ++i)
        rrcCosts[i].store(uint32_t(loraIface.packetAirtimeMs(67 + 16 * (i + 1))), std::memory_order_relaxed);
}

void applyRadio(const UserSettings& s, const char* context) {
    if (!radioOnline) return;
    if (!s.loraEnabled) {
        radio.sleep();
        Serial.printf("[lora] %s: disabled by config\n", context);
        return;
    }
    // Only LoRaInterface::start may enable RX during boot.
    if (!radioSettingsMatch(radio, s)) writeRadioSettings(radio, s, false);
    radioOnline = radio.isRadioOnline();
    refreshRadioCosts();
    Serial.printf("[lora] %s: %lu Hz, SF%d, BW%lu, CR4/%d, %d dBm, preamble %ld\n", context,
                  (unsigned long)s.loraFrequency, s.loraSF, (unsigned long)s.loraBW, s.loraCR, s.loraTxPower,
                  radioPreamble(s));
}

String displayName() {
    const String& n = userConfig.settings().displayName;
    return n.length() ? n : String("jacceOS");
}

ProtocolBackend::AnnounceResult announceWithName() {
    if (deviceService.settingsApplyPending() || !backend->protocolReady() || !backend->isTransportActive() ||
        !(protocolRuntime.pump().loraOnline() || hubUp)) {
        Serial.println("[rns] announce skipped: protocol not ready, or neither LoRa nor the hub is up");
        return ProtocolBackend::AnnounceResult::Failed;
    }
    const rs::Bytes app = encodeAnnounceName(displayName(), backend->destinationHashHex().c_str());
    const auto r = backend->announce(app.data(), app.size());
    Serial.printf("[rns] announce %s (%u bytes app data)\n",
                  r == ProtocolBackend::AnnounceResult::Sent       ? "sent"
                  : r == ProtocolBackend::AnnounceResult::Deferred ? "queued"
                                                                    : "not sent",
                  unsigned(app.size()));
    return r;
}

void pollScheduledAnnounces() {
    using S = handheld::AnnounceScheduler;
    const auto ev = announceScheduler.poll(uint32_t(millis()), userConfig.settings().announceInterval,
                                           loraIface.isOnline() && loraIface.airtimeLimited(),
                                           [](S::Action, uint8_t) {
                                               const auto r = announceWithName();
                                               return r == ProtocolBackend::AnnounceResult::Sent ? S::Result::Sent
                                                      : r == ProtocolBackend::AnnounceResult::Deferred
                                                          ? S::Result::Deferred
                                                          : S::Result::Failed;
                                           });
    if (ev.action != S::Action::None)
        Serial.printf("[rns] %s announce: %s (attempt %u)\n", ev.action == S::Action::Startup ? "boot" : "periodic",
                      ev.result == S::Result::Sent       ? "sent"
                      : ev.result == S::Result::Deferred ? "queued"
                      : ev.result == S::Result::Skipped  ? "skipped, airtime busy"
                                                         : "not sent",
                      unsigned(ev.attempt));
}

std::mutex probeLock;
uint8_t probeDest[16];
// Multiple console requests coalesce to the latest destination. The service
// alone owns probeWaiting. Only a command needs the mutex protecting its bytes.
std::atomic<bool> probeAsked{false};
bool probeWaiting = false;
constexpr uint32_t kProbeTimeoutMs = 20000;

void pollProbe() {
    if (!probeWaiting && !probeAsked.load(std::memory_order_acquire)) return;
    static uint8_t dest[16];
    static uint32_t sentAt = 0;
    rs_handheld_rns_t* ctx = protocolRuntime.context();
    if (!ctx) return;
    const uint32_t now = millis();
    if (!probeWaiting) {
        {
            std::lock_guard<std::mutex> g(probeLock);
            std::memcpy(dest, probeDest, sizeof dest);
            probeAsked.store(false, std::memory_order_release);
        }
        uint8_t tag[16];
        esp_fill_random(tag, sizeof tag);
        rs_handheld_rns_drop_path(ctx, dest);
        const auto st = rs_handheld_rns_request_path(ctx, dest, tag, RustInterfacePump::LORA_IFACE_ID, now);
        if (st != RS_HANDHELD_OK && st != RS_HANDHELD_PENDING) {
            Serial.printf("[probe] path request refused: %d\n", int(st));
            return;
        }
        probeWaiting = true;
        sentAt = now;
        Serial.printf("[probe] path request on LoRa%s\n", st == RS_HANDHELD_PENDING ? " (stamp first)" : "");
        return;
    }
    int32_t has = 0;
    if (rs_handheld_rns_has_path(ctx, dest, now, &has) == RS_HANDHELD_OK && has) {
        rs_handheld_route_t route{};
        rs_handheld_rns_route(ctx, dest, now, &route);
        auto& pump = protocolRuntime.pump();
        const bool lora = route.interface_id == RustInterfacePump::LORA_IFACE_ID;
        Serial.printf("[probe] reply in %lu ms, %u hops, via %s", (unsigned long)(now - sentAt), unsigned(route.hops),
                      lora ? "LoRa" : "TCP");
        if (lora) Serial.printf(", rssi %d dBm snr %.1f dB", pump.lastLoraRssi(), double(pump.lastLoraSnr()));
        Serial.println();
        probeWaiting = false;
    } else if (now - sentAt > kProbeTimeoutMs) {
        Serial.printf("[probe] no reply in %lu s\n", (unsigned long)(kProbeTimeoutMs / 1000));
        probeWaiting = false;
    }
}

void networkPoll() {
    const int64_t pollStart = esp_timer_get_time();
    uint32_t protoUs = 0;
    bool protoRan = false;
    pollProbe();
    static bool bootRecorded = false;
    if (!bootRecorded && backend->pollRadioBeforeBlockingWork()) {
        bootRecorded = true;
        Preferences prefs;
        if (prefs.begin(BOARD_BOOT_NAMESPACE, false)) {
            prefs.putInt("bootc", 0);
            prefs.end();
        }
    }
    static uint32_t lastRns = 0;
    const uint32_t now = millis();

    static bool loraWas=loraIface.isOnline();
    const bool allowed=loraAllowed.load();
    if(allowed!=loraWas){
        loraWas=allowed;
        if(!allowed){loraIface.stop();radio.sleep();}
        else if (radioOnline && userConfig.settings().loraEnabled) {
            // Settings may have been committed while the radio was asleep.
            if (!radioSettingsMatch(radio, userConfig.settings())) {
                if (!radioNetworkMatches(radio, userConfig.settings())) {
                    radio.retireRx();
                    protocolRuntime.replaceLoRaNetwork();
                }
                applyRadio(userConfig.settings(), "resume");
            }
            if (radioOnline) loraIface.start();
        }
    }

    pollNetSettings();
    const auto wanted = requestedUplink.load();
    if (addressChanged.exchange(false) || switchingUplink || appliedUplink != wanted) {
        switchingUplink = true;
        hubUp = false;
        // stop() can defer until an in-flight connect task has exited. Keep
        // servicing the radio and retry, even if the preferred route changes back.
        const bool attached = hub && hubId >= 0;
        if (!attached || (hub->canDestroy() && hub->retarget(current.hub_host.c_str(), current.hub_port))) {
            if (attached) protocolRuntime.pump().replaceTcp(size_t(hubId - RustInterfacePump::TCP_IFACE_BASE));
            appliedUplink = wanted;
            applyGravity(current);
            switchingUplink = false;
            if (attached && hub->valid()) hub->start();
        }
    }

    if (now - lastRns >= 10 || radio.packetAvailable) {
        lastRns = now;
        const int64_t t0 = esp_timer_get_time();
        const auto energy = currentEnergy();
        protocolRuntime.setRrcRetryFloor(energy.rrcRetryFloorMs());
        backend->loop();
        protoUs = uint32_t(esp_timer_get_time() - t0);
        protoRan = true;
    }
    if (hub && !switchingUplink) {
        hub->loop();

        const bool up = hub->isConnected();
        if (up && !hubUp) {
            Serial.println("[net] hub connected: announcing");
            announceRequested = true;
        }
        hubUp = up;
    }
    const auto& us = userConfig.settings();
    // posixTz returns a static table entry or a string literal.
    static const char* appliedGpsTZ = nullptr;
    {
        const uint32_t now = millis();
        if (const uint32_t hold = gnssHoldMs.exchange(0)) gnssPolicy.hold(now, hold);
        jacce::power::GnssInputs in;
        in.time_enabled = us.gpsTimeEnabled;
        in.conserve = currentEnergy().standby;
        const bool fallWanted=fallLocationWanted.load();
        if(fallWanted&&!fallLocationWas){fallNext=now;fallSampling=false;}
        if(!fallWanted&&fallLocationWas){fallSampling=false;std::lock_guard<std::mutex> g(fallFixLock);fallFix={};}
        fallLocationWas=fallWanted;
        if(fallWanted&&!fallSampling&&int32_t(now-fallNext)>=0){fallSampling=true;fallWindowStart=now;}
        if(fallSampling&&now-fallWindowStart>=90000){fallSampling=false;fallNext=now+10*60000;}
        in.location_enabled = us.gpsLocationEnabled || fallSampling || navWanted.load();
        in.network_syncs = handheld::ClockConfidence::networkSyncCount();
        in.clock_synced = handheld::ClockConfidence::synchronized();
        in.gnss_syncs = gps.timeSyncCount();
        if (gnssRelease.exchange(false)) gnssPolicy.release(in, now);
        const bool want = gnssPolicy.step(in, now, gnssAllowed.load());
        if (gnssRail.due(want, now)) {
            gps.setPowerControl(jacceGnssPower);
            if (want) {
                appliedGpsTZ = posixTz();
                gps.setPosixTZ(appliedGpsTZ);
                gps.setTimeEnabled(us.gpsTimeEnabled);
                gps.setLocationEnabled(in.location_enabled);
                gps.begin();
                gnssRail.record(true, gps.isRunning(), now);
            } else {
                // Retry a failed rail write even after the UART has closed.
                gnssRail.record(false, gps.stop(), now);
            }
        }
        if (gps.isRunning()) {
            gps.setTimeEnabled(in.time_enabled);
            gps.setLocationEnabled(in.location_enabled);
        }
        gnssWhy.store(uint8_t(gnssPolicy.why()));
        gnssNextMin.store(gnssPolicy.msUntilNextWindow(now) / 60000);
    }
    bool fullGpsSlice = false;
    if (gps.isRunning()) {
        const char* tz = posixTz();
        if (appliedGpsTZ != tz) {
            gps.setPosixTZ(tz);
            appliedGpsTZ = tz;
        }
        fullGpsSlice = gps.loop();
        if((fallLocationWanted.load()||navWanted.load())&&gps.hasLocationFix()&&gps.fixAgeMs()<2000&&gps.fixQuality()>0){
            jacce::motion::Fix f{gps.latitude(),gps.longitude(),handheld::ClockConfidence::synchronized()?int64_t(time(nullptr))-gps.fixAgeMs()/1000:0,true};
            if(jacce::motion::validFix(f)){std::lock_guard<std::mutex> g(fallFixLock);if(fallLocationWanted.load())fallFix=f;if(navWanted.load()){navFix=f;navFixAt=millis();}}
            if(fallSampling){fallSampling=false;fallNext=millis()+10*60000;}
        }
    }

    jacce::fw::pm::hold(jacce::fw::pm::Hold::Gnss, gps.isRunning());
    {
        const bool probing = probeWaiting || probeAsked.load(std::memory_order_acquire);
        const uint16_t why = uint16_t(
            (gps.isRunning() ? 1 : 0) | (loraIface.busy() ? 2 : 0) | (appliedUplink != net::Uplink::None ? 4 : 0) |
            (announceRequested ? 8 : 0) | (probing ? 16 : 0) |
            (protocolRuntime.stampBusy() ? 32 : 0) |
            (protocolRuntime.pump().pathRequestStampBusy() ? 512 : 0) |
            (protocolRuntime.incomingPending() ? 64 : 0) | (messageStore.writeQueue().drainCount() > 0 ? 128 : 0) |
            (!protocolRuntime.voiceDrained() ? 256 : 0));
        // The radio IRQ and mailbox wake the service before this timeout.
        const auto policy = currentEnergy();
        // The slow path is only for a settled, disconnected mesh. A
        // change of transport, settings or input notifies the service.
        const bool offline = !why && policy.standby && !allowed && !loraIface.isOnline() &&
            !hubUp.load() && !switchingUplink && wanted == net::Uplink::None &&
            !netPending.load() && !deviceService.settingsApplyPending() &&
            gnssRail.confirmedOff() && !fallLocationWanted.load() && !navWanted.load();
        uint32_t wait = policy.serviceWaitMs(why, offline);
        // Only skip alternate background passes once the owner has seen
        // three idle cycles. All standby profiles wake on commands and IRQ.
        static uint8_t quietPasses = 0;
        const auto& st = deviceService.ownerStatus();
        if (offline && !gnssAllowed.load() &&
            st.state == handheld::ServiceState::Running && st.ready &&
            !st.links && !st.resources && !st.queued && !st.scanRunning &&
            !st.maintenancePending && !st.maintenanceFailedPending &&
            !st.propagation.busy && protocolRuntime.rrcAllowsOfflineWait(2000) &&
            !st.lora && !st.wifi && !st.ap && !st.tcpUp) {
            if (quietPasses < 3) ++quietPasses;
            if (quietPasses == 3) wait = 2000;
        } else quietPasses = 0;
        if (why & 1) {
            const bool alone = why == 1 && policy.standby && !fallLocationWanted.load() &&
                !navWanted.load() && !switchingUplink && !netPending.load() &&
                !deviceService.settingsApplyPending();
            wait = gnssPolicy.serviceMs(wait, alone, gps.baudDetected() ? gps.baudRate() : 0, fullGpsSlice);
        }
        handheld::serviceQuietMs(wait, why);
    }
    {
        const bool talking = gps.isRunning() && gps.baudDetected();
        const int sats = !talking ? -1 : gps.satellites() > 99 ? 99 : gps.satellites() < 0 ? 0 : gps.satellites();
        gnssState.store(uint16_t(uint8_t(int8_t(sats))) | (talking && gps.fixQuality() > 0 ? 0x100 : 0) |
                        (gnssRail.confirmedOff() ? 0 : 0x200));
    }
    if (backend->pollRadioBeforeBlockingWork()) pollScheduledAnnounces();
    if (announceRequested.load() && backend->pollRadioBeforeBlockingWork() &&
        announceRequested.exchange(false)) {
        announceWithName();
    }
    if (announceManager && backend->pollRadioBeforeBlockingWork()) announceManager->loop();

    static uint32_t lastBeat = 0;
    // No serial session in battery standby. Defer the heap and stack
    // walks until resume, retaining the task's historical low watermark.
    if (millis() - lastBeat >= 60000 && !currentEnergy().standby) {
        lastBeat = millis();
        // This runs on the service owner. Scan its stack at the only
        // consumer of the watermark, not on every status publication.
        auto& st = deviceService.ownerStatus();
        st.stackFree = uxTaskGetStackHighWaterMark(nullptr);
        Serial.printf("[rns] heap %lu psram %lu stack %lu paths %u links %u queued %d lora %s\n",
                      (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getFreePsram(),
                      (unsigned long)st.stackFree, unsigned(backend->pathCount()), unsigned(backend->linkCount()),
                      backend->lxmfQueuedCount(), loraIface.isOnline() ? "online" : "offline");
    }
    handheld::servicePaceNet(uint32_t(esp_timer_get_time() - pollStart), protoUs, protoRan);
}

void installHooks() {
    deviceService.deferFlashStats = [] { return currentEnergy().standby; };
    deviceService.pollNetwork = networkPoll;
    deviceService.networkStatus = [](handheld::Status& s) {
        power::sampleLoRa(radio, loraIface);
        s.radio = radioOnline && radio.isRadioOnline();
        s.lora = loraIface.isOnline();
        s.frequency = radio.getFrequency();
        s.bandwidth = radio.getSignalBandwidth();
        s.sf = radio.getSpreadingFactor();
        s.txPower = radio.getTxPower();
    };
    deviceService.applyRadio = [](const UserSettings& s, bool accepting) {
        const auto result = applyLiveRadioSettings(radio, loraIface, s, accepting, [] {
            protocolRuntime.replaceLoRaNetwork();
        });
        if (result == RadioApply::Applied || result == RadioApply::RebootRequired) refreshRadioCosts();
        return result;
    };
    deviceService.applyPeripherals = [](const UserSettings&) {
        const auto data = encodeAnnounceName(displayName(), backend->destinationHashHex().c_str());
        protocolRuntime.seedAnnounceAppData(data.data(), data.size());
    };
    deviceService.homeReady = [] {
        announceScheduler.begin(uint32_t(millis()), handheld::AnnounceScheduler::Startup::DelayedThree);
    };
    deviceService.closeAdmissions = [] {
        announceScheduler.stop();
        protocolRuntime.beginMaintenance(loraIface);
    };
    deviceService.pollSettlements = [] { protocolRuntime.pollMaintenance(); };
    deviceService.settlementFailed = [] { return protocolRuntime.maintenanceFailed(); };
    deviceService.quiescent = [] { return protocolRuntime.maintenanceDrained(); };
}

}

bool begin(void (*historyWake)()) {
    const uint32_t beginAt = millis();
    power::LoRaBoot<BoardRadio, LoRaInterface> boot{radio, loraIface};
    initializeSharedSPIBus();
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();
    SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);
    pinMode(LORA_CS, OUTPUT);
    digitalWrite(LORA_CS, HIGH);
    pinMode(SD_CS, OUTPUT);
    digitalWrite(SD_CS, HIGH);
    pinMode(EPD_CS, OUTPUT);
    digitalWrite(EPD_CS, HIGH);

    const bool flashOk = flash.begin();
    if (flashOk) userConfig.load(flash);
    Serial.printf("[mesh] flash %s\n", flashOk ? "mounted" : "FAILED (defaults)");
    setenv("TZ", posixTz(), 1);
    tzset();

    if (flash.resetState() == FlashStore::ResetState::Clear && radio.begin(userConfig.settings().loraFrequency)) {
        radioOnline = true;
        // Keep the chip quiescent through storage recovery, including
        // recovery failures. Configure only the final committed settings.
        radio.sleep();
    } else {
        Serial.println("[lora] SX1262 unavailable");
    }

    digitalWrite(LORA_CS, HIGH);
    if (sdStore.begin(&SPI, SD_CS)) {
        if (flash.resetState() == FlashStore::ResetState::Clear)
            Serial.printf("[sd] %s\n", sdStore.formatForRsDeck() ? "card ready (/jacce)" : "card setup failed");
    } else {
        Serial.println("[sd] no card");
    }
    if (!flashOk) return false;

    if (!identities.begin(&flash, &sdStore)) {
        Serial.println("[mesh] identity recovery required; keys preserved, mesh not started");
        return false;
    }
    if (identities.activeIndex() >= 0 || userConfig.settingsPending()) {
        if (!SettingsTransaction::recover(userConfig, identities, sdStore, flash).complete()) {
            Serial.println("[mesh] settings recovery pending; mesh not started");
            return false;
        }
    }
    const auto msgs = messageStore.beginForBoot(&flash, &sdStore, userConfig.settings().sdStorageEnabled);
    if (msgs == MessageStore::BootResult::Failed) {
        Serial.println("[mesh] message store failed; mesh not started");
        return false;
    }

    if (!protocolRuntime.begin(&flash, &sdStore, &identities, &messageStore, nullptr, RS_HANDHELD_PROFILE_SMALL,
                               MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)) {
        Serial.println("[mesh] protocol runtime failed; data preserved");
        return false;
    }
    if (!SettingsTransaction::recoverAtBoot(userConfig, identities, sdStore, flash, [] { delay(20); }).complete()) {
        Serial.println("[mesh] settings recovery required; no interface started");
        return false;
    }
    // Import pre-resume USB settings only once. An existing record, even
    // an explicit disconnect or another identity's record, takes precedence.
    importRrc = !flash.exists("/transport/rrc_resume.bin");

    { Preferences p;
      if (p.begin("jacce_ui", true)) {
          loraAllowed=p.getBool("lora_power",true);gnssAllowed=p.getBool("gnss_on",true);
          loraIface.setTxAllowed(loraAllowed.load()&&p.getBool("loratx", true) && !p.getBool("silence", false));
          p.end();
      }
    }
    applyRadio(userConfig.settings(), "committed");
    protocolRuntime.pump().attachLoRa(&loraIface);
    if (radioOnline && userConfig.settings().loraEnabled && loraAllowed.load()) loraIface.start();
    else if(radioOnline)radio.sleep();
    power::sampleLoRa(radio, loraIface);
    current = loadNet();
    applyHub(current);
    applyPolicy(current);
    handheld::ifac::hooks.mask = ifacMask;
    handheld::ifac::hooks.unmask = ifacUnmask;
    Serial.printf("[rns] transport up, lxmf.delivery %s\n", protocolRuntime.destinationHashHex().c_str());

    lxmf.beginStoreOnly(&messageStore);
    if (!handheld::prepareDiscovery(protocolRuntime, sdStore, flash, displayName(), announceManager)) {
        Serial.println("[mesh] discovery memory unavailable");
        return false;
    }
    messageStore.releaseStartupSeeds();

    if (!deviceService.begin(announceManager) || !serviceClient.initialize(userConfig)) {
        Serial.println("[mesh] service memory unavailable");
        return false;
    }
    radio.setYieldCallback([] { yield(); });
    installHooks();
    deviceService.mailbox().setHistoryWake(historyWake);
    boot.released = true;
    serviceRunner.start();
    serviceClient.action(handheld::Operation::HomeReady);
    started = true;
    Serial.printf("[mesh] up in %lu ms: radio %s, sd %s, %u KB PSRAM free\n", (unsigned long)(millis() - beginAt),
                  radioOnline ? "online" : "OFFLINE", sdStore.isReady() ? "yes" : "no",
                  unsigned(ESP.getFreePsram() / 1024));
    return true;
}

void loop() {
    if (!started) return;
    serviceRunner.cooperativeTick();
    serviceClient.poll();
}

bool running() { return started; }

NetSettings netSettings() {
    std::lock_guard<std::mutex> g(netLock);
    return netPending ? pendingNet : started ? current : loadNet();
}

bool networkSaved() {
    // The owner applies an already-persisted change asynchronously. Compare
    // against the requested values, even while the old hub is detaching.
    if (!started) return false;
    if (serviceClient.settingsPending() || loadNet()!=netSettings()) return false;
    // Both snapshots belong to the UI client. Never access the storage
    // owner's FlashStore from this thread. Refuse an uncommitted RF edit,
    // including settings only exposed through USB configuration.
    const auto& a=serviceClient.config.settings();
    const auto& b=serviceClient.committed().settings();
    return a.radioRegion==b.radioRegion && a.loraFrequency==b.loraFrequency &&
        a.loraSF==b.loraSF && a.loraBW==b.loraBW && a.loraCR==b.loraCR &&
        a.loraTxPower==b.loraTxPower && a.loraPreamble==b.loraPreamble &&
        a.loraEnabled==b.loraEnabled && a.announceInterval==b.announceInterval &&
        a.propagation.enabled==b.propagation.enabled;
}

void setNetSettings(const NetSettings& ns) {
    storeNet(ns);
    {
        std::lock_guard<std::mutex> g(netLock);
        pendingNet = ns;
        netPending = true;
    }
    handheld::serviceWake();
}

const char* posixTimezone() { return posixTz(); }
void setEnergyPolicy(power::EnergyPolicy policy) {
    const uint8_t next = policy.standby ? uint8_t(policy.profile) : UINT8_MAX;
    if (idleProfile.load() == next) return;
    idleProfile.store(next);
    handheld::serviceWake();
}
void setRadioAvailability(bool lora, bool gnss) {
    const bool changed = loraAllowed.exchange(lora) != lora;
    if (gnssAllowed.exchange(gnss) != gnss || changed) handheld::serviceWake();
}
uint32_t rrcCostMs(unsigned envelope) {
    return envelope/16<27?rrcCosts[envelope/16].load(std::memory_order_relaxed):0;
}
uint32_t transmittedMs() { return loraIface.transmittedMs(); }
void setLoraTxAllowed(bool allowed) { loraIface.setTxAllowed(allowed); }
bool hubConfigured() { return hubSet; }
bool needsRrcImport() { return importRrc; }
void setUplink(net::Uplink uplink, bool newAddress) {
    if (!newAddress && requestedUplink.load() == uplink) return;
    requestedUplink = uplink;
    if (newAddress) addressChanged = true;
    handheld::serviceWake();
}
bool hubConnected() { return hubUp; }
void fallLocation(bool enabled) {
    if (fallLocationWanted.load() == enabled) return;
    fallLocationWanted.store(enabled);
    handheld::serviceWake();
}
jacce::motion::Fix lastFallFix(){std::lock_guard<std::mutex> g(fallFixLock);return fallLocationWanted.load()?fallFix:jacce::motion::Fix{};}
void navigationLocation(bool enabled) {
    if (navWanted.exchange(enabled) == enabled) return;
    if (!enabled) {
        std::lock_guard<std::mutex> g(fallFixLock);
        navFix = {};
        navFixAt = 0;
    }
    handheld::serviceWake();
}
jacce::motion::Fix navigationFix(){std::lock_guard<std::mutex> g(fallFixLock);return navWanted.load()&&gnssAllowed.load()&&millis()-navFixAt<5000?navFix:jacce::motion::Fix{};}
Gnss gnss() {
    const uint16_t v = gnssState.load();
    return {int8_t(uint8_t(v & 0xFF)), (v & 0x100) != 0, (v & 0x200) != 0};
}

handheld::ServiceClient& client() { return serviceClient; }

bool command(const char* line) {
    if (!started) return false;
    if (std::strncmp(line, "probe ", 6) == 0) {
        uint8_t d[16];
        if (std::strlen(line + 6) != 32 || !handheld::storage::decodeHex(line + 6, 32, d, sizeof d)) {
            Serial.println("[probe] usage: probe <32-hex destination>");
            return true;
        }
        {
            std::lock_guard<std::mutex> g(probeLock);
            std::memcpy(probeDest, d, sizeof d);
            probeAsked.store(true, std::memory_order_release);
        }
        handheld::serviceWake();
        return true;
    }
    if (std::strcmp(line, "mesh") == 0) {
        const auto& s = serviceClient.status();
        Serial.printf("[mesh] ready %d transport %d lora %d paths %lu links %lu queued %ld unread %ld dest %s\n",
                      s.ready, s.transport, s.lora, (unsigned long)s.paths, (unsigned long)s.links, (long)s.queued,
                      (long)s.unread, serviceClient.protocol.destinationHashHex().c_str());
        return true;
    }
    if (std::strcmp(line, "hub") == 0) {
        const NetSettings ns = netSettings();
        Serial.printf("[net] hub %s, TCP %s; access code (IFAC) hub %s, LoRa %s\n", hubSet ? "set" : "(none)",
                      hubUp ? "connected" : "not connected",
                      ns.hub_ifac_name.empty() && ns.hub_ifac_pass.empty() ? "off" : "stored",
                      ns.lora_ifac_name.empty() && ns.lora_ifac_pass.empty() ? "off" : "stored");
        return true;
    }

    if (std::strcmp(line, "gps off") == 0) {
        gnssRelease.store(true);
        handheld::serviceWake();
        Serial.println("[gps] window ended from the console");
        return true;
    }
    if (std::strcmp(line, "gps on") == 0) {
        gnssHoldMs.store(15u * 60000u);
        handheld::serviceWake();
        Serial.println("[gps] held on for 15 min");
        return true;
    }
    if (std::strcmp(line, "gps ubx") == 0) {
        if (!gps.isRunning()) gnssHoldMs.store(5u * 60000u);
        gps.requestUbxTime();
        handheld::serviceWake();
        Serial.println("[gps] UBX-NAV-TIMEUTC polled; `gps` shows the answer");
        return true;
    }
    if (std::strcmp(line, "gps") == 0) {
        Serial.printf("[gps] power: %s, next window in %lu min\n",
                      jacce::power::GnssPolicy::name(jacce::power::GnssPolicy::Why(gnssWhy.load())),
                      (unsigned long)gnssNextMin.load());
        const auto& u = gps.ubxLast();
        Serial.printf("[gps] UBX time answers %lu, last flags 0x%02x (TOW %d, WKN %d, UTC %d), accuracy %lu ns, trusted %d\n",
                      (unsigned long)gps.ubxAnswers(), unsigned(u.flags), u.flags & 1, (u.flags >> 1) & 1,
                      (u.flags >> 2) & 1, (unsigned long)u.accuracyNs, u.trusted());

        Serial.printf("[gps] running %d, baud %lu (detected %d), chars %lu, sentences %lu, sats %d, fix quality %u, "
                      "time fix %d, location fix %d, time syncs %lu\n",
                      gps.isRunning(), (unsigned long)gps.baudRate(), gps.baudDetected(),
                      (unsigned long)gps.charsProcessed(), (unsigned long)gps.sentencesParsed(), gps.satellites(),
                      unsigned(gps.fixQuality()), gps.hasTimeFix(), gps.hasLocationFix(),
                      (unsigned long)gps.timeSyncCount());
        return true;
    }
    if (std::strcmp(line, "announce") == 0) {
        announceRequested = true;
        handheld::serviceWake();
        return true;
    }

    if (std::strcmp(line, "prop") == 0) {
        const auto& p = serviceClient.status().propagation;
        char hex[33];
        handheld::storage::encodeHex(p.node, 16, hex);
        Serial.printf("[prop] sync %s%s, node %s, received %u\n", handheld::propagation::syncLabel(p.status),
                      p.busy ? " (busy)" : "", hex, unsigned(p.received));
        serviceClient.requestPropagationNodes(
            [](const handheld::Result& r, const handheld::propagation::NodeView* v, size_t n) {
                Serial.printf("[prop] %u candidates (outcome %d)\n", unsigned(n), int(r.outcome));
                for (size_t i = 0; i < n; ++i) {
                    char h[33];
                    handheld::storage::encodeHex(v[i].address, 16, h);
                    Serial.printf("[prop]   %s \"%.31s\" interface %u hops %u cost %u%s%s\n", h, v[i].name,
                                  unsigned(v[i].interface), unsigned(v[i].hops), unsigned(v[i].cost),
                                  v[i].usable ? " usable" : " NOT usable", v[i].active ? " active" : "");
                }
            });
        return true;
    }
    if (std::strcmp(line, "nodes") == 0) {
        const auto& nodes = serviceClient.nodes.nodes();
        Serial.printf("[mesh] %u nodes\n", unsigned(nodes.size()));
        for (const auto& n : nodes)
            Serial.printf("[mesh]   %s \"%s\" rssi %d snr %.1f hops %u seen %lus ago\n", n.hash.toHex().c_str(),
                          n.name.c_str(), n.rssi, n.snr, unsigned(n.hops),
                          (unsigned long)((millis() - n.lastSeen) / 1000));
        return true;
    }
    if (std::strncmp(line, "send ", 5) == 0) {
        const char* p = line + 5;
        const char* sp = std::strchr(p, ' ');
        if (!sp || sp - p != 32) {
            Serial.println("[mesh] usage: send <32-hex destination> <text>");
            return true;
        }
        const std::string dest(p, sp - p);
        serviceClient.action(handheld::Operation::Send, dest, std::string(sp + 1), 0,
                             [](const handheld::Result& r) {
                                 Serial.printf("[mesh] send: outcome %d\n", int(r.outcome));
                             });
        Serial.println("[mesh] send submitted");
        return true;
    }
    return false;
}

}

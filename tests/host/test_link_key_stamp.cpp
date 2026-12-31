#include "check.h"
#include "protocol/LinkKeyStamp.h"
#include "protocol/RustLinkManager.h"
#include "protocol/RustLinkTiming.h"
#include "protocol/RustWire.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace handheld::linkstamp;

namespace {
std::string hex(const uint8_t* b, size_t n) {
    std::string s; char t[3];
    for (size_t i = 0; i < n; ++i) { std::snprintf(t, sizeof t, "%02x", b[i]); s += t; }
    return s;
}
void unhex(const char* s, uint8_t* out) { for (int i = 0; i < 32; ++i) out[i] = uint8_t(std::strtoul(std::string(s + 2 * i, 2).c_str(), nullptr, 16)); }
// X25519(key, 9) the slow way: the point the search starts from.
std::string publicOf(const uint8_t* key) {
    const Step base = toStep(basePoint());
    Point p = identity();
    uint8_t k[32]; std::memcpy(k, key, 32); k[0] &= 0xF8; k[31] = uint8_t((k[31] & 0x7F) | 0x40);
    for (int bit = 254; bit >= 0; --bit) {
        p = addStep(p, toStep(p));
        if ((k[bit / 8] >> (bit % 8)) & 1) p = addStep(p, base);
    }
    uint8_t u[32]; feToBytes(feMul(feAdd(p.z, p.y), feInvert(feSub(p.z, p.y))), u);
    return hex(u, 32);
}
}  // namespace

TEST(x25519_vectors) {
    uint8_t k[32];
    unhex("77076d0a7318a57d3c16c17251b26645" "df4c2f92ebc0992ac177fba51db92c2a", k);
    CHECK_EQ(publicOf(k), std::string("f8a9535a2d2ff605e8e144d54f4ef5c6" "2313a2055dbb21fddd3fd9c299eb015d"));
    unhex("5dab087e624a8a4b79e17f8b83800ee6" "6f3bb1292618b6fd1c2f8b27ff88e0eb", k);
    CHECK_EQ(publicOf(k), std::string("de9edb7d7b7dc1b4d35b61c2ece43537" "3f8343c85b78674dadfc7e146f882b4f"));
}

TEST(found_keys_are_pairs_and_stamped) {
    std::mt19937 rng(40);
    uint64_t tries = 0;
    double seconds = 0;
    const int rounds = 12;
    for (int n = 0; n < rounds; ++n) {
        uint8_t dest[16], ed[32], key[32];
        for (auto& b : dest) b = uint8_t(rng());
        for (auto& b : ed) b = uint8_t(rng());
        for (auto& b : key) b = uint8_t(rng());
        Search s;
        s.begin(dest, ed, key);
        const auto t0 = std::chrono::steady_clock::now();
        while (!s.step() && s.tries() < 200000) {}
        seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        tries += s.tries();
        CHECK(s.found());
        CHECK_EQ(publicOf(s.privateKey()), hex(s.publicKey(), 32));
        CHECK((s.privateKey()[0] & 7) == 0 && (s.privateKey()[31] & 0xC0) == 0x40);
        uint8_t in[80], digest[32];
        std::memcpy(in, dest, 16); std::memcpy(in + 16, ed, 32); std::memcpy(in + 48, s.publicKey(), 32);
        CHECK(sha256Top80(in, digest) < Search::kTarget);
    }
    std::printf("%.0f tries on average, %.1f us each\n", double(tries) / rounds, seconds * 1e6 / double(tries));
}

// Exercise the production setup and retirement paths with a clock, a
// transport and a core which can independently refuse a request.
namespace {
uint32_t clockMs;
uint32_t millis() { return clockMs++; }
struct { void println(const char*) {} } Serial;
struct {
    uint8_t sent = 0;
    int registered = 0, unregistered = 0;
    bool mismatch = false, accept = true;
} driver;
void secureZero(uint8_t* p, size_t n) { std::memset(p, 0, n); }
}

namespace RustEntropy {
void fill(uint8_t* p, size_t n) { std::memset(p, 42, n); }
}
struct RustInterfacePump {
    uint32_t generation = 1;
    bool available = true;
    uint32_t interfaceGeneration(uint8_t) { return generation; }
    uint32_t interfaceTxWaitMs(uint8_t, unsigned) { return 0; }
    uint32_t interfaceBitrate(uint8_t) { return 3125; }
    bool pollRadioBeforeBlockingWork() { return available; }
};
struct RustResourceEngine { bool activeTransfers() const { return false; } };
struct RustLxmfEngine {
    RustLxmfEngine& incoming() { return *this; }
    void dropLink(uint8_t, uint32_t) {}
    void onLinkSetupFailure(const uint8_t*, const rs_handheld_route_t&) {}
};
rs_handheld_status_t rs_handheld_rns_link_request_build(const uint8_t* key, const uint8_t* seed, uint8_t, uint32_t,
                                                       uint8_t* out, size_t cap, size_t* length) {
    if (cap < 64) return RS_HANDHELD_ERR_INVALID_ARG;
    unhex(publicOf(key).c_str(), out);
    if (driver.mismatch) out[0] ^= 1;
    std::memcpy(out + 32, seed, 32);
    *length = 64;
    return RS_HANDHELD_OK;
}
rs_handheld_status_t rs_handheld_rns_link_id(const uint8_t* dest, const uint8_t*, size_t, uint8_t* out) {
    std::memcpy(out, dest, 16);
    return RS_HANDHELD_OK;
}
rs_handheld_status_t rs_handheld_rns_link_register(rs_handheld_rns_t*, const uint8_t*) {
    if (!driver.accept) return RS_HANDHELD_ERR_INVALID_ARG;
    ++driver.registered;
    return RS_HANDHELD_OK;
}
rs_handheld_status_t rs_handheld_rns_link_unregister(rs_handheld_rns_t*, const uint8_t*) {
    ++driver.unregistered;
    return RS_HANDHELD_OK;
}
void RustLinkManager::failRequest(RequestError) { CHECK(false); }
void RustLinkManager::loop() { pollStamps(); }
bool RustLinkManager::frameToDest(uint8_t iface, const uint8_t* dest, uint8_t, const uint8_t*, uint8_t type,
                                  uint8_t, uint8_t, const uint8_t* payload, size_t length, uint8_t*) {
    CHECK_EQ(int(type), int(RustWire::PT_LINKREQUEST));
    if (length != 64) return false;
    uint8_t material[80];
    std::memcpy(material, dest, 16);
    std::memcpy(material + 16, payload + 32, 32);
    std::memcpy(material + 48, payload, 32);
    CHECK(sha256Top80(material) < Search::kTarget);
    driver.sent |= uint8_t(1u << iface);
    return true;
}
#include "link_lifecycle.inc"
#include "link_setup.inc"

namespace {
struct LinkRig {
    RustInterfacePump pump;
    RustLinkManager links;
    uint8_t peer[16] = {1}, key[64]{};
    rs_handheld_route_t route{};
    LinkRig() {
        driver = {};
        clockMs = UINT32_MAX - 100;
        RustLinkManager::Deps deps;
        deps.pump = &pump;
        links.begin(deps);
        route.kind = RS_HANDHELD_ROUTE_DIRECT;
        route.hops = 1;
    }
    void request(uint8_t iface) {
        route.interface_id = iface;
        CHECK(!links.ensureLink(peer, key, route));
        CHECK(links.stampBusy());
        links.loop();
    }
    void finish() {
        for (int i = 0; i < 10000 && links.stampBusy(); ++i) links.loop();
        CHECK(!links.stampBusy());
    }
};
}

TEST(stamp_retune_cancels_the_old_job_and_preserves_a_tcp_request) {
    LinkRig r;
    r.request(0);
    r.links.closeInterface(0);
    CHECK(!r.links.stampBusy());
    CHECK_EQ(driver.unregistered, 0);
    r.request(1);
    r.links.closeInterface(0);
    r.pump.available = false;
    clockMs += 20000;
    CHECK(!r.links.ensureLink(r.peer, r.key, r.route));
    CHECK(r.links.stampBusy());
    CHECK_EQ(driver.registered, 0);
    r.pump.available = true;
    r.finish();
    CHECK_EQ(driver.registered, 1);
    CHECK_EQ(int(driver.sent), 2);
    r.links.closeInterface(1);
    CHECK_EQ(driver.unregistered, 1);
}

TEST(stamp_rejects_replaced_interface_mismatched_key_and_failed_registration) {
    for (unsigned scenario = 0; scenario < 3; ++scenario) {
        LinkRig r;
        r.request(0);
        if (scenario == 0) ++r.pump.generation;
        if (scenario == 1) driver.mismatch = true;
        if (scenario == 2) driver.accept = false;
        r.finish();
        CHECK(!r.links.linkEstablishing(r.peer));
        CHECK_EQ(driver.registered, 0);
        CHECK_EQ(driver.unregistered, 0);
        CHECK_EQ(int(driver.sent), 0);
    }
}

int main() { return jacce_test::runAll(); }

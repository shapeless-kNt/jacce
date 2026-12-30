"""Exercise production MAX poll paths with a counting mutex and virtual time."""
from pathlib import Path
import subprocess
import tempfile


src = Path(__file__).resolve().parents[1] / "src"
app = src / "boards/tdeckmax/app"
mesh = (app / "Mesh.cpp").read_text()
ble = (app / "BluetoothChat.cpp").read_text()


def section(source, start, stop):
    a = source.index(start)
    return source[a:source.index(stop, a)]


def instrument(code):
    return code.replace("std::mutex", "Counter")


code = r"""
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <mutex>
#include "core/storage/Hex.h"
#include "boards/tdeckmax/app/BluetoothChat.h"
struct Counter {
    int calls = 0;
    bool held = false;
    void lock() { assert(!held); ++calls; held = true; }
    void unlock() { assert(held); held = false; }
};
namespace handheld {
int wakes = 0;
void serviceWake() { ++wakes; }
}
bool started = true, available = false, reply = false;
int contexts = 0, requests = 0, result = 0, last = -1;
uint32_t clockMs = UINT32_MAX-100;
uint32_t millis() { return clockMs; }
struct rs_handheld_rns_t {} ctx;
struct rs_handheld_route_t { int interface_id, hops; };
enum { RS_HANDHELD_OK, RS_HANDHELD_PENDING };
struct RustInterfacePump { enum { LORA_IFACE_ID = 1 }; };
struct {
    rs_handheld_rns_t *context() { ++contexts; return available ? &ctx : nullptr; }
    int lastLoraRssi() { return -50; }
    int lastLoraSnr() { return 7; }
    auto& pump() { return *this; }
} protocolRuntime;
struct {
    void printf(const char*, ...) {}
    void println(const char* = "") {}
} Serial;
void esp_fill_random(void* b, size_t n) { memset(b, 1, n); }
void rs_handheld_rns_drop_path(rs_handheld_rns_t*, uint8_t*) {}
int rs_handheld_rns_request_path(rs_handheld_rns_t*, uint8_t* d, uint8_t*, int, uint32_t) {
    ++requests; last=d[0];
    for (int i=1; i<16; ++i) assert(d[i]==last);
    return result;
}
int rs_handheld_rns_has_path(rs_handheld_rns_t*, uint8_t*, uint32_t, int32_t* has) {
    *has=reply; return RS_HANDHELD_OK;
}
void rs_handheld_rns_route(rs_handheld_rns_t*, uint8_t*, uint32_t, rs_handheld_route_t*) {}
""" + instrument(section(mesh, "std::mutex probeLock;", "void networkPoll()")) + """
bool busy() {
""" + instrument(section(mesh, "const bool probing =", "const uint16_t why")) + """
    return probing;
}
""" + instrument(section(mesh, "bool command(const char* line)", 'if (std::strcmp(line, "mesh")')) + """
    return false;
}
namespace jacce::fw::btchat {
using bt::Phase;
Counter guard;
bt::Snapshot state;
bool stopping=false, failed=false, starting=false;
""" + instrument(section(ble, "Activity activity()", "bool retry()")) + r"""
void verify() {
    for (int p=0; p<=int(Phase::Error); ++p) {
        state.phase=Phase(p);
        for (int mask=0; mask<8; ++mask) {
            starting=mask&1; stopping=mask&2; failed=mask&4;
            ++state.incoming;
            auto reading=activity();
            auto phase=stopping&&!failed ? Phase::Starting : state.phase;
            bool enabled=phase!=Phase::Off && phase!=Phase::Error;
            assert(reading.phase==phase && reading.incoming==state.incoming);
            assert(reading.enabled()==(starting || enabled));
            assert(reading.needsHold()==(starting || (enabled && phase!=Phase::Connected)));
        }
    }
    assert(guard.calls==56);
}
}
int main() {
    jacce::fw::btchat::verify();
    available=true;
    for(int i=0;i<1000;++i){ pollProbe(); assert(!busy()); }
    assert(contexts==0 && probeLock.calls==0 && !requests);
    assert(command("probe invalid") && !busy() && !handheld::wakes);
    available=false;
    assert(command("probe 11111111111111111111111111111111"));
    pollProbe(); assert(busy() && !requests);
    assert(command("probe 22222222222222222222222222222222"));
    available=true; result=RS_HANDHELD_PENDING;
    pollProbe(); assert(busy() && requests==1 && last==0x22);
    assert(command("probe 33333333333333333333333333333333"));
    clockMs+=20000; pollProbe(); assert(probeWaiting && requests==1);
    ++clockMs; pollProbe(); assert(!probeWaiting && busy());
    result=RS_HANDHELD_OK; pollProbe(); assert(requests==2 && last==0x33);
    reply=true; pollProbe(); assert(!busy());
    assert(command("probe 44444444444444444444444444444444") && busy());
    result=-1; pollProbe(); assert(!busy() && last==0x44 && requests==3);
    assert(handheld::wakes==4 && probeLock.calls==7);
    puts("PASS 1000 idle mesh polls without locks, queued probes, rollover, 56 BLE states");
}
"""
with tempfile.TemporaryDirectory() as work:
    test = Path(work) / "radio"
    subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", src,
                    "-fsanitize=undefined", "-fno-sanitize-recover=all", "-x", "c++", "-",
                    "-o", test], check=True, input=code, text=True)
    subprocess.run([test], check=True)

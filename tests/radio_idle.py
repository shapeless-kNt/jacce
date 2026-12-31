"""Exercise mesh activity flags and the BLE idle decision using the MAX implementations."""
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
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <mutex>
#include "boards/tdeckmax/app/BluetoothChat.h"
struct Counter {
    int calls = 0;
    bool held = false;
    void lock() { assert(!held); ++calls; held = true; }
    void unlock() { assert(held); held = false; }
};
namespace net { enum class Uplink { None, Connected }; }

static void verifyMesh() {
    // Every combination of the nine independent activity sources must
    // retain its assigned bit in the power log. Zero permits a quiet wait.
    for (unsigned flags=0; flags<512; ++flags) {
        struct { bool active; bool isRunning() const { return active; } } gps{bool(flags&1)};
        struct { bool active; bool busy() const { return active; } } loraIface{bool(flags&2)};
        const auto appliedUplink=flags&4 ? net::Uplink::Connected : net::Uplink::None;
        const bool announceRequested=flags&8;
        struct Runtime {
            unsigned mask;
            bool stampBusy() const { return mask&16; }
            bool incomingPending() const { return mask&32; }
            bool voiceDrained() const { return !(mask&128); }
            const Runtime& pump() const { return *this; }
            bool pathRequestStampBusy() const { return mask&256; }
        } protocolRuntime{flags};
        struct Store {
            unsigned count;
            const Store& writeQueue() const { return *this; }
            unsigned drainCount() const { return count; }
        } messageStore{flags&64};
""" + section(mesh, "        uint16_t why = uint16_t(", "        // The radio IRQ") + r"""
        const unsigned expected=(flags&15) | ((flags&~15u)<<1);
        assert(why==expected);
    }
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
    verifyMesh();
    puts("PASS 512 mesh activity combinations and 56 BLE states");
}
"""
with tempfile.TemporaryDirectory() as work:
    test = Path(work) / "radio"
    subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", src,
                    "-fsanitize=undefined", "-fno-sanitize-recover=all", "-x", "c++", "-",
                    "-o", test], check=True, input=code, text=True)
    subprocess.run([test], check=True)

"""Run the production UART slice with real NMEA parsing and a fake byte stream."""
import subprocess, tempfile
from pathlib import Path
src = Path(__file__).resolve().parents[1] / "src/core"
s = (src / "hal/GPSManager.cpp").read_text()
body = s[s.index("    constexpr int budget"):s.index("    pollUbxTime();")]
code = r"""
#include "hal/NMEAParser.h"
#include <cassert>
#include <string>
struct Stream {
    std::string bytes;
    size_t i = 0;
    bool available() { return i < bytes.size(); }
    char read() { return bytes.at(i++); }
} _serial;
struct Ubx { bool feed(uint8_t) { return false; } } _ubx;
void onUbxTime() { assert(false); }
NMEAParser _parser;
bool run() {
""" + body + r"""
    return pending;
}
int main() {
    assert(!run());
    _serial.bytes.assign(400, ' ');
    assert(run() && _serial.i == 192);
    assert(run() && _serial.i == 384);
    assert(!run() && _serial.i == 400);
    std::string msg = "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A";
    _serial.bytes += msg + msg;
    for (int i=1;i<=2;++i) {
        assert(run() == (i==1));
        assert(_serial.i == 400+i*msg.size());
        assert(_parser.data().timeUpdated && _parser.data().hour==12);
        _parser.data().timeUpdated = _parser.data().locationUpdated = false;
    }
}
"""
with tempfile.TemporaryDirectory() as d:
    exe = Path(d)/"slice"
    subprocess.run(["g++","-std=c++17","-Wall","-Werror","-I"+str(src),"-fsanitize=address,undefined","-no-pie","-x","c++","-","-o",str(exe)],input=code,text=True,check=True)
    subprocess.run([exe],check=True)
print("PASS GNSS slice, backlog and consecutive RMC updates")

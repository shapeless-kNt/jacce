"""Replay chat voice budget refusals through the MAX UI dispatch code."""
from pathlib import Path
import subprocess
import tempfile


src = Path(__file__).resolve().parents[1] / "src"
backend = (src / "boards/tdeckmax/app/FirmwareBackend.cpp").read_text(encoding="utf-8")
start = backend.index("static handheld::memo::Code last =")
end = backend.index("static Phase lastPhase =", start)
case = r"""
#include "voice/MemoTypes.h"
#include <cassert>
using namespace handheld::memo;
namespace handheld::voice {
struct VoiceWorker {
    struct Report { unsigned stage,internalFree,requiredFree,largest,requiredBlock; };
    static Report memoryStatus() { return {1,16000,24000,4096,8192}; }
};
}
namespace ui::shell {
int pressure=0, alerts=0;
void memoryPressure() { ++pressure; }
void toast(const char*,const char*) { ++alerts; }
}
#define LV_SYMBOL_AUDIO ""
#define TR(s) (s)
struct { template<typename... Args> void printf(const char*,Args...) {} } Serial;
struct { Code ack; Code error() const { return ack; } } memo_ui_;
void dispatch(Code ack,Code reason) {
    Status st;
    st.reason=reason;
    memo_ui_.ack=ack;
    BODY
}
int main() {
    using namespace ui::shell;
    dispatch(Code::Ok,Code::Ok);
    dispatch(Code::NoMemory,Code::Ok);
    dispatch(Code::NoMemory,Code::NoMemory);
    assert(pressure==1 && alerts==0);
    dispatch(Code::Ok,Code::Ok);
    dispatch(Code::NoMemory,Code::NoMemory);
    assert(pressure==2 && alerts==0);
    dispatch(Code::Busy,Code::Busy);
    assert(pressure==2 && alerts==1);
}
"""
with tempfile.TemporaryDirectory() as work:
    probe = Path(work) / "probe.cpp"
    probe.write_text(case.replace("BODY", backend[start:end]), encoding="utf-8")
    exe = Path(work) / "probe"
    subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                    "-I", src/"core", probe, src/"core/voice/MemoTypes.cpp", "-o", exe], check=True)
    subprocess.run([exe], check=True)
print("PASS voice memo, budget failure, acknowledgement, repeated frame and recovery")

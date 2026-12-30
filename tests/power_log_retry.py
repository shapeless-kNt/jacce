"""Run the MAX power log with the SD transaction replaced by a failing sink."""
from pathlib import Path
import tempfile, subprocess

src = Path(__file__).resolve().parents[1] / "src"
code = (src / "boards/tdeckmax/app/PowerLog.cpp").read_text()
body = code[code.index("namespace jacce::fw::powerlog"):code.index("bool write() {")]
tail = code[code.index("void enable(bool on)"):code.index("void print()")]
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "attempts.cpp"
    path.write_text(r"""
#include <cassert>
#include <string>
#include <algorithm>
#include "power/PowerRow.h"
#define SD_PATH_POWER "/test"
struct {void printf(const char*,...) {}} Serial;
namespace jacce::hal {
struct GaugeReading {int voltage_mv,avg_current_ma,remaining_mah,soc_pct,temp_dc,current_ma;};
}
namespace jacce::fw::pm {
uint32_t sleptMs(){return 0;}
uint16_t holdsSeen(){return 0;}
}
unsigned clocks,panels;
namespace handheld {struct ClockConfidence{static bool synchronized(){++clocks;return true;}};}
uint32_t jacceEpdRefreshes(){return 100+panels++;}
#define time(x) (1700000000+clocks)
int calls;
bool healthy;
std::string stored;
""" + body + r"""
bool write(){
    if(pending.empty())return true;
    ++calls;
    if(!healthy)return false;
    stored+=pending;
    pending.clear();
    return true;
}
}
void flush();
""" + tail + r"""
void check(unsigned profile,bool present,unsigned step){
    calls=0;healthy=false;stored.clear();
    power::PowerState s;
    s.sd=present;s.profile=profile;
    const uint32_t base=UINT32_MAX-2000;
    clocks=panels=0;
    enable(true);
    tick(base,s);
    assert(pending.find(",1700000001,b,")!=std::string::npos);
    assert(!pending.empty()&&!calls);
    pending.resize(kFlushBytes,'x');
    const auto saved=pending;
    for(unsigned t=0;t<60000;t+=step)tick(base+t,s);
    printf("profile %u card %d tick %u attempts %d\n",profile,present,step,calls);
    assert(calls==(present?12:2));
    assert(saved==pending);
    assert(clocks==1 && panels==1);
    healthy=true;
    tick(base+60000,s);
    assert(pending.empty() && stored.compare(0,saved.size(),saved)==0);
    assert(calls==(present?13:3));
    assert(clocks==2 && panels==2 && stored.find(",1700000002,t,")!=std::string::npos);
    pending.resize(kFlushBytes,'y');
    tick(base+60001,s);
    assert(pending.empty());
    healthy=false;
    pending.resize(kFlushBytes,'z');
    tick(base+60002,s);
    int prior=calls;
    tick(base+60003,s);
    assert(calls==prior);
    healthy=true;
    flush();
    assert(pending.empty() && calls==prior+1);
    enable(false);
}
void small(){
    calls=0;healthy=false;
    power::PowerState s;
    enable(true);
    tick(0,s);
    tick(299999,s);
    assert(!calls);
    tick(300000,s);
    tick(599999,s);
    assert(calls==1);
    tick(600000,s);
    assert(calls==2);
    healthy=true;
    enable(false);
    assert(calls==3 && pending.empty());
    auto n=clocks;
    tick(999999,s);
    assert(n==clocks);
    assert(calls==3);
}
}
int main(){
    using namespace jacce::fw::powerlog;
    for(unsigned p=0;p<3;++p)
        for(bool sd:{false,true})
            for(unsigned step:{5u,250u,500u,1000u})check(p,sd,step);
    small();
}
""")
    exe=path.with_suffix("")
    subprocess.run(["g++","-std=c++17","-I"+str(src),"-fsanitize=address,undefined","-no-pie",str(path),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True,timeout=10)

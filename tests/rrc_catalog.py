"""Run the MAX hub refresh block with asynchronous catalogue completions."""
from pathlib import Path
import subprocess
import tempfile

src = Path(__file__).resolve().parents[1] / "src"
app = src / "boards/tdeckmax/app"
bridge = (app / "RrcBridge.cpp").read_text()
assert (app / "FirmwareBackend.cpp").read_text().count("rrc_.poll(m, now_ms, out, policy.standby);") == 2
period = next(s for s in bridge.splitlines() if s.startswith("constexpr uint32_t kHubsEveryMs"))
start = bridge.rindex("    if (", 0, bridge.index("        hubs_wanted_ = false;"))
block = bridge[start:bridge.index("    if (rooms_wanted_", start)]
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "catalog.cpp"
    path.write_text(r"""
#include "power/EnergyPolicy.h"
#include <cassert>
#include <cstdio>
#include <functional>
#include <vector>
using namespace jacce::power;
enum class Outcome { Ok, Failed };
struct Result { Outcome outcome; };
namespace core { struct HubView { int address, name, route, hops, saved, heard, active; }; }
namespace model { using RrcHub=core::HubView; }
int hex16(int n){return n;}
int clean(int n,size_t){return n;}
int routeName(int n){return n;}
struct Client {
    unsigned requests=0;
    bool accept=true;
    std::function<void(const Result&,const core::HubView*,size_t)> callback;
    bool requestRrcHubs(decltype(callback) fn){
        assert(!callback);
        ++requests;
        if(!accept)return false;
        callback=fn;
        return true;
    }
    void complete(Outcome outcome=Outcome::Ok){
        core::HubView row{1,2,3,4,5,6,7};
        assert(callback);
        callback({outcome},&row,1);
        callback=nullptr;
    }
};
""" + period + r"""
struct Bridge {
    Client c;
    bool hubs_busy_=false, hubs_wanted_=true, hubs_ready_=false;
    std::vector<model::RrcHub> hubs_;
    uint32_t hubs_at_=0;
    void poll(uint32_t now_ms, bool standby){
""" + block + r"""
    }
};
int main(){
    for(auto profile:{EnergyProfile::Performance,EnergyProfile::Balanced,EnergyProfile::Maximum}){
        RuntimeState state{false,true,false,false,false,false};
        Bridge b;
        const bool asleep=state.policy(profile).standby;
        assert(asleep);
        b.poll(0,asleep);
        assert(b.c.requests==1);
        b.c.complete();
        assert(b.hubs_ready_ && b.hubs_.size()==1 && b.hubs_[0].route==3);
        for(unsigned t=500;t<=300000;t+=500)b.poll(t,asleep);
        printf("profile %u, 300 s, periodic requests %u\n",unsigned(profile),b.c.requests-1);
        assert(b.c.requests==1);
        state.locked=false;
        b.poll(300001,state.policy(profile).standby);
        assert(b.c.requests==2);
        b.hubs_wanted_=true;
        b.poll(300002,true);
        assert(b.c.requests==2);
        b.c.complete();
        b.poll(300003,true);
        assert(b.c.requests==3);
        b.c.complete(Outcome::Failed);
        b.poll(305002,false);
        assert(b.c.requests==3);
        b.poll(305003,false);
        assert(b.c.requests==4);
        b.c.complete();
        b.c.accept=false;
        b.hubs_wanted_=true;
        b.poll(UINT32_MAX-2000,true);
        assert(!b.hubs_busy_ && b.c.requests==5);
        b.c.accept=true;
        b.poll(2998,false);
        assert(b.c.requests==5);
        b.poll(2999,true);
        assert(b.c.requests==5);
        b.poll(3000,false);
        assert(b.c.requests==6);
        b.c.complete();
        Bridge active;
        for(unsigned t=0;t<=300000;t+=500){
            active.poll(t,false);
            if(active.c.callback)active.c.complete();
        }
        assert(active.c.requests==61);
    }
}
""")
    exe = path.with_suffix("")
    subprocess.run(["g++", "-std=c++17", "-Wall", "-Werror", "-I"+str(src),
                    "-fsanitize=address,undefined", "-no-pie", str(path), "-o", str(exe)],check=True)
    subprocess.run([str(exe)],check=True,timeout=10)

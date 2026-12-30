"""Run the RRC route poll and offline wait check against a virtual clock."""
import subprocess
import tempfile
from pathlib import Path

core = Path(__file__).resolve().parents[1] / "src/core"
engine = (core / "protocol/RustRrcEngine.cpp").read_text()
def method(signature):
    i = engine.index(signature)
    return engine[i:engine.index("\n}", i)+2]

code = r'''
#include "protocol/RustRrcEngineRoutes.h"
#include <cassert>
#include <cstdio>
#include <algorithm>
using namespace handheld::rrc;
struct RustInterfacePump {
    static constexpr int LORA_IFACE_ID=0, WIFI_AP_IFACE_ID=6;
    unsigned gens[7]{};
    void transmitGenerations(uint32_t* g){std::copy(gens,gens+7,g);}
};
struct Handle {bool active=false;bool valid()const{return active;}};
enum class PreferenceStep {Idle,Write};
struct RustRrcEngine {
    Status _status{};
    SessionRoutes _routes;
    bool _stopped=false,_joinConfirmed=false;
    uint8_t _invalidKeyRoom=UINT8_MAX,_interface=UINT8_MAX,_failures=0;
    Handle _link,_candidate;
    struct {int length=0;} _control,_pong;
    struct {Handle ticket;bool statusDirty=false;int length=0;} _send;
    struct {Handle ticket;bool statusPending=false;} _receive[2];
    struct {PreferenceStep step=PreferenceStep::Idle;} _preferences;
    struct {bool clock=true;RustInterfacePump* pump=nullptr;} _d;
    uint64_t _retryUntil=0,_retryAt=0,_checkAt=0,_deadline=0,t=0;
    uint64_t now()const{return t;}
    unsigned wait(){return 10000;}
    void recover(const char*){assert(false);}
    void disconnect(){_status.phase=Phase::Disconnected;}
    void changed(){++_status.revision;}
    void pollRoutes(uint64_t);
    bool drained()const;
    bool allowsOfflineWait(uint32_t)const;
};
''' + '\n'.join(method(s) for s in (
    'bool RustRrcEngine::allowsOfflineWait(', 'bool RustRrcEngine::drained(',
    'void RustRrcEngine::pollRoutes(')) + r'''
int main(){
 for(uint64_t start:{1ull,4294967290ull}){
    RustInterfacePump pump;
    RustRrcEngine e;
    e._d.pump=&pump;
    using P=Phase;
    assert(e.allowsOfflineWait(2000));
    for(auto phase:{P::Finding,P::Connecting,P::Identifying,P::Greeting,P::Online}){
        e._status.phase=phase;
        assert(!e.allowsOfflineWait(2000));
    }
    e._status.phase=P::Finding;
    e.pollRoutes(e.t=start);
    assert(e._status.phase==P::Recovering && e._retryUntil==start+900000);
    assert(e.allowsOfflineWait(2000));
    for(auto f:{&e._stopped,&e._link.active,&e._candidate.active,&e._send.ticket.active,
                &e._send.statusDirty,&e._receive[1].statusPending,&e._receive[0].ticket.active,
                &e._joinConfirmed,&e._status.directoryPending,&e._status.sendSettled,&e._d.clock}){
        *f=!*f;assert(!e.allowsOfflineWait(2000));*f=!*f;
    }
    for(auto n:{&e._control.length,&e._pong.length,&e._send.length}){
        *n=1;assert(!e.allowsOfflineWait(2000));*n=0;
    }
    e._preferences.step=PreferenceStep::Write;assert(!e.allowsOfflineWait(2000));
    e._preferences.step=PreferenceStep::Idle;
    e._invalidKeyRoom=0;assert(!e.allowsOfflineWait(2000));e._invalidKeyRoom=UINT8_MAX;
    for(int id=0;id<7;++id){
        auto test=e;
        pump.gens[id]=1;
        test.pollRoutes(test.t=start+200);
        assert(test._status.phase==P::Recovering && !test.allowsOfflineWait(2000));
        test.pollRoutes(test.t=start+3000);
        assert(test._status.phase==P::Finding && !test.allowsOfflineWait(2000));
        pump.gens[id]=0;
    }
    e.pollRoutes(e.t=start+897999);assert(e.allowsOfflineWait(2000));
    e.pollRoutes(e.t=start+898000);assert(!e.allowsOfflineWait(2000));
    e.pollRoutes(e.t=start+900000);assert(e._status.phase==P::Disconnected);
 }
 puts("RRC offline: 7 interfaces, 16 work guards, expiry, retry, 32-bit boundary PASS");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)
    (path/'test.cpp').write_text(code)
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-fsanitize=undefined',
                    '-fno-sanitize-recover=all','-I',str(core),'test.cpp','-o','test'],
                   check=True,cwd=path)
    subprocess.run([str(path/'test')],check=True)

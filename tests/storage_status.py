"""Run the real storage telemetry branch with a fake clock and volume."""
from pathlib import Path
import tempfile, subprocess

src = Path(__file__).resolve().parents[1] / 'src'
service = (src / 'core/runtime/DeviceService.cpp').read_text()
mesh = (src / 'boards/tdeckmax/app/Mesh.cpp').read_text()
branch = service.split('    { PASS_PROFILE(StatStorage);', 1)[1].split('    { PASS_PROFILE(StatIds);', 1)[0]
hook = next(line for line in mesh.splitlines() if 'deviceService.deferFlashStats =' in line)
code = r"""
#include <cassert>
#include <cstdint>
#include <cstdio>
#include "power/EnergyPolicy.h"
using namespace jacce;
power::EnergyPolicy energy{};
auto currentEnergy(){return energy;}
bool allowed=true, available=true, card=true;
namespace storage {struct StorageLease{bool held(){return available;}};}
struct {
    unsigned reads=0, caps=0;
    bool isReady(){return true;}
    unsigned usedBytes(){return ++reads;}
    unsigned totalBytes(){++caps;return 8128;}
} _flash;
struct {bool isReady(){return card;}} _sd;
struct {bool historyMode(){return true;} bool historyRolledOff(){return false;}} _messages;
struct {unsigned calls=0; bool pollRadioBeforeBlockingWork(){++calls;return allowed;}} _backend;
struct Service {
    bool (*deferFlashStats)()=nullptr;
    uint32_t _lastStorageStatus=0,_storageSampleRevision=0;
    struct {
        unsigned storeRevision=0, flashUsed=0, flashTotal=0;
        bool flash=false, sd=false, history=false, historyRolledOff=false;
    } _status;
    void tick(uint32_t _lastStatus) {
""" + branch + r"""
} deviceService;
int main(){
    auto& d=deviceService;
    energy.standby=true;
    d.tick(100);
    assert(_flash.reads==1); // Boards without a policy still sample.
    for(unsigned busy=0; busy<=1; ++busy){
        const auto before=_flash.reads;
        uint32_t base=d._lastStorageStatus;
        for(unsigned ms=1000;ms<=3600000;ms+=1000){
            if(busy && ms%30000==0)++d._status.storeRevision;
            d.tick(base+ms);
        }
        assert(_flash.reads-before==(busy?120u:6u));
        printf("without deferral changes %u walks %u\n",busy,_flash.reads-before);
    }
""" + hook + r"""
    for(unsigned profile=0; profile<3; ++profile){
        energy.profile=model::EnergyProfile(profile);
        for(unsigned busy=0; busy<=1; ++busy){
            const auto before=_flash.reads;
            const uint32_t start=UINT32_MAX-40000;
            d._lastStorageStatus=start;
            d._storageSampleRevision=d._status.storeRevision;
            const auto polls=_backend.calls;
            energy.standby=true;
            for(unsigned ms=1000;ms<=3600000;ms+=1000){
                if(busy && ms%30000==0)++d._status.storeRevision;
                card=!card;
                d.tick(start+ms);
                assert(d._status.sd==card && d._status.flash && d._status.history);
                assert(_flash.reads==before && d._lastStorageStatus==start);
                assert(d._status.flashUsed==before && d._status.flashTotal==8128);
            }
            assert(_backend.calls==polls);
            energy.standby=false;
            uint32_t next=start+3601000;
            allowed=false; d.tick(next++);
            allowed=true;available=false; d.tick(next++);
            assert(_flash.reads==before && d._lastStorageStatus==start);
            available=true; d.tick(next);
            assert(_flash.reads==before+1 && _flash.caps==_flash.reads);
            assert(d._storageSampleRevision==d._status.storeRevision);
            ++d._status.storeRevision;
            d.tick(next+29999);assert(_flash.reads==before+1);
            d.tick(next+30000);assert(_flash.reads==before+2);
            d.tick(next+629999);assert(_flash.reads==before+2);
            d.tick(next+630000);assert(_flash.reads==before+3);
            printf("profile %u changes %u standby walks 0 resume 1 PASS\n",profile,busy);
        }
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / 'storage.cpp'
    path.write_text(code)
    exe = path.with_suffix('')
    subprocess.run(['g++','-std=c++17','-I'+str(src),str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True,timeout=10)

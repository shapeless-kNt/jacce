"""Run GNSS storage and shutdown paths with counting Preferences doubles."""
from pathlib import Path
import tempfile,subprocess
src=Path(__file__).resolve().parents[1]/'src/core'
s=(src/'hal/GPSManager.cpp').read_text()
h=(src/'hal/GPSManager.h').read_text()
assert '    _savedMask = 0;' in s[s.index('void GPSManager::begin'):s.index('bool GPSManager::loop')]
code=r"""
#include <cassert>
#include <cstdio>
#include <map>
#include <string>
#include "hal/NMEAParser.h"
using namespace std;
int64_t epoch=1800000000;
int opens,writes,leases,stage;
bool allowOpen=true, allowLease=true, stopping=false;
string fail;
map<string,int64_t> nv;
int64_t fakeTime(void*){return epoch;}
namespace handheld {
void assertDeviceOwner(){}
namespace storage {
struct StorageLease{
    StorageLease(){++leases;if(stopping)assert(stage==2);}
    bool held(){return allowLease;}
};
}
}
struct Preferences{
    bool begin(const string& ns,bool ro){assert(ns=="jacce_gps"&&!ro);++opens;return allowOpen;}
    void end(){}
    size_t putLong64(string k,int64_t v){nv[k]=v;++writes;return fail==k?0:8;}
    size_t putLong(string k,int32_t v){nv[k]=v;++writes;return fail==k?0:4;}
};
struct {void println(const char*){}} Serial;
struct GPSManager {
    bool _running=true,_timeEnabled=true,_locationValid=true,_timeValid=true,_baudDetected=true;
    NMEAParser _parser;
    static constexpr const char* NVS_NAMESPACE="jacce_gps";
    struct {void end(){assert(!stage);stage=1;}} _serial;
    bool (*_powerControl)(bool)=[](bool on){assert(!on&&stage==1);stage=2;return true;};
    bool stop();
    void persistToNVS();
""" + h[h.index('    int64_t _savedEpoch'):h.index('    uint32_t _timeSyncCount')] + r"""
};
#define time fakeTime
""" + s[s.index('void GPSManager::persistToNVS()'):s.index('void GPSManager::setPosixTZ')] + s[s.index('bool GPSManager::stop()'):s.index('void GPSManager::pollUbxTime')] + r"""
#undef time
int main(){
    GPSManager g;
    g._parser.setParseLocation(true);
    auto& d=g._parser.data();
    d.locationValid=true;d.latitude=44.5;d.longitude=-73.5;d.altitude=100;
    for(int i=0;i<60;++i){epoch+=60;g.persistToNVS();}
    assert(writes==63 && opens==60);
    assert(nv.at("lon_ud")==-73500000 && nv.at("lat_ud")==44500000);
    stopping=true;assert(g.stop());stopping=false;
    assert(stage==2 && leases==60 && writes==63);
    puts("60 stationary fixes and same-second stop: 63 puts, 60 leases");
    for(auto key:{"epoch","lat_ud","lon_ud","alt_cm"}){
        int n=writes;
        fail=key;
        ++epoch;d.latitude++;d.longitude++;d.altitude++;
        g.persistToNVS();
        assert(writes==n+4);
        fail.clear();
        if(string(key)=="epoch")--epoch;
        if(string(key)=="lat_ud")--d.latitude;
        if(string(key)=="lon_ud")--d.longitude;
        if(string(key)=="alt_cm")--d.altitude;
        g.persistToNVS();
        assert(writes==n+5);
        assert(nv.at(key)==(string(key)=="epoch"?epoch:string(key)=="lat_ud"?int64_t(d.latitude*1e6):
            string(key)=="lon_ud"?int64_t(d.longitude*1e6):int64_t(d.altitude*100)));
        g.persistToNVS();
        assert(writes==n+5);
    }
    int n=writes;
    d.altitude+=1;
    allowLease=false;g.persistToNVS();allowLease=true;
    allowOpen=false;g.persistToNVS();allowOpen=true;
    assert(writes==n);
    g._parser.setParseLocation(false);g.persistToNVS();
    assert(writes==n);
    g._parser.setParseLocation(true);
    stage=0;stopping=true;g._running=true;
    ++epoch;assert(g.stop());
    assert(writes==n+2 && nv.at("epoch")==epoch && nv.at("alt_cm")==int64_t(d.altitude*100));
    puts("PASS failed commits, lease, open, no position, changed final fix, rail before storage");
}
"""
with tempfile.TemporaryDirectory() as d:
 exe=Path(d)/'gps'
 subprocess.run(['g++','-std=c++17','-Wall','-Werror','-I'+str(src),'-fsanitize=address,undefined','-no-pie','-x','c++','-','-o',str(exe)],input=code,text=True,check=True)
 subprocess.run([exe],check=True)

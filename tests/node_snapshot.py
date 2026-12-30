"""Run MAX announcement mutations against an uncached status calculation."""
from pathlib import Path
import tempfile, subprocess
root=Path(__file__).resolve().parents[1]/'src/core/reticulum'
source=(root/'AnnounceManager.cpp').read_text()
header=(root/'AnnounceManager.h').read_text()
sanitizers=source[source.index('constexpr size_t NameBytes'):source.index('static std::string_view announcedName')]
def method(name):
    offset=source.index('AnnounceManager::'+name+'(')
    return source[source.rindex('\n',0,offset)+1:source.index('\n}',offset)+2].replace('AnnounceManager::','')
methods='\n'.join(method(k) for k in ['receivedAnnounceEvent','addManualContact','saveNode','unsaveNode','evictStale','clearTransientNodes','clearAll','deleteContact','setContactName','nodeFingerprint','persistContacts'])
methods=methods.replace('evictStale(unsigned long maxAgeMs)','evictStale(unsigned long maxAgeMs=3600000)')
methods=methods.replace('for (const auto& node : _nodes) {','for (const auto& node : _nodes) { ++visits;')
assert methods.count('++visits;')==1
assert '_nodes.push_back(std::move(node));\n            _nodesChanged = true;' in method('loadContacts')
node=header[header.index('struct DiscoveredNode'):header.index('class AnnounceManager')]
code=r'''
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <algorithm>
#include <climits>
#include <cstdint>
bool admit=true, persist=true;
unsigned long clockNow=10000;
unsigned long millis(){return clockNow;}
struct {int getFreeHeap(){return 100000;}} ESP;
struct {void printf(const char*,...){}void println(const char*){}} Serial;
namespace handheld{
void assertDeviceOwner(){}
namespace config{struct Memory{static bool admits(int){return admit;}};}
}
namespace rs{
struct Bytes:std::vector<uint8_t>{
    Bytes()=default;
    Bytes(const uint8_t* p,size_t n):std::vector<uint8_t>(p,p+n){}
    void assignHex(const char* s){assign(16,0);at(0)=std::stoi(s);}
    std::string toHex()const{return std::to_string(at(0));}
};
}
void hexOf(const uint8_t* v,char* p){snprintf(p,33,"%032u",unsigned(v[0]));}
std::string_view announcedName(const uint8_t* p,size_t n,char*){return {reinterpret_cast<const char*>(p),n};}
'''+sanitizers+node+r'''
struct Manager {
    unsigned visits=0;
    bool _nodesChanged=true;
    uint32_t _fingerprint=0;
    std::vector<DiscoveredNode> _nodes;
    rs::Bytes _localDestHash;
    unsigned long _globalAnnounceWindowStart=0,_lastNameCacheSave=0;
    unsigned _globalAnnounceCount=0;
    static constexpr int MAX_NODES=100, MAX_GLOBAL_ANNOUNCES_PER_SEC=1000, ANNOUNCE_MIN_INTERVAL_MS=200, NameBytes=128, HAS_CONTACT_RENAME=1;
    std::map<std::string,std::string,std::less<>> _nameCache;
    struct{void changed(){}void reset(){}} _nameCacheWrites;
    bool _contactsDirty=false,_contactMirrorsPending=false,_contactMirrorRetry=false,_contactMirrorWaiting=false,_nameCachePersistenceBlocked=false;
    void closeContactMirrorDirectory(){}
    bool cacheName(std::string_view,std::string_view){return true;}
    int saves=0;
    bool saveContact(DiscoveredNode& n){
        ++saves;
        if(persist)n.contactDirty=false;
        return persist;
    }
    bool removeContact(const std::string&){return persist;}
    int findNodeIndex(const uint8_t* p,size_t){
        for(size_t i=0;i<_nodes.size();++i) if(_nodes[i].hash[0]==*p)return i;
        return -1;
    }
    int findNodeIndexHex(const std::string& s){uint8_t k=std::stoi(s);return findNodeIndex(&k,1);}
'''+methods+r'''
    void announce(uint8_t n){
        uint8_t hash[16]={n};
        receivedAnnounceEvent(hash,hash,(const uint8_t*)"hi",2,-70,3,1);
    }
    uint32_t check(){
        auto actual=nodeFingerprint();
        _nodesChanged=true;
        const auto before=visits;
        assert(nodeFingerprint()==actual);
        visits=before;
        return actual;
    }
};
int main(){
    Manager book;
    const std::string alias="Ada (+39) / <Team> ★ & (rete locale)!";
    assert(alias.size()>32 && book.addManualContact("1",alias));
    assert(book._nodes.front().name==alias && contactName(alias)==alias);
    assert(sanitizeName(" Ada (+39)! ")=="Ada 39");
    assert(sanitizeName(std::string(40,'A')).size()==32);
    assert(contactName("A\nB\tC")=="ABC");
    std::string wide;
    for(unsigned i=0;i<40;++i)wide+="🛰";
    assert(wide.size()==160 && book.setContactName("1",wide+"extra"));
    assert(book._nodes.front().name==wide && contactName(wide)==wide);
    persist=false;
    assert(!book.setContactName("1","failed") && book._nodes.front().name==wide);
    persist=true;
    puts("PASS contact aliases, UTF-8 limits, announce filter, failed write");
    Manager batch;
    for(int i=1;i<=100;++i)assert(batch.addManualContact(std::to_string(i),""));
    // The test Bytes stub returns decimal strings. Restore the actual
    // twelve-character placeholder produced by hexOf for an unnamed node.
    batch._nodes[41].name="000000000000";
    batch.saves=0;
    clockNow+=300;
    batch.announce(42);
    assert(batch._contactsDirty && batch._nodes[41].contactDirty);
    const auto revision=batch.check();
    persist=false;
    assert(!batch.persistContacts(false) && batch.saves==1 && batch._contactsDirty);
    persist=true;
    assert(batch.persistContacts(false) && batch.saves==2 && !batch._contactsDirty);
    assert(!batch._nodes[41].contactDirty && batch.check()==revision);
    assert(batch.persistContacts(false) && batch.saves==2);
    puts("PASS 100 saved nodes, one announced rename, one failure, one retry");
    Manager m;
    const auto empty=m.check();
    for(int i=1;i<=100;++i)m.announce(i);
    const auto full=m.check();assert(full!=empty && m.visits==100);
    for(int i=1;i<1000;++i)assert(m.nodeFingerprint()==full);
    assert(m.visits==100);
    printf("100 nodes x 1000 reads: %u visits, 100000 without cache\n",m.visits);
    m.announce(1);assert(!m._nodesChanged);
    clockNow+=300;admit=false;m.announce(1);assert(m.check()!=full);admit=true;
    m.announce(101);assert(m._nodes.size()==100);m.check();
    persist=false;assert(!m.saveNode("1"));assert(!m._nodesChanged);persist=true;
    assert(m.saveNode("1"));m.check();
    assert(m.setContactName("1","renamed"));m.check();
    m.unsaveNode("1");m.check();
    assert(m.addManualContact("1","saved"));m.check();
    m.clearTransientNodes();m.check();assert(m._nodes.size()==1);
    m.clearTransientNodes();m.evictStale();assert(!m._nodesChanged);
    assert(m.addManualContact("3","new"));m.check();
    assert(m.deleteContact(1));m.check();
    m.announce(4);m.check();clockNow+=10000;m.evictStale(100);m.check();
    m.clearAll();assert(m.check()==empty);
    puts("PASS: announce, throttling, memory pressure, eviction, save, rename, delete, expiry, reset");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    f=Path(tmp)/'nodes.cpp'
    f.write_text(code)
    subprocess.run(['g++','-std=c++17','-fsanitize=address,undefined','-no-pie',str(f),'-o',str(f.with_suffix(''))],check=True)
    subprocess.run([str(f.with_suffix(''))],check=True,timeout=10)

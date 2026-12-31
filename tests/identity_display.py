"""Exercise the status display path with synthetic labels and no identity data."""
from pathlib import Path
import tempfile, subprocess, re
root=Path(__file__).resolve().parents[1]/'src/core'
api=(root/'protocol/ProtocolBackend.h').read_text()
hdr=(root/'protocol/ProtocolRuntime.h').read_text()
runtime=(root/'protocol/ProtocolRuntime.cpp').read_text()
service=(root/'runtime/DeviceService.cpp').read_text()
messages=(root/'runtime/ServiceMessages.h').read_text()
def extract(s,start,end):
    a=s.index(start)
    return s[a:s.index(end,a)]
interface=extract(api,'    struct IdentityDisplay','    virtual String identityHash()')
reader=extract(hdr,'    bool readIdentityDisplay','    String identityHash()')
copy=extract(service,'    ProtocolBackend::IdentityDisplay display;', '    { PASS_PROFILE(StatNodes);').rstrip()[:-1]
fields='\n'.join(line for line in messages.splitlines() if any('char '+x+'[' in line for x in ('identity','identityHex','destination','publicKey')))
assert len(fields.splitlines())==4
assert runtime.count('++_displayRevision;')==2
for flag in ('true','false'):
    assert re.search(r'_identityLoaded = '+flag+r';\s*(?:_stamp(?:FollowUp|SaveAt)? = (?:\{\}|0);\s*)*\+\+_displayRevision;', runtime)
assert '_displayRevision = 1;' in hdr
code=r'''
#include <cstdint>
#include <cstring>
#include <cassert>
#include <string>
#include <cstdio>
unsigned writes=0;
void countedCopy(char* out,const char* s,size_t size){
    ++writes;
    snprintf(out,size,"%s",s);
}
struct ProtocolBackend {
'''+interface+r'''
};
struct Runtime:ProtocolBackend {
    uint32_t _displayRevision=1;
    bool _identityLoaded=false;
    std::string _identityHashStr="unknown",_identityHashHex,_destHashHex="unknown",_publicKeyHex;
'''+reader+r'''
    void change(char prefix) {
        _identityHashStr=std::string(14,prefix);
        _identityHashHex=std::string(32,prefix);
        _destHashHex=std::string(32,prefix+1);
        _publicKeyHex=std::string(128,prefix+2);
        _identityLoaded=true;
        ++_displayRevision;
    }
    void close() { _identityLoaded=false; ++_displayRevision; }
};
struct Service {
    ProtocolBackend& _backend;
    uint32_t _displayCursor=0;
    struct {
'''+fields+r'''
    } _status{};
    void refresh(){
'''+copy.replace('strlcpy(', 'countedCopy(')+r'''
    }
    void check(const Runtime& r){
        refresh();
        assert(_status.identity==r._identityHashStr);
        assert(_status.identityHex==(r._identityLoaded?r._identityHashHex:std::string()));
        assert(_status.destination==r._destHashHex);
        assert(_status.publicKey==r._publicKeyHex);
    }
};
int main(){
    Runtime r;
    Service a{r},b{r};
    a.check(r);assert(writes==4);
    r.change('A');
    writes=0;
    for(int i=0;i<1000;++i)a.check(r);
    assert(writes==4);
    printf("1000 refreshes, %u bounded field copies\n",writes);
    b.check(r);assert(writes==8);
    r.close();a.check(r);b.check(r);
    assert(writes==16);
    r.change('D');a.check(r);b.check(r);assert(writes==24);
    r.close();r.change('G');a.check(r);b.check(r);assert(writes==32);
    r._displayRevision=UINT32_MAX;a.check(r);
    r.change('J');a.check(r);b.check(r);assert(writes==44);
    puts("PASS: initial, stable, two readers, unload, reload, coalesced updates, wrap");
}
'''
with tempfile.TemporaryDirectory() as tmp:
    f=Path(tmp)/'display.cpp'
    f.write_text(code)
    subprocess.run(['g++','-std=c++17','-Wall','-Werror','-fsanitize=address,undefined','-no-pie',str(f),'-o',str(f.with_suffix(''))],check=True)
    subprocess.run([str(f.with_suffix(''))],check=True,timeout=10)
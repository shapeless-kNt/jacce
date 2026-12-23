"""Exercise the actual service adapters against a deterministic fake mailbox.
Run python3 tests/proto5/check.py /path/to/previous/project on Linux.
"""
from pathlib import Path
import subprocess
import sys
import tempfile

PREFIX = r"""
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <iostream>
#include <functional>
#include <string>
#include <cstring>
#include <utility>
enum class Admission {Admitted, Busy, NotReady};
enum class Operation {MarkRead, DeleteRecord, VoiceCommand, MemoCommand, RrcReplies};
enum class Outcome {Ok, Invalid, Failed, Stale};
struct Request {
    Operation operation{};
    uint32_t generation{}, offset{}, argument{}, revision{};
    bool incoming{};
    char peer[33]{};
};
struct Result { Outcome outcome; size_t length; };
namespace storage {
struct RecordKey { uint32_t counter=11; bool incoming=true; uint8_t peer[16]{}; };
void encodeHex(const uint8_t*,size_t,char* out){ std::memset(out,'a',32); }
}
namespace memo { struct Command { uint8_t a[4]{1,2,3,4}; }; }
namespace voice { struct Command { uint8_t a[2]{6,7}; }; }
namespace rrc { struct ReplyView { uint8_t value{}; }; }
void copyPeer(char* dst,const char* src,size_t size){ std::snprintf(dst,size,"%s",src); }
#define strlcpy copyPeer
bool queryOperation(Operation o){return o==Operation::RrcReplies;}
unsigned millis(){return 10;}
void serviceWake(){std::cout << "wake ";}
void tell(const char* s){std::cout << s << " ";}
struct ServiceClient {
    struct { uint32_t generation=29; struct {uint32_t generation=83;} rrc; } _status;
    struct {
        Admission mode{};
        Admission submit(Request r, const void* p,size_t n,size_t cap,uint32_t& id,unsigned now){
            assert(r.generation==29 && now==10 && (!n || p));
            std::cout << int(r.operation) << ' ' << r.peer << ' ' << r.offset << ' ' << r.revision
                      << ' ' << r.argument << ' ' << r.incoming << ' ' << n << ' ' << cap << ' ';
            for (size_t i=0;i<n;++i) std::cout << int(static_cast<const uint8_t*>(p)[i]);
            id=72;
            return mode;
        }
    } _mailbox;
    using Completion=std::function<void(const Result&)>;
    using ValueCompletion=std::function<void(const Result&, const char*)>;
    template<class Row> using RrcCompletion=std::function<void(const Result&, const Row*, size_t)>;
    struct Callback {uint32_t id{}; ValueCompletion callback;};
    Callback _callbacks[1];
"""
SUFFIX = r"""
};
int main(){
    for (int op=0;op<5;++op) for(int mode=0;mode<4;++mode)
    for (int cb=0;cb<2;++cb) for(int result=0;result<4;++result) for(size_t n=0;n<4;++n) {
        ServiceClient c;
        c._mailbox.mode=Admission(mode%3);
        auto& pending=c._callbacks[0];
        if(mode==3) pending.id=1;
        int calls=0;
        ServiceClient::Completion f;
        ServiceClient::RrcCompletion<rrc::ReplyView> rows;
        if(cb) {
            f=[&](const Result& r){++calls; assert(int(r.outcome)==result);};
            rows=[&](const Result& r,const rrc::ReplyView* p,size_t count){
                ++calls;
                assert(count==(result==0 && n<=2?n:0));
                assert(int(r.outcome)==(result==0 && n>2?1:result));
                for (size_t j=0;j<count;++j) assert(p[j].value==j+1);
            };
        }
        uint32_t id=0;
        switch(op) {
        case 0:id=c.markReadRange(std::string(32,'b'),1,3,f);break;
        case 1:id=c.deleteRecord({},21,f);break;
        case 2:id=c.voiceCommand({},f);break;
        case 3:id=c.memoCommand({},f);break;
        case 4:id=c.requestRrcReplies(47,rows);break;
        }
        assert(id==(mode==0 && (op!=4||cb)?72:0));
        assert(pending.id==(mode==3?1:id));
        if (id) {
            auto done=std::move(pending.callback);
            pending.id=0;
            if(done) done({Outcome(result),n},"\1\2\3");
        }
        assert(calls==int(id && cb));
        std::cout << ' ' << id << ' ' << calls << std::endl;
    }
}
"""

def run(root, tmp):
    runtime = root / 'src/core/runtime'
    service = (runtime / 'ServiceClient.cpp').read_text()
    rrc = (runtime / 'RrcClient.inc').read_text()
    def section(text, a, b):
        start = text.index(a)
        return text[start:text.index(b, start)]
    code = (PREFIX
            + section(service, 'uint32_t ServiceClient::submit', 'uint32_t ServiceClient::copyRecord')
            + section(service, 'uint32_t ServiceClient::voiceCommand', 'uint32_t ServiceClient::requestPropagationNodes')
            + rrc[:rrc.index('uint32_t ServiceClient::requestRrcHubs')]
            + section(rrc, 'uint32_t ServiceClient::requestRrcReplies', 'uint32_t ServiceClient::requestRrcChannels')
            ).replace('ServiceClient::', '') + SUFFIX
    exe = Path(tmp) / 'adapter'
    subprocess.run(['g++', '-std=c++17', '-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all',
                    '-x', 'c++', '-', '-o', exe], input=code.encode(), check=True)
    return subprocess.check_output([exe])

with tempfile.TemporaryDirectory() as tmp:
    expected = run(Path(sys.argv[1]), tmp)
    actual = run(Path(__file__).resolve().parents[2], tmp)
    if actual != expected or len(actual.splitlines()) != 640:
        raise RuntimeError("Mailbox adapter mismatch")
    print("PASS 640 mailbox adapter cases (four commands, one RRC query)")
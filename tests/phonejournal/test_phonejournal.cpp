#include "PhoneRecordCodec.h"
#include <cstdio>
#include <cstdlib>
using namespace jacce::fw::phonejournal;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); std::exit(1); } } while (0)
#include "CallBlocks.h"
int main() {
    uint8_t key[kKey]{}, nonce[kNonce]{};
    {
        using namespace jacce::calls;
        const std::string id(32,'a');
        Blocks enc,dec,bad,trunc;
        CHECK(enc.init(key,id)&&dec.init(key,id)&&bad.init(key,id)&&trunc.init(key,std::string(32,'b')));
        uint8_t in[1024]={1},out[1024]{},cipher[1040]{};
        CHECK(enc.crypt(true,in,cipher,1024));
        CHECK(dec.crypt(false,out,cipher,1024)&&!memcmp(in,out,1024));
        CHECK(!trunc.crypt(false,out,cipher,1024));
        cipher[5]^=1;CHECK(!bad.crypt(false,out,cipher,1024));
        cipher[5]^=1;CHECK(!dec.crypt(false,out,cipher,1024));
        CHECK(Blocks::size(1025)==sizeof(Metadata)+1025+48);
        Blocks writer,reader;
        CHECK(writer.init(key,std::string(32,'c'))&&reader.init(key,std::string(32,'c')));
        for(unsigned j=0;j<=4096;j++){
            in[2]=uint8_t(j);CHECK(writer.crypt(true,in,cipher,1024));
            CHECK(reader.crypt(false,out,cipher,1024)&&memcmp(in,out,1024)==0);
        }
        CHECK(!writer.crypt(true,in,cipher,1024));
        Metadata m;m.amr=1;m.bytes=4096;CHECK(m.valid());
        {auto recovered=m;recovered.incoming=2;CHECK(recovered.valid());
         recovered.time=1;CHECK(!recovered.valid());recovered.time=0;
         recovered.number[0]='1';CHECK(!recovered.valid());}
        m.bytes=0;CHECK(!m.valid());m.bytes=4194305;CHECK(!m.valid());
    }
    std::string line, plain;

    const std::string zero(16,'\0');
    CHECK(seal(key,nonce,"",zero,line));
    CHECK(line=="v1:000000000000000000000000cea7403d4d606b6e074ec5d3baf39d18d0d1c8a799996bf0265b98b5d48ab919");
    CHECK(open(key,"",line,plain) && plain==zero);

    constexpr auto inbox="jacce.phone.v1.inbox";
    constexpr auto outbox="jacce.phone.v1.outbox";
    const std::string record=R"({"k":"abcd","text":"private message"})";
    nonce[0]=42;
    CHECK(seal(key,nonce,inbox,record,line));
    CHECK(line.find("private message")==std::string::npos);
    CHECK(open(key,inbox,line,plain) && plain==record);
    CHECK(!open(key,outbox,line,plain) && plain.empty());
    for (size_t i=3;i<line.size();++i) {
        auto changed=line; changed[i]=changed[i]=='0'?'1':'0';
        CHECK(!open(key,inbox,changed,plain) && plain.empty());
    }
    for (size_t i=0;i<line.size();++i) CHECK(!open(key,inbox,line.substr(0,i),plain));
    CHECK(!open(key,inbox,line+"00",plain));
    auto invalid=line; invalid[3]='g';
    CHECK(!open(key,inbox,invalid,plain));
    key[0]=1; CHECK(!open(key,inbox,line,plain)); key[0]=0;
    CHECK(!seal(key,nonce,inbox,"",line));
    CHECK(!seal(key,nonce,inbox,std::string(kLimitPlain+1,'x'),line));
    nonce[0]=43;
    CHECK(seal(key,nonce,inbox,std::string(kLimitPlain,'x'),line));
    CHECK(line.size()==kLimitLine);
    CHECK(open(key,inbox,line,plain) && plain==std::string(kLimitPlain,'x'));
    std::puts("PASS AES-256-GCM known answer, round trip, all nibble modifications, truncation, wrong key/AAD, maximum size");
}

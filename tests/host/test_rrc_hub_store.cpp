#include <cstring>
#include <algorithm>
#include <vector>

#include "check.h"
#include "protocol/RrcHubStore.h"
#include "protocol/RrcResume.h"

using handheld::rrc::HubStore;
using handheld::rrc::StoredHub;

namespace {
StoredHub hub(uint8_t tag, const char* name) {
    StoredHub h;
    h.address[0] = tag; h.address[15] = uint8_t(tag + 1);
    h.publicKey[0] = uint8_t(tag ^ 0x5a); h.publicKey[63] = tag;
    std::memcpy(h.name, name, std::min(std::strlen(name), sizeof h.name - 1));
    return h;
}
}

TEST(hubs_come_back_with_address_key_and_name) {
    const StoredHub before[2] = {hub(7, "Base camp"), hub(9, "A name that fills the thirty-two!")};
    std::vector<uint8_t> blob(HubStore::blobLimit(16));
    const size_t n = HubStore::encode(before, 2, blob.data(), blob.size());
    CHECK_EQ(n, HubStore::blobLimit(2));

    StoredHub after[16];
    CHECK_EQ(HubStore::decode(blob.data(), n, after, 16), 2);
    for (int i = 0; i < 2; ++i) {
        CHECK(!std::memcmp(after[i].address, before[i].address, 16));
        CHECK(!std::memcmp(after[i].publicKey, before[i].publicKey, 64));
        CHECK(!std::strncmp(after[i].name, before[i].name, 32));
        CHECK_EQ(after[i].name[32], 0);
    }
}

TEST(an_empty_list_is_a_valid_blob) {
    uint8_t blob[16];
    const size_t n = HubStore::encode(nullptr, 0, blob, sizeof blob);
    CHECK_EQ(n, size_t(9));
    StoredHub after[1];
    CHECK_EQ(HubStore::decode(blob, n, after, 1), 0);
}

TEST(a_damaged_or_foreign_blob_is_refused) {
    const StoredHub before[1] = {hub(3, "hub")};
    std::vector<uint8_t> blob(HubStore::blobLimit(1));
    const size_t n = HubStore::encode(before, 1, blob.data(), blob.size());
    StoredHub after[4];
    auto bad = blob;
    bad[20] ^= 1;
    CHECK_EQ(HubStore::decode(bad.data(), n, after, 4), -1);
    CHECK_EQ(HubStore::decode(blob.data(), n - 1, after, 4), -1);
    bad = blob;
    bad[0] = 'X';
    CHECK_EQ(HubStore::decode(bad.data(), n, after, 4), -1);
    CHECK_EQ(HubStore::decode(blob.data(), n, after, 0), -1);
    CHECK_EQ(HubStore::encode(before, 1, blob.data(), 8), size_t(0));
}

namespace {
struct LocalFlash {
    std::vector<uint8_t> bytes;
    bool writable=true;
    unsigned writes=0;
    bool exists(const char*) const {return !bytes.empty();}
    bool readFileFully(const char*,uint8_t* p,size_t cap,size_t& n) const {
        if(bytes.size()>cap)return false;
        n=bytes.size();memcpy(p,bytes.data(),n);return true;
    }
    bool writeAtomic(const char*,const uint8_t* p,size_t n) {
        ++writes;
        if(!writable)return false;
        bytes.assign(p,p+n);return true;
    }
};
}
TEST(resume_only_confirmed_session) {
    using handheld::rrc::Resume;
    LocalFlash flash;
    uint8_t me[16]={1},other[16]={2},hubA[16]={3},hubB[16]={4};
    Resume r;
    r.load(&flash,me);CHECK(!r.pending());
    r.select(hubA);r.membership("ignored",true);
    CHECK(r.flush(&flash,0,false)&&flash.writes==0);
    r.welcomed(hubA);r.membership("one",true);r.membership("two",true);
    flash.writable=false;CHECK(!r.flush(&flash,1,false));
    flash.writable=true;CHECK(!r.flush(&flash,2,false));CHECK(r.flush(&flash,3001,false));
    for(unsigned n=0;n<100;n++){
        r.load(&flash,me);
        CHECK(r.pending()&&!memcmp(r.pending(),hubA,16));
        r.select(hubA);CHECK(!r.pending());r.welcomed(hubA);
        CHECK(!strcmp(r.room(0),"one")&&!strcmp(r.room(1),"two"));
        r.membership("one",true);CHECK(r.flush(&flash,3002+n,false));
    }
    CHECK(flash.writes==2);CHECK(r.contains("one")&&r.contains("two")&&!r.contains("ignored"));
    r.membership("one",false);CHECK(r.flush(&flash,4000,true));r.load(&flash,me);
    CHECK(!r.room(0)[0]&&!strcmp(r.room(1),"two"));
    r.load(&flash,other);CHECK(!r.pending());
    flash.bytes[35]^=1;r.load(&flash,me);CHECK(!r.pending());flash.bytes[35]^=1;
    r.load(&flash,me);r.select(hubB);r.welcomed(hubB);CHECK(!r.room(1)[0]);
    CHECK(r.flush(&flash,5000,false));r.load(&flash,me);CHECK(r.pending()&&!memcmp(r.pending(),hubB,16));
    r.clear();CHECK(r.flush(&flash,5001,false));r.load(&flash,me);CHECK(!r.pending());
}
TEST(repeated_tcp_replacements) {
    using handheld::rrc::TcpRoute;
    using Event=TcpRoute::Event;
    TcpRoute link;
    for(uint32_t generation=1;generation<=1000;++generation){
        CHECK(link.observe(generation)==Event::Ready);
        CHECK(link.observe(generation)==Event::None);
        if(generation%2==0){
            CHECK(link.observe(0)==Event::Lost);
            CHECK(link.observe(0)==Event::None);
        }
    }
}
int main() { return jacce_test::runAll(); }

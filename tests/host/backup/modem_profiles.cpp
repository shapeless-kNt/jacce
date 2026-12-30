#include "ModemProfileStore.h"
#include "BackupPreferences.h"
#include <cassert>
#include <iostream>

using namespace jacce::fw::profiles;
using jacce::fw::backup::PreferencesImage;
using test::storage;
using test::Blob;
using State=ProfileState;

namespace {
bool randomBytes(uint8_t* bytes,size_t size) {
    static uint8_t seed;
    while (size--) *bytes++=++seed;
    return true;
}
NetworkProfile make(uint8_t owner,std::string apn={},bool ip=false,int ims=-1,int mode=-1) {
    NetworkProfile p;
    p.owner.bytes[2]=owner;
    p.apn=std::move(apn);
    p.ipv4=ip; p.ims=ims; p.mode=mode;
    return p;
}
void reset() {
    storage.clear();
    nvs_set_u8(&storage["jacce_ui"],"call_vol",0);
    auto& auth=storage["jacce_auth"]["record"];
    auth={NVS_TYPE_BLOB,Blob(56,44)};
    std::memcpy(auth.second.data(),"BPC\1",4);
}
void automaticCapture() {
    reset();
    PreferencesImage image;
    storage["jacce_ui"].erase("call_vol");
    assert(image.capture() && image.modemProfiles(4) && !image.modemProfiles(4,true));
    nvs_set_u8(&storage["jacce_ui"],"call_vol",6);
    assert(image.capture() && !image.modemProfiles(4) && !image.modemProfiles(4,true));
    nvs_set_u8(&storage["jacce_ui"],"call_vol",5);
    const auto legacy=make(3,"Office.mobile",true,1,2);
    auto& sim=storage[space];
    nvs_set_blob(&sim,"pdp_owner",legacy.owner.bytes,32);
    nvs_set_blob(&sim,"digest",legacy.owner.bytes,32);
    Store old(randomBytes);
    old.begin(false);
    assert(!old.hasCache() && old.state()==State::Incomplete);
    assert(!old.capture(make(4,"different.example",false,1,2)));
    assert(!old.capture(make(3,"",false,1,2)));
    assert(old.capture(legacy) && old.hasCache());
    const auto stable=storage;
    assert(old.capture(legacy) && storage==stable);
    assert(old.capture(make(4,"foreign.example",false,1,2)) && storage==stable);
    assert(image.capture() && image.modemProfiles(4,true) && image.replace());
    Store restored(randomBytes);
    restored.begin(true);
    assert(restored.capture(make(3,"target.default",false,0,13)));
    auto p=make(3);
    assert(restored.pending(p)==State::Waiting && p.apn==legacy.apn && p.ipv4 && p.ims==1 && p.mode==2);
    restored.progress(State::Applied);
    const auto selected=storage;
    assert(restored.capture(make(3,"target.default",false,1,2)) && storage==selected);
    test::failWrite=true;
    restored.observe(make(3,"latest.example",false,1,2),true);
    assert(!restored.hasCache() && restored.state()==State::Incomplete);
    assert(restored.capture(make(3,"latest.example",false,1,2)));
}
void reattach() {
    reset();
    Store first(randomBytes);
    first.begin(false);
    const auto a=make(1,"office.example",true,1,2),b=make(2,"sim2.example",false,0,13);
    first.observe(a);
    auto p=make(1);
    assert(first.pending(p)==State::None);
    first.observe(a,true);
    first.observe(b);
    first.observe(make(3,"",false,1,38));
    assert(storage.at(space).at("air_apn").second[0]==1);
    Store next(randomBytes);
    next.begin(false);
    p=make(2);
    assert(next.pending(p)==State::None);
    next.observe(make(1,"foreign.example",false));
    p=make(1);
    assert(next.pending(p)==State::Waiting && p.apn==a.apn && p.ipv4 && p.ims<0 && p.mode<0);
    next.progress(State::Applying);
    next.progress(State::Applied);
    assert(next.state()==State::None);
    PreferencesImage image;
    assert(image.capture() && image.modemProfiles(4,true) && image.replace());
    Store imported(randomBytes);
    imported.begin(true);
    for (auto v:{a,b,make(3,"",false,1,38)}) {
        p.owner=v.owner;
        assert(imported.pending(p)==State::Waiting && p.apn==v.apn && p.ipv4==v.ipv4);
        assert(p.ims==v.ims && p.mode==v.mode);
        imported.progress(State::Applied);
    }
    assert(storage.at(space).at("air_apn").second[0]==3);
    assert(storage.at(space).at(waitName).second[0]==0);
    for (bool legacy:{false,true}) {
        if (legacy) storage[space].erase("air_apn");
        Store reloaded(randomBytes);
        reloaded.begin(false);
        const auto stable=storage;
        for (auto v:{b,a,b,a}) {
            reloaded.observe(make(v.owner.bytes[2],"reset.net"));
            p.owner=v.owner;
            assert(reloaded.pending(p)==State::Waiting && p.apn==v.apn && p.ipv4==v.ipv4);
            assert(p.ims<0 && p.mode<0);
            reloaded.progress(State::Applying);
            reloaded.progress(State::Applied);
            assert(reloaded.state()==State::None && storage==stable);
        }
        p=make(3);
        assert(reloaded.pending(p)==State::None);
        p=make(4);
        assert(reloaded.pending(p)==State::None);
    }
    storage[space]["air_apn"].second[0]=255;
    Store damaged(randomBytes);
    damaged.begin(false);
    assert(damaged.state()==State::Incomplete && damaged.pending(p)==State::Failed);
}
void controls() {
    reset();
    auto& nvs=storage[space];
    const auto a=make(1,"Data.example",true);
    nvs_set_blob(&nvs,"pdp_owner",a.owner.bytes,32);
    Store vault(randomBytes);
    vault.begin(false);
    assert(vault.state()==State::Incomplete);
    PreferencesImage image;
    assert(image.capture() && !image.modemProfiles(4,true));
    vault.observe(make(1,"",false,1,2));
    assert(vault.state()==State::Incomplete);
    vault.observe(a);
    assert(vault.state()==State::None);
    const auto stable=storage;
    vault.observe(a);
    assert(storage==stable);
    const auto& sealed=nvs.at(tableName).second;
    assert(std::string(sealed.begin(),sealed.end()).find(a.apn)==std::string::npos);
    vault.incomplete(a.owner,1|2);
    assert(vault.state()==State::Incomplete);
    vault.observe(make(1,"",false,-1,2));
    assert(vault.state()==State::Incomplete);
    assert(image.capture() && !image.modemProfiles(4,true));
    Store reloaded(randomBytes);
    reloaded.begin(false);
    assert(reloaded.state()==State::Incomplete);
    reloaded.observe(a);
    assert(reloaded.state()==State::Incomplete);
    reloaded.observe(make(1,"",false,1));
    assert(reloaded.state()==State::None);
    reloaded.observe(make(2,"sim2.example",false,0,13));
    const auto current=storage;
    assert(image.capture() && image.modemProfiles(4,true) && image.modemProfiles(4));
    assert(!image.modemProfiles(3) && storage==current && !nvs.count(waitName));
    assert(image.replace() && image.matches());
    Store target(randomBytes);
    target.begin(true);
    assert(target.state()==State::Waiting);
    auto p=make(3);
    assert(target.pending(p)==State::Waiting && !same(p.owner,make(3).owner));
    const auto untouched=storage;
    target.progress(State::Mismatch); // Spurious completion with no matching SIM.
    assert(target.state()==State::Failed && storage==untouched);
    target.progress(State::Waiting);
    target.observe(make(3,"other.example"));
    target.observe(make(1,"unrelated.example"));
    p=make(1);
    assert(target.pending(p)==State::Waiting && p.apn==a.apn && p.ipv4 && p.ims==1 && p.mode==2);
    target.progress(State::Applying);
    assert(target.state()==State::Applying);
    target.progress(State::Failed);
    assert(target.state()==State::Failed);
    target.observe(make(1,"chosen.example",false),true);
    target.observe(make(3,"new.example"),true);
    p=make(1);
    assert(target.pending(p)==State::Waiting && p.apn=="chosen.example" && !p.ipv4 && p.mode==2);
    test::failWrite=true;
    target.progress(State::Applied);
    assert(target.state()==State::Failed);
    Store retry(randomBytes);
    retry.begin(false);
    assert(retry.state()==State::Waiting);
    p=make(1);
    assert(retry.pending(p)==State::Waiting && p.apn=="chosen.example");
    retry.progress(State::Applied);
    assert(retry.state()==State::Waiting);
    assert(retry.pending(p)==State::Waiting && p.apn=="chosen.example" && p.ims<0 && p.mode<0);
    retry.progress(State::Applied);
    assert(retry.state()==State::Waiting);
    p=make(2);
    assert(retry.pending(p)==State::Waiting && p.apn=="sim2.example" && p.ims==0 && p.mode==13);
    retry.progress(State::Mismatch);
    assert(retry.state()==State::Mismatch);
    Store done(randomBytes);
    done.begin(false);
    assert(done.pending(p)==State::Waiting && p.apn=="sim2.example" && p.ims<0 && p.mode<0);
    done.progress(State::Applied);
    assert(done.state()==State::None);
    const auto after=storage;
    assert(image.capture() && image.modemProfiles(4,true) && image.modemProfiles(4));
    assert(storage==after && image.replace());
    Store another(randomBytes);
    another.begin(true);
    p=make(3);
    assert(another.pending(p)==State::Waiting && p.apn=="new.example");
    const auto good=storage;
    for (auto k:{tableName,keyName}) {
        for (auto i:{size_t(0),good.at(space).at(k).second.size()-1}) {
            storage=good;
            storage[space][k].second[i]^=7;
            Store damaged(randomBytes);
            damaged.begin(false);
            assert(damaged.state()==State::Incomplete && damaged.pending(p)==State::Failed);
            assert(image.capture() && !image.modemProfiles(4,true) && !image.modemProfiles(4));
        }
    }
    storage=good;
    storage[space].erase(keyName);
    assert(image.capture() && !image.modemProfiles(4));
    storage=good;
    storage[space][waitName].second[0]=255;
    assert(image.capture() && !image.modemProfiles(4));
    storage=good;
    storage[space]["pdp_owner"].second[0]^=1;
    assert(image.capture() && !image.modemProfiles(4));
}
void limits() {
    reset();
    Book book;
    bool changed=false;
    for (auto p:{make(0,"data"),make(1,"ims"),make(1,"a\rAT"),make(1,"",true,1),
                make(1,"a",false,2),make(1,"a",false,-1,255-2),make(1,std::string(63,'x'))})
        assert(!book.merge(p,changed));
    for (unsigned i=1;i<=limit;++i)
        assert(book.merge(make(i,std::string(62,'x'),i&1,1,2),changed) && changed);
    assert(!book.merge(make(9,"extra"),changed));
    uint8_t key[32]{},nonce[12]{};
    std::string line;
    assert(book.seal(key,nonce,line) && line.size()==maxBytes-2*8*limit);
    Book opened;
    assert(opened.open(key,line) && opened.size()==limit && opened.mask()==255);
    Store empty(randomBytes);
    empty.begin(true);
    assert(empty.state()==State::Unavailable);
    auto p=make(1);
    assert(empty.pending(p)==State::Unavailable);
    test::failWrite=true;
    empty.observe(make(1,"write.failed"));
    assert(empty.state()==State::Incomplete);
    empty.observe(make(1,"write.failed"));
    assert(empty.state()==State::None);
    for (unsigned i=2;i<=limit;++i) empty.observe(make(i,"data.example"));
    const auto full=storage;
    p=make(9);
    assert(!empty.canRecord(p.owner) && empty.pending(p)==State::Failed);
    empty.observe(make(9,"",false,1,2));
    assert(storage==full && empty.canRecord(make(8).owner));
}
void operators() {
    reset();
    auto explicitChoice=[](unsigned sim,std::string plmn,int act=-1) {
        auto p=make(sim);
        p.operator_set=true;
        p.operator_plmn=std::move(plmn);
        p.operator_act=int8_t(act);
        return p;
    };
    auto a=explicitChoice(1,"00101",7);
    auto b=explicitChoice(2,"001001",0);
    auto automatic=explicitChoice(1,"");
    for (auto invalid:{explicitChoice(1,"",7),explicitChoice(1,"1234"),
                       explicitChoice(1,"0000001",0),explicitChoice(1,"1234x",3),
                       explicitChoice(1,"12345",8),explicitChoice(1,"12345",-2)})
        assert(!valid(invalid));
    auto bad=a;
    bad.operator_set=false;
    assert(!valid(bad));
    auto p=make(1);
    Store source(randomBytes);
    source.begin(false);
    source.observe(make(1,"data.example",false,1,13));
    source.observe(a,true);
    source.observe(b,true);
    source.observe(make(1,"data.example",false,1,38));
    const auto stable=storage;
    source.observe(a,true);
    assert(stable==storage);
    Store next(randomBytes);
    next.begin(false);
    assert(next.pending(p,true)==State::Waiting && p.operator_set && p.operator_plmn=="00101" &&
           p.operator_act==7 && p.mode==-1 && p.ims==-1 && p.apn.empty());
    next.progress(State::Applied);
    p=make(3);
    assert(next.pending(p)==State::None);
    p=make(2);
    assert(next.pending(p,true)==State::None && !p.operator_set && p.operator_plmn.empty());
    assert(next.savedGsm(p.owner)=="001001" && next.savedGsm(make(1).owner).empty());
    assert(next.savedGsm(make(3).owner).empty() && next.savedGsm({}).empty());
    assert(stable==storage);
    assert(next.pending(p)==State::Waiting && p.operator_plmn=="001001" && p.operator_act==0);
    next.progress(State::Applied);
    next.observe(automatic,true);
    p=make(1);
    assert(next.pending(p)==State::None);
    PreferencesImage image;
    assert(image.capture() && image.modemProfiles(5,true) && image.replace());
    Store restored(randomBytes);
    restored.begin(true);
    assert(restored.pending(p)==State::Waiting && p.operator_set && p.operator_plmn.empty() &&
           p.operator_act==-1 && p.mode==38 && p.ims==1 && p.apn=="data.example");
    restored.progress(State::Applied);
    p=make(2);
    assert(restored.pending(p,true)==State::Waiting && p.operator_plmn=="001001" && p.operator_act==0);
    assert(restored.savedGsm(p.owner).empty());
    restored.progress(State::Applied);
    restored.incomplete(p.owner,8);
    Store failed(randomBytes);
    failed.begin(false);
    assert(failed.state()==State::Incomplete && failed.pending(p)==State::Failed);
    failed.observe(make(2,"",false,1,2));
    assert(failed.state()==State::Incomplete);
    failed.observe(b,true);
    assert(failed.state()!=State::Incomplete && failed.pending(p)==State::Waiting);
    failed.progress(State::Applied);
    failed.observe(make(2,"retained.example",true),true);
    failed.observe(explicitChoice(2,"001001",3),true);
    auto unchanged=storage;
    assert(failed.pending(p,true)==State::Waiting && p.apn=="retained.example" &&
           p.ipv4 && !p.operator_set && p.operator_plmn.empty() && p.operator_act==-1);
    failed.progress(State::Applied);
    assert(failed.pending(p)==State::Waiting && p.operator_set && p.operator_act==3 &&
           p.operator_plmn=="001001" && p.apn=="retained.example" && unchanged==storage);

    // Both the six-digit PLMN variant and all eight maximum APNs fit.
    Book full;
    bool changed=false;
    for (unsigned i=1;i<=limit;++i) {
        auto v=explicitChoice(i,"012345",3);
        v.apn.assign(62,'x');
        assert(full.merge(v,changed) && changed);
    }
    uint8_t key[32]{},nonce[12]{};
    std::string line;
    assert(full.seal(key,nonce,line) && line.size()==maxBytes);
    Book reopened;
    std::string plain,broken;
    assert(jacce::fw::phonejournal::open(key,context,line,plain));
    plain.pop_back();
    ++nonce[0];
    assert(jacce::fw::phonejournal::seal(key,nonce,context,plain,broken));
    assert(!reopened.open(key,broken) && !reopened.size());
    assert(reopened.open(key,line) && reopened.size()==limit);
    for (size_t i=0;i<limit;++i)
        assert(reopened[i].operator_plmn=="012345" && reopened[i].operator_act==3);
}
void interruptions() {
    reset();
    const auto a=make(1,"old.example",false,1,2),b=make(2,"sim2.example");
    nvs_set_blob(&storage[space],"digest",a.owner.bytes,32);
    nvs_set_blob(&storage[space],"pdp_owner",a.owner.bytes,32);
    Store old(randomBytes);
    old.begin(false);
    assert(old.state()==State::Incomplete);
    old.observe(b);
    nvs_set_blob(&storage[space],"pdp_owner",b.owner.bytes,32);
    Store reboot(randomBytes);
    reboot.begin(false);
    assert(reboot.state()==State::Incomplete);
    reboot.observe(make(1,"old.example"));
    assert(reboot.state()==State::Incomplete);
    reboot.observe(make(1,"",false,1,2));
    assert(reboot.state()==State::None);
    PreferencesImage image;
    assert(image.capture() && image.modemProfiles(4,true) && image.replace());
    Store target(randomBytes);
    target.begin(true);
    auto p=make(1);
    assert(target.pending(p)==State::Waiting);
    const auto later=make(1,"new.example",true);
    test::failWrite=true;
    target.observe(later,true);
    assert(target.state()==State::Incomplete && target.pending(p)==State::Failed);
    Store retry(randomBytes);
    retry.begin(false);
    assert(retry.state()==State::Incomplete && retry.pending(p)==State::Failed);
    retry.observe(later,true);
    assert(retry.pending(p)==State::Waiting && p.apn==later.apn && p.ipv4 && p.ims==1 && p.mode==2);
}
}
int main() {
    automaticCapture();
    reattach();
    controls();
    limits();
    operators();
    interruptions();
    std::cout<<"PASS modem NVS, multi-SIM, APN, IPv4/IPv6, IMS, CNMP, dirty fields, stale reads, failed writes and interrupted restore\n";
}

#include "BackupPreferences.h"
#include <cassert>
#include <cstdio>

namespace {
using jacce::fw::backup::PreferencesImage;
namespace profiles=jacce::fw::profiles;
using test::storage;
using test::Blob;
constexpr size_t journalBytes=85;

void reset() {
    storage.clear();
    storage["jb_replay"];
    storage["jacce_ui"]["call_vol"]={NVS_TYPE_U8,Blob{3}};
    auto& owner=storage["jacce_auth"]["record"];
    owner={NVS_TYPE_BLOB,Blob(56,0)};
    std::memcpy(owner.second.data(),"BPC\1",4);
    test::pages=5;
    test::bounded=true;
    test::erases=0;
}

void padUntil(size_t remaining) {
    auto& foreign=storage["phy"];
    nvs_stats_t stats{};
    assert(nvs_get_stats("nvs",&stats)==ESP_OK && stats.available_entries>=remaining);
    for (size_t i=remaining;i<stats.available_entries;++i)
        foreign[std::to_string(i)]={NVS_TYPE_U8,Blob{7}};
    assert(nvs_get_stats("nvs",&stats)==ESP_OK && stats.available_entries==remaining);
}

void rollback() {
    reset();
    PreferencesImage original,target;
    storage["jacce_new"]["blob"]={NVS_TYPE_BLOB,Blob(2048,5)};
    assert(target.capture());
    storage.erase("jacce_new");
    storage["jacce_ui"]["name"]={NVS_TYPE_STR,Blob(3800,'x')};
    storage["jacce_ui"]["name"].second.back()=0;
    assert(original.capture());
    // At the admission boundary the rollback still has to fit with an
    // existing journal and a newly allocated, permanent namespace ID.
    padUntil(14);
    const auto protectedData=storage.at("phy");
    assert(target.fitsRestore(journalBytes));
    auto* journal=&storage.at("jb_replay");
    uint8_t bytes[journalBytes]{};
    assert(nvs_set_blob(journal,"state",bytes,sizeof bytes)==ESP_OK);
    test::failWrite=true;
    assert(!target.replace() && test::erases && !test::failWrite);
    assert(storage.at("jacce_new").empty() && storage.at("jacce_ui").empty());
    assert(original.replace() && original.matches());
    ++bytes[0];
    assert(nvs_set_blob(journal,"state",bytes,sizeof bytes)==ESP_OK);
    assert(storage.at("phy")==protectedData);
}

void capacity() {
    reset();
    PreferencesImage image;
    // Both variable-length records need a partial last 32-byte slot. An
    // empty namespace is still allocated even after all its keys are gone.
    const auto old=storage;
    storage["jacce_ui"]["name"]={NVS_TYPE_STR,Blob(33,'a')};
    storage["jacce_ui"]["name"].second.back()=0;
    storage["jacce_extra"]["opaque"]={NVS_TYPE_BLOB,Blob(33,8)};
    assert(image.capture());
    storage=old;
    assert(image.fitsRestore(journalBytes));
    test::failStats=true;
    assert(!image.fitsRestore(journalBytes));
    test::failStats=false;
    test::failCount=true;
    assert(!image.fitsRestore(journalBytes));
    test::failCount=false;
    assert(storage==old && !test::erases);
    // Leave space for the values alone but not both transaction states.
    for (unsigned i=0;i<478;++i)
        storage["phy"][std::to_string(i)]={NVS_TYPE_U8,Blob{7}};
    const auto full=storage;
    assert(!image.fitsRestore(journalBytes) && storage==full && !test::erases);
    test::pages=6;
    assert(image.fitsRestore(journalBytes));
    assert(image.replace() && image.matches() && storage.at("phy")==full.at("phy"));

    reset();
    // A heavily used target may still fit because live owned keys can be
    // reclaimed. Do not charge the reserved GC page twice.
    test::pages=3;
    storage["jacce_ui"]["big"]={NVS_TYPE_BLOB,Blob(6600,1)};
    assert(image.capture() && image.fitsRestore(journalBytes));
    storage["phy"]=std::move(storage.at("jacce_ui"));
    storage.erase("jacce_ui");
    assert(!image.fitsRestore(journalBytes));

    reset();
    storage["jacce_new"]["x"]={NVS_TYPE_U8,Blob{0}};
    assert(image.capture());
    storage.erase("jacce_new");
    for (unsigned i=0;i<251;++i) storage["n"+std::to_string(i)];
    assert(storage.size()==254 && !image.fitsRestore(journalBytes));
    storage.erase("n0");
    assert(image.fitsRestore(journalBytes));
    storage["jacce_new"];
    assert(image.fitsRestore(journalBytes)); // namespace already allocated
    storage.erase("jb_replay");
    storage["n0"];
    assert(!image.fitsRestore(journalBytes));
}

void apnMask() {
    reset();
    PreferencesImage image;
    auto& sim=storage[profiles::space];
    auto check=[&](bool good) {
        assert(image.capture() && image.modemProfiles(4)==good);
        assert(image.capture() && image.modemProfiles(4,true)==good);
        assert(!image.modemProfiles(3));
    };
    sim["air_apn"]={NVS_TYPE_U8,Blob{0}};
    check(false);
    profiles::Book book;
    profiles::NetworkProfile p;
    p.owner.bytes[1]=1;
    p.apn="internet.example";
    bool changed=false;
    assert(book.merge(p,changed) && changed);
    p.owner.bytes[1]=2;
    p.apn.clear();
    p.mode=2;
    assert(book.merge(p,changed) && changed);
    uint8_t key[32]{},nonce[12]{};
    std::string line;
    assert(book.seal(key,nonce,line));
    sim[profiles::keyName]={NVS_TYPE_BLOB,Blob(32,0)};
    sim[profiles::tableName]={NVS_TYPE_BLOB,Blob(line.begin(),line.end())};
    sim[profiles::waitName]={NVS_TYPE_U8,Blob{3}};
    sim.erase("air_apn");
    check(true); // JBK4 permits this key to be absent.
    padUntil(21);
    assert(!image.fitsRestore(journalBytes)); // one more slot on first boot
    storage["phy"].erase("21");
    assert(image.fitsRestore(journalBytes));
    sim["air_apn"]={NVS_TYPE_U8,Blob{1}};
    check(true);
    assert(image.fitsRestore(journalBytes)); // already accounted for
    sim["air_apn"]={NVS_TYPE_U8,Blob{0}};
    check(true);
    sim["air_apn"]={NVS_TYPE_U8,Blob{2}};
    check(false); // SIM 2 only has a radio mode
    sim["air_apn"]={NVS_TYPE_U8,Blob{4}};
    check(false);
    sim["air_apn"]={NVS_TYPE_I8,Blob{1}};
    check(false);
}
}

int main() {
    capacity();
    rollback();
    apnMask();
    std::puts("PASS NVS capacity, rollback, protected namespaces, journal reserve and APN selection mask");
}

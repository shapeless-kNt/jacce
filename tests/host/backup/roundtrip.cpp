#include "BackupTransaction.h"
#include "CallVolume.h"
#include "ModemProfileStore.h"
#include "PasscodeKdf.h"
#include "PasscodePolicy.h"
#include <mbedtls/pkcs5.h>
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>

#ifdef NDEBUG
#error Assertions required
#endif
using namespace jacce::fw::backup;
namespace fs=std::filesystem;
using test::storage;
using test::Blob;
static_assert(std::string_view(JACCE_BACKUP_SD_ROOT)=="sd");

namespace {
struct Device {
    Layout layout{0x10000,0x400000,0x810000,LegacyBytes};
    Blob flash=Blob(LegacyBytes);
    Journal pending;
    int failAt=-1, writes=0;
    bool disturb=false, marker=false, failClean=false, failTree=false;
    static void tick(size_t) {}
    static bool saveCard(Writer& out) { return sd::save(out); }
    static bool random(uint8_t* p,size_t n) {
        static uint8_t seed=71;
        while (n--) *p++=seed++;
        return true;
    }
    bool read(size_t offset,void* p,size_t n) {
        if (failTree) return false;
        assert(offset+n<=flash.size());
        std::memcpy(p,flash.data()+offset,n);
        return true;
    }
    bool load(size_t offset,uint8_t* p) {
        assert(offset+Sector<=flash.size());
        std::memcpy(p,flash.data()+offset,Sector);
        return true;
    }
    bool store(size_t offset,const uint8_t* p) {
        assert(offset+Sector<=flash.size());
        std::memset(flash.data()+offset,0xff,Sector);
        if (writes++==failAt) return false;
        std::memcpy(flash.data()+offset,p,Sector);
        if (disturb && offset+Sector==flash.size()) {
            flash[3]^=8;
            disturb=false;
        }
        return true;
    }
    bool persist(Journal& j,Step step) {
        j.step=step; pending=j; marker=true;
        return true;
    }
    bool clear() {
        if (failClean) return false;
        marker=false;
        return true;
    }
};
using Job=Transaction<Device>;
void writeFile(const fs::path& path,const std::string& data) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path,std::ios::binary);
    out.write(data.data(),data.size());
    out.close();
    assert(out);
}
std::string readFile(const char* path) {
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    assert(in);
    std::string s(size_t(in.tellg()),'\0');
    in.seekg(0);
    in.read(s.data(),s.size());
    assert(in);
    return s;
}
struct Memory : Writer,Reader {
    Blob data;
    size_t pos=0,limit=SIZE_MAX;
    bool write(const void* p,size_t n) override {
        if (data.size()+n>limit) return false;
        auto* b=static_cast<const uint8_t*>(p);
        data.insert(data.end(),b,b+n);
        return true;
    }
    bool read(void* p,size_t n) override {
        if (n>data.size()-pos) return false;
        if (n) std::memcpy(p,data.data()+pos,n);
        pos+=n;
        return true;
    }
};
void frames(const Header& h,const Secret& key) {
    for (size_t n: {0,1,16383,16384,16385,32768,100000}) {
        Memory m;
        Buffers b;
        Blob src(n),out(n);
        Device::random(src.data(),n);
        Encoder encoder(m,b,h,key);
        assert(encoder.write(src.data(),n) && encoder.finish() && !encoder.finish());
        auto valid=[&] {
            m.pos=0;
            Header header;
            if (!m.read(&header,sizeof header)) return false;
            Decoder decoder(m,b,header,key);
            return decoder.read(out.data(),n) && decoder.finish() && m.pos==m.data.size();
        };
        assert(valid() && src==out);
        for (auto i: {size_t(0),size_t(15),size_t(32),size_t(36),m.data.size()-1}) {
            m.data[i]^=1; assert(!valid()); m.data[i]^=1;
        }
        m.data.push_back(1); assert(!valid()); m.data.pop_back();
        if (n>=32768) {
            auto a=m.data.begin()+sizeof(Header);
            std::swap_ranges(a,a+16404,a+16404);
            assert(!valid());
        }
        if (n<=1) while (!m.data.empty()) { m.data.pop_back(); assert(!valid()); }
        Memory full;
        full.limit=40;
        Encoder failed(full,b,h,key);
        assert(!failed.write(src.data(),n) || !failed.finish());
    }
}

void sample() {
    test::storage.clear();
    // Include all application namespaces in every migration. The separate
    // source inventory test also flags any new storage owner for review.
    for (auto ns: {"jacce_alarm","jacce_alerts","jacce_apps","jacce_auth","jacce_gps",
                  "jacce_id","jacce_lte","jacce_motion","jacce_msg","jacce_net","jacce_phone",
                  "jacce_pwr","jacce_rec","jacce_rrc","jacce_scores","jacce_sim","jacce_traffic",
                  "jacce_ui","jacce_wifi","nimble_bond"})
        nvs_set_str(&storage[ns],"sentinel",ns);
    auto& ui=storage["jacce_ui"];
    nvs_set_u8(&ui,"kbdlight",1);
    nvs_set_u8(&ui,"call_vol",2);
    nvs_set_i8(&ui,"volume",-10);
    nvs_set_u16(&ui,"a",60000);
    nvs_set_i16(&ui,"b",-30000);
    nvs_set_u32(&ui,"c",0xaabbccdd);
    nvs_set_i32(&ui,"d",-440011);
    nvs_set_u64(&ui,"e",0xf123456789abcdefULL);
    nvs_set_i64(&ui,"f",-44001133336666LL);
    nvs_set_str(&ui,"empty","");
    nvs_set_str(&storage["jacce_net"],"l_pass","secret-lora-passphrase");
    nvs_set_str(&storage["jacce_net"],"g_wifi","test gateway");
    nvs_set_str(&storage["jacce_new"],"future_key","new settings");
    nvs_set_str(&storage["jacce_apps"],"book",std::string(3788,'?').c_str());
    auto& auth=storage["jacce_auth"]["record"];
    auth={NVS_TYPE_BLOB,Blob(56,44)};
    std::memcpy(auth.second.data(),"BPC\1",4);
    storage["nimble_bond"]["keys"]={NVS_TYPE_BLOB,Blob{0,1,0,9}};
    storage["jacce_phone"]["journalkey"]={NVS_TYPE_BLOB,Blob(32,241)};
    storage["jacce_rec"]["key"]={NVS_TYPE_BLOB,Blob(32,43)};
    for (auto ns: {"phy","jb_replay","jacce_btguard","jacce_bb","jacce_boot"})
        nvs_set_u8(&storage[ns],"private",1);

    PreferencesImage image;
    Memory m;
    assert(image.capture() && image.write(m));
    assert(image.read(m));
    for (size_t i: {size_t(3),size_t(4),size_t(36),size_t(38)}) {
        m.pos=0;
        m.data[i]^=0xff;
        assert(!image.read(m));
        m.data[i]^=0xff;
    }
    auto tmp=storage["jacce_auth"];
    storage.erase("jacce_auth");
    assert(!image.capture());
    storage["jacce_auth"]=tmp;
}

void makeVolume(Device& d) {
    fs::create_directories("sd");
    Scratch scratch;
    Secret k;
    Device::random(k.bytes,32);
    assert(scratch.begin(d.flash.size(),k,Device::tick));
    Volume v;
    assert(v.create(scratch,d.flash.size()));
    auto* lfs=&v.get();
    for (auto path:{"/config","/identity","/transport","/.internal1","/empty"})
        assert(lfs_mkdir(lfs,path)==0);
    auto put=[&](const char* path,const std::string& data) {
        lfs_file_t f{};
        assert(lfs_file_open(lfs,&f,path,LFS_O_WRONLY|LFS_O_CREAT|LFS_O_EXCL)==0);
        assert(lfs_file_write(lfs,&f,data.data(),data.size())==int(data.size()));
        assert(lfs_file_close(lfs,&f)==0);
        const uint64_t stamp=1830221923;
        assert(lfs_setattr(lfs,path,'t',&stamp,sizeof stamp)==0);
    };
    put("/config/user.json",R"({"radio_region":1,"lora_freq":868125000,"lora_sf":11,"lora_bw":125000,"lora_cr":5,"lora_txp":14,"lora_pre":17,"lora_on":true,"announce_int":30,"future_key":42})");
    put("/identity/identity.key","private-key-test");
    put("/.jacce-backup.state",std::string(4099,0));
    put("/transport/rrc_resume.bin",std::string(87240,'Q'));
    put("/.internal1/pending",std::string(98000,'K'));
    put("/empty/file","");
    assert(v.close() && scratch.sync() && scratch.read(0,d.flash.data(),d.flash.size()) && scratch.close());
}

Blob treeBytes(Device& d) {
    Tree tree;
    Volume v;
    Memory result;
    assert(v.open(d,d.flash.size()) && tree.save(v.get(),result) && v.close());
    return std::move(result.data);
}

void validateSchema(Device& d) {
    PortableVolume v;
    Memory m;
    uint8_t sector[Sector];
    assert(v.save(d,m) && m.data.size()<256*1024);
    assert(!v.read(d,6,m,nullptr,sector));
    auto valid=[&] {
        m.pos=0;
        return v.read(d,5,m,nullptr,sector) && m.pos==m.data.size();
    };
    assert(valid());
    // Test the plaintext schema as an independent layer after GCM, including
    // a future incompatible revision and altered file bytes or tree digest.
    for (size_t pos: {size_t(0),size_t(3),m.data.size()/2,m.data.size()-40,m.data.size()-1}) {
        m.data[pos]^=1;
        assert(!valid());
        m.data[pos]^=1;
    }
    assert(valid());
    std::cout<<"PASS JBK5 logical tree only, version, file contents and digest\n";
}

// Define each archive payload independently of the JBK5 writer.
std::string legacyImage(Device& d,Header& h,const Secret& key) {
    assert(h.format[3]>=1 && h.format[3]<=4);
    Device::random(h.prefix,8);
    Buffers b;
    Memory bytes;
    Encoder encoder(bytes,b,h,key);
    PreferencesImage prefs;
    assert(prefs.capture() && prefs.write(encoder));
    if (h.format[3]==2) {
        Manifest m;
        m.appBytes=0x400000;
        m.dataBytes=LegacyBytes;
        assert(encoder.write(&m,sizeof m));
    }
    if (h.format[3]<=2) assert(encoder.write(d.flash.data(),d.flash.size()));
    if (!h.legacy()) {
        const auto files=treeBytes(d);
        uint8_t digest[32];
        assert(!mbedtls_sha256(files.data(),files.size(),digest,0));
        assert(encoder.write(files.data(),files.size()) && encoder.write(digest,sizeof digest));
    }
    assert(d.saveCard(encoder) && encoder.finish());
    return std::string(bytes.data.begin(),bytes.data.end());
}

// App sizes, offsets and data sizes vary independently. Include an app
// after data and a populated destination beyond the 16 MiB boundary.
constexpr Layout targets[]={
    {0x10000,0x800000,0x810000,0x7f0000},
    {0x10000,0x800000,0x910000,0x6f0000},
    {0x10000,0x800000,0x1010000,0xbf0000},
    {0x20000,0x581000,0x5a1000,0x270000},
    {0x810000,0xc00000,0x10000,0x800000},
    {0x10000,0x2000000,0x2010000,0x1100000}
};
void checkLayout() {
    assert((Layout{0x10000,0xffff0000u-2*Sector,0xffffe000,2*Sector}.valid()));
    for (auto bad:{Layout{0x10000,0,0x810000,LegacyBytes},
                   Layout{0x10001,0x400000,0x810000,LegacyBytes},
                   Layout{0x10000,0x400001,0x810000,LegacyBytes},
                   Layout{0x10000,0xffff0000u,0x810000,LegacyBytes},
                   Layout{0x20000,0xffff0000u,0x10000,2*Sector},
                   Layout{0x10000,0x400000,0xfffff000,2*Sector},
                   Layout{0x10000,0x400000,0x810001,LegacyBytes}})
        assert(!bad.valid());
    Manifest old;
    old.appBytes=0x2000000;
    old.dataBytes=0x1100000;
    assert(old.valid());
    ++old.appBytes;
    assert(!old.valid());
}

void migrate(Device& d,Header h,const Secret& key,const std::string& good) {
    const auto original=treeBytes(d);
    const auto expected=storage;
    Header versions[5]={h,h,h,h,h};
    std::string files[5]={good};
    for (size_t i=1;i<5;++i) {
        versions[i].format[3]=uint8_t(5-i);
        files[i]=legacyImage(d,versions[i],key);
    }
    for (size_t i=0;i<5;i++) {
        const auto& file=files[i];
        const auto& header=versions[i];
        const char* path=i ? legacyArchive : archive;
        if (i==1) assert(fs::remove(archive));
        writeFile(path,file);
        assert(!std::strcmp(selectedArchive(),path));
        for (auto target:targets) {
            assert(target.valid());
            d.layout=target;
            d.flash.assign(target.dataBytes,0x42);
            d.writes=0;
            d.failAt=1;
            for (auto& ns:storage) ns.second.erase("sentinel");
            nvs_set_u8(&storage["jacce_ui"],"kbdlight",0);
            const auto before=storage;
            auto job=std::make_unique<Job>(d);
            Journal j;
            assert(job->verify(path,header,key) && job->stage(header,key,j));
            assert(d.writes==0 && storage==before && !fs::exists("sd/JCLFS.TMP") &&
                !fs::exists("sd/JCLFSOLD.TMP"));
            // Never install a replay against a changed partition map, even
            // when the new destination has exactly the same capacity.
            d.layout.dataBase+=Sector;
            assert(!job->install(j) && !d.marker && storage==before);
            d.layout=target;
            assert(!job->install(j) && d.marker && d.pending.step==Step::Install);
            job=std::make_unique<Job>(d);
            d.layout.dataBase+=Sector;
            assert(!job->resume(d.pending) && d.writes==2);
            d.layout=target;
            d.failAt=-1;
            assert(job->resume(d.pending) && !d.marker && storage==expected && treeBytes(d)==original);
            assert(readFile(path)==file && readFile("sd/Music/song")=="not managed");
            std::cout<<"PASS JBK"<<int(header.format[3])<<" 4 MiB -> "<<target.appBytes/1024<<" KiB, data "<<target.dataBytes
                     <<" bytes, identical files/attributes, interrupted install and layout binding\n";
        }
        d.layout={0x10000,0x800000,0x810000,16*Sector};
        d.flash.assign(d.layout.dataBytes,0x55);
        const auto untouched=d.flash;
        Job job(d);
        Journal j;
        d.writes=0;
        assert(job.verify(path,header,key) && !job.stage(header,key,j) && job.conversionFailed());
        assert(!d.marker && d.flash==untouched && !d.writes && storage==expected &&
               readFile(path)==file && !fs::exists(staging) && !fs::exists("sd/JCLFS.TMP") &&
               !fs::exists("sd/JCLFSOLD.TMP"));
        d.layout.dataBase=0x800000; // overlaps the end of the app
        assert(!job.verify(path,header,key) && !job.stage(header,key,j) && !d.writes);
        std::cout<<"PASS undersized or overlapping target refused without changing data\n";
    }
    writeFile(archive,good);
    assert(!std::strcmp(selectedArchive(),archive) && readFile(legacyArchive)==files[4]);
}

void modemMigration(const Secret& key) {
    namespace profiles=jacce::fw::profiles;
    using jacce::fw::CallVolume;
    using State=jacce::modem::ProfileState;
    struct UiPreferences {
        bool isKey(const char* name) { return storage["jacce_ui"].count(name); }
        uint8_t getUChar(const char* name,uint8_t fallback) {
            uint8_t value;
            return nvs_get_u8(&storage["jacce_ui"],name,&value)==ESP_OK ? value : fallback;
        }
        size_t putUChar(const char* name,uint8_t value) {
            return nvs_set_u8(&storage["jacce_ui"],name,value)==ESP_OK ? 1 : 0;
        }
    } ui;
    sample();
    auto d=std::make_unique<Device>();
    makeVolume(*d);
    auto job=std::make_unique<Job>(*d);
    Header header;
    Device::random(header.salt,16);
    Device::random(header.prefix,8);
    profiles::Store source(Device::random);
    source.begin(false);
    jacce::modem::NetworkProfile a;
    a.owner.bytes[0]=44;
    a.apn="manual.backup.example"; a.ipv4=true; a.ims=1; a.mode=38;
    a.operator_set=true; a.operator_plmn="001001"; a.operator_act=7;
    nvs_set_blob(&storage["jacce_sim"],"pdp_owner",a.owner.bytes,32);
    storage["jacce_ui"].erase("call_vol");
    // No call and no user volume or APN action in this firmware.
    CallVolume initial;
    initial.load(ui);
    assert(!initial.hasPreference() && source.capture(a));
    assert(!job->save(header,key));
    assert(initial.observedIdle(3) && initial.sync(ui));
    assert(job->save(header,key) && job->verify(part,header,key) && publish());
    const auto file=readFile(archive);
    assert(file.find(a.apn)==file.npos && !storage.at("jacce_sim").count("air_wait"));
    const auto expected=treeBytes(*d);
    for (auto target:targets) {
        d->layout=target;
        d->flash.assign(target.dataBytes,0x42);
        storage.erase("jacce_sim");
        storage["jacce_ui"].erase("call_vol");
        d->writes=0; d->failAt=1;
        Journal j;
        assert(job->verify(archive,header,key) && job->stage(header,key,j));
        assert(!job->install(j) && d->pending.step==Step::Install);
        job=std::make_unique<Job>(*d);
        d->failAt=-1;
        assert(job->resume(d->pending) && !d->marker);
        assert(treeBytes(*d)==expected && readFile(archive)==file);
        profiles::Store restored(Device::random);
        restored.begin(true);
        assert(restored.state()==State::Waiting);
        jacce::modem::NetworkProfile p;
        p.owner=a.owner;
        assert(restored.pending(p)==State::Waiting && p.apn==a.apn && p.ipv4 &&
               p.ims==1 && p.mode==a.mode && profiles::same(a.owner,p.owner) &&
               p.operator_set && p.operator_plmn==a.operator_plmn && p.operator_act==a.operator_act);
        uint8_t level=0;
        assert(nvs_get_u8(&storage["jacce_ui"],"call_vol",&level)==0 && level==3);
        CallVolume targetVolume;
        targetVolume.load(ui);
        assert(!targetVolume.observedIdle(1) && targetVolume.sync(ui));
        assert(targetVolume.reported(1,true)==3);
        restored.progress(State::Applied);
        assert(restored.state()==State::Applied);
    }
    // Back up again from the largest layout, then migrate back. This
    // exercises the actual writer on a different geometry and a new key.
    Header second;
    Secret newKey;
    Device::random(second.salt,16);
    Device::random(second.prefix,8);
    Device::random(newKey.bytes,32);
    const auto settings=storage;
    assert(job->save(second,newKey) && job->verify(part,second,newKey) && publish());
    assert(storage==settings);
    assert(!job->verify(archive,second,key) && readFile(archive)!=file);
    d->layout={0x10000,0x400000,0x810000,LegacyBytes};
    d->flash.assign(LegacyBytes,0);
    storage.erase("jacce_sim");
    storage["jacce_ui"].erase("call_vol");
    Journal replay;
    assert(job->stage(second,newKey,replay) && job->install(replay));
    // Export deliberately re-arms every imported SIM, without changing
    // the sender. Consume the receipt as on-device before comparing.
    assert(!d->marker && treeBytes(*d)==expected);
    profiles::Store returned(Device::random);
    returned.begin(true);
    jacce::modem::NetworkProfile again;
    again.owner=a.owner;
    assert(returned.pending(again)==State::Waiting && again.apn==a.apn && again.ipv4);
    assert(again.operator_set && again.operator_plmn==a.operator_plmn && again.operator_act==7);
    returned.progress(State::Applied);
    assert(returned.state()==State::Applied && storage==settings);
    std::cout<<"PASS JBK5 modem profiles and volume across six layouts, interrupted installs and 32 -> 4 MiB\n";
}

void checkFullNvs(Job& job,Device& d,Journal& journal) {
    const auto before=storage;
    test::bounded=true;
    nvs_stats_t stats{};
    assert(nvs_get_stats("nvs",&stats)==ESP_OK && stats.available_entries>12);
    for (size_t i=12;i<stats.available_entries;++i)
        storage["phy"]["pad"+std::to_string(i)]={NVS_TYPE_U8,Blob{7}};
    const auto full=storage;
    const auto erases=test::erases;
    assert(!job.install(journal) && !d.marker && d.writes==0);
    assert(test::erases==erases && storage==full);
    storage=before;
    test::bounded=false;
    std::cout<<"PASS insufficient NVS space refused before journal and namespace erase\n";
}

// Read raw bytes with an independent file reader, then inspect the
// authenticated plaintext before parsing it as a configuration.
void checkText(const std::string& good,const Header& expected,const Secret& key) {
    auto printable=[](unsigned char c) { return c=='\n' || (c>=32 && c<=126); };
    assert(good.find(textHeader)==0 && good.back()=='\n');
    assert(std::all_of(good.begin(),good.end(),printable));
    assert(good.find("[preferences]")==good.npos && good.find("Test-593921")==good.npos);
    FileStream file;
    Header h;
    assert(file.open(archive) && file.read(&h,sizeof h) && !std::memcmp(&h,&expected,sizeof h));
    Buffers b;
    Decoder decrypted(file,b,h,key);
    std::string content;
    char c;
    while (decrypted.read(&c,1)) content+=c;
    assert(std::all_of(content.begin(),content.end(),printable));
    assert(content.find(preferences)==0 && content.find(internalFiles)!=content.npos &&
           content.find(cardFiles)!=content.npos && content.find(endText)==content.size()-std::strlen(endText));
    // Exercise fragmented reads, canonical padding, invalid alphabets, bad
    // lengths, embedded NULs and truncation at every byte of a small record.
    for (size_t n:{1u,2u,3u,17u,3071u,3072u,3073u,14031u}) {
        Memory wire;
        TextStream encoder;
        Blob data(n), restored(n);
        Device::random(data.data(),n);
        assert(encoder.begin(nullptr,&wire) && encoder.write(data.data(),1) &&
               encoder.write(data.data()+1,n-1) && encoder.section(endText));
        auto valid=[&] {
            TextStream decoder;
            wire.pos=0;
            return decoder.begin(&wire,nullptr) && decoder.read(restored.data(),n-1) &&
                   decoder.read(restored.data()+n-1,1) && decoder.section(endText) && data==restored;
        };
        assert(valid());
        if (n==1) {
            wire.data[5]='B'; // noncanonical pad bits
            assert(!valid());
        }
        if (n==17) {
            for (auto& ch:wire.data) {
                const auto saved=ch;
                ch=0;
                assert(!valid());
                ch=saved;
            }
            while (!wire.data.empty()) { wire.data.pop_back(); assert(!valid()); }
        }
    }
    std::cout<<"PASS JBK5 encrypted ASCII text, decrypted sections, line boundaries and invalid Base64\n";
}

void transaction() {
    Header h;
    Device::random(h.salt,16);
    Device::random(h.prefix,8);
    Secret key,reference,wrong;
    const uint8_t pass[]="Test-593921";
    jacce::security::ShaPrf prf(pass,sizeof(pass)-1);
    assert(jacce::security::pbkdf2Block(prf,h.salt,jacce::security::kIterations,key.bytes,[]{}));
    assert(mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256,pass,sizeof(pass)-1,h.salt,16,600000,32,reference.bytes)==0);
    assert(!std::memcmp(key.bytes,reference.bytes,32));
    frames(h,key);
    std::cout<<"PASS real PBKDF2, AES-GCM, boundaries, short writes, truncation, tamper, reordering\n";
    sample();
    auto expected=storage;
    auto d=std::make_unique<Device>();
    auto job=std::make_unique<Job>(*d);
    makeVolume(*d);
    const auto original=d->flash, files=treeBytes(*d);
    const std::string sms=std::string("SMS-test-") + std::string(72000,'q');
    writeFile("sd/jacce/sms/in.v1",sms);
    writeFile("sd/jacce/messages/a","LXMF");
    writeFile("sd/Voice/memo.bin","Voice1");
    writeFile("sd/.jacce051/log","irc,ssh,espnow,bt");
    writeFile("sd/Music/song","not managed");
    assert(recoverArchive() && job->save(h,key) && job->verify(part,h,key) && publish());
    const auto good=readFile(archive);
    assert(good.find("SMS-test-")==std::string::npos && good.find("secret-lora-passphrase")==std::string::npos &&
           good.find("private-key-test")==std::string::npos && good.find("rrc_resume.bin")==std::string::npos);
    assert(!job->verify(archive,h,wrong));
    checkText(good,h,key);
    validateSchema(*d);
    d->failTree=true;
    assert(!job->save(h,key) && !fs::exists(part) && readFile(archive)==good);
    d->failTree=false;
    {
        FileStream unfinished;
        assert(unfinished.open(part,true));
    }
    assert(!fs::exists(part));
    writeFile(part,"unrelated");
    {
        FileStream conflict;
        assert(!conflict.open(part,true));
    }
    assert(!recoverArchive() && readFile(part)=="unrelated");
    fs::remove(part);
    assert(job->save(h,key) && fs::exists(part));
    assert(recoverArchive() && !fs::exists(part));
    fs::rename(archive,previous);
    assert(recoverArchive() && readFile(archive)==good);
    auto bad=good;
    for (auto i: {size_t(0),size_t(2300),good.size()/2,good.size()-45000,good.size()-22,good.size()-1}) {
        bad[i]^=4; writeFile(archive,bad); assert(!job->verify(archive,h,key)); bad[i]^=4;
    }
    writeFile(archive,good+"!"); assert(!job->verify(archive,h,key));
    writeFile(archive,good.substr(0,good.size()-1)); assert(!job->verify(archive,h,key));
    writeFile(archive,good);
    assert(d->writes==0 && storage==expected && d->flash==original);
    std::cout<<"PASS NVS types, unknown fields, wrong key, invalid archive, publication recovery\n";
    for (auto ns: {"phy","jb_replay","jacce_btguard","jacce_bb","jacce_boot"}) {
        nvs_set_u8(&storage[ns],"private",5);
        expected[ns]=storage[ns];
    }
    nvs_set_u8(&storage["jacce_ui"],"kbdlight",0);
    nvs_set_str(&storage["jacce_net"],"l_pass","modified");
    storage["jacce_auth"]["record"].second[17]^=1;
    nvs_set_str(&storage["jacce_ui"],"extraneous","must disappear");
    const auto other=storage;
    for (auto& b:d->flash) b^=42;
    writeFile("sd/jacce/sms/in.v1","modified");
    writeFile("sd/jacce/new","stale");
    writeFile("sd/.jacce051/log","changed");
    Journal j;
    assert(job->verify(archive,h,key) && job->stage(h,key,j));
    checkFullNvs(*job,*d,j);
    test::failWrite=true;
    assert(!job->install(j) && d->marker && d->pending.step==Step::Undo && d->writes==0);
    job=std::make_unique<Job>(*d);
    assert(job->resume(d->pending) && !d->marker && storage==other && readFile("sd/jacce/sms/in.v1")=="modified");
    std::cout<<"PASS failed NVS write, reboot, undo before any LittleFS erase\n";
    assert(job->stage(h,key,j));
    d->failAt=931;
    assert(!job->install(j) && d->marker && d->pending.step==Step::Install);
    job=std::make_unique<Job>(*d);
    const auto interrupted=d->flash;
    auto copy=readFile(staging);
    auto faulty=copy; faulty.back()^=4;
    writeFile(staging,faulty);
    assert(!job->resume(d->pending) && interrupted==d->flash);
    writeFile(staging,copy);
    // Simulate drift after the NVS commit and a silent change to an already
    // read-back sector during a later erase. Cleanup must not yet start.
    storage["jacce_ui"].erase("kbdlight");
    nvs_set_u8(&storage["jacce_ui"],"extra",42);
    d->disturb=true;
    assert(!job->resume(d->pending) && !d->disturb && d->pending.step==Step::Install);
    assert(storage==expected && d->marker);
    job=std::make_unique<Job>(*d);
    d->failClean=true;
    assert(!job->resume(d->pending) && d->pending.step==Step::Cleanup && d->marker);
    d->failClean=false;
    assert(job->resume(d->pending) && !d->marker);
    assert(treeBytes(*d)==files && storage==expected && !fs::exists(staging));
    assert(!fs::exists("sd/jacce/new") && readFile("sd/jacce/sms/in.v1")==sms);
    assert(readFile("sd/Voice/memo.bin")=="Voice1" && readFile("sd/Music/song")=="not managed");
    assert(readFile("sd/.jacce051/log")=="irc,ssh,espnow,bt" && readFile(archive)==good);
    std::cout<<"PASS interrupted flash sector, altered replay, NVS drift, late sector corruption, cleanup retry, identical data\n";
    checkLayout();
    migrate(*d,h,key,good);
    modemMigration(key);
}
}
int main() {
    char dir[]="/tmp/jacce-integration-XXXXXX";
    const auto from=fs::current_path();
    assert(mkdtemp(dir));
    fs::current_path(dir);
    transaction();
    fs::current_path(from);
    fs::remove_all(dir);
}

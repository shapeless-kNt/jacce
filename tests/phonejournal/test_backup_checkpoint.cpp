// Use the production AES-GCM journal implementation with the fixture's
// temporary flash, card and NVS in place of hardware.
#include "app/PhoneJournal.cpp"
#include "app/BackupState.h"
#include <cassert>
#include <cstdio>

// Exercise the exact build binding and NVS handoff without the modem.
struct AppDescription { uint8_t app_elf_sha256[32]{}; };
static AppDescription image;
static const AppDescription* esp_app_get_description() { return &image; }
static std::map<std::string,std::string> recordingNvs;
static unsigned policyWrites=0;
struct Preferences {
    bool readOnly=true;
    bool begin(const char* ns,bool ro) {
        assert(!std::strcmp(ns,"jacce_rec"));
        readOnly=ro;
        return !ro || !recordingNvs.empty();
    }
    bool isKey(const char* key) { return recordingNvs.count(key)!=0; }
    size_t getBytes(const char* key,void* out,size_t n) {
        if (!isKey(key) || recordingNvs.at(key).size()!=n) return 0;
        std::memcpy(out,recordingNvs.at(key).data(),n);
        return n;
    }
    size_t putBytes(const char* key,const void* bytes,size_t n) {
        assert(!readOnly);
        if (failWrite) return 0;
        recordingNvs[key].assign(static_cast<const char*>(bytes),n);
        return n;
    }
    std::string getString(const char* key,const char* fallback) {
        return isKey(key)?recordingNvs.at(key):fallback;
    }
    size_t putString(const char* key,const char* text) {
        ++policyWrites;
        return putBytes(key,text,std::strlen(text));
    }
};
#define JACCE_TEST_CALL_POLICY_ONLY
#include "app/CallRecorder.inc"
#undef JACCE_TEST_CALL_POLICY_ONLY

namespace journal = jacce::fw::phonejournal;
namespace state = jacce::fw::backupstate;
namespace model = jacce::model;
namespace rec = jacce::fw::rec;

static void checkRecordings() {
    using namespace jacce::calls;
    model::Model m;
    std::string blob;
    state::State s;
    state::Recording empty;
    assert(rec::capturePolicy({},empty));
    assert(state::encode(m,blob,empty) && blob.substr(0,4)=="JUI1");
    assert(state::decode(blob,s) && rec::restorePolicy(s.recording) && recordingNvs.empty());
    Policy p;
    p.mode=2; p.accepted=true; p.confirm=false;
    p.filter=4; p.beep=true; p.exclude=false; p.retention=3; p.quota=4; p.amr=false;
    p.rules={{42,"+390123456789",true,true},{65536,"+4912345",false,true},
             {0xffffffff,"123456789",true,false}};
    image.app_elf_sha256[31]=1; // embedded zeroes must survive
    assert(rec::settings(p,true));
    const auto original=recordingNvs;
    state::Recording source;
    assert(rec::capturePolicy(p,source));
    assert(source.policy==p.encode() && source.build.size()==32 && source.build.back()==1);
    assert(state::encode(m,blob,source) && blob.substr(0,4)=="JUI2");
    assert(journal::storeCheckpoint(blob));
    blob.clear();
    assert(journal::readCheckpoint(blob));
    journal::clearCheckpoint();
    assert(!state::decode(blob+"!",s) && !state::decode(blob.substr(0,blob.size()-1),s));
    auto invalid=blob;
    invalid[blob.size()-source.policy.size()+3]='9';
    assert(!state::decode(invalid,s));
    assert(state::decode(blob,s) && rec::restorePolicy(s.recording));
    Policy read;
    assert(rec::settings(read,false) && read.encode()==p.encode());
    assert(recordingNvs==original && policyWrites==1);
    image.app_elf_sha256[31]=2;
    assert(!rec::settings(read,false)); // cannot use old consent
    s.recording.build[31]=3;
    assert(!rec::restorePolicy(s.recording));
    s.recording.build=source.build;
    s.recording.policy[3]='1';
    assert(!rec::restorePolicy(s.recording));
    s.recording.policy=source.policy;
    recordingNvs.erase("key");
    assert(!rec::restorePolicy(s.recording) && !recordingNvs.count("key"));
    recordingNvs=original;
    recordingNvs["key"][0]^=1;
    assert(!rec::restorePolicy(s.recording));
    recordingNvs=original;
    recordingNvs["policy"].back()^=1;
    assert(!rec::restorePolicy(s.recording));
    assert(!rec::capturePolicy(p,empty));
    recordingNvs=original;
    failWrite=true;
    assert(!rec::restorePolicy(s.recording) && recordingNvs==original);
    failWrite=false;
    assert(rec::restorePolicy(s.recording));
    const auto migrated=recordingNvs;
    assert(migrated.at("key")==original.at("key") && migrated.at("policy")!=original.at("policy"));
    assert(rec::restorePolicy(s.recording) && recordingNvs==migrated);
    for (unsigned boot=0;boot<2;++boot) {
        read={};
        assert(rec::settings(read,false) && read.encode()==p.encode());
        assert(read.decide(true,true,42,"+390123456789")==Decision::Allow);
        assert(read.decide(true,true,43,"+390123456789")==Decision::Block);
        assert(read.decide(true,true,0xffffffff,"123456789")==Decision::Ask);
        assert(read.decide(true,true,42,"+390123456789",false)==Decision::Block);
    }
    state::Recording next;
    assert(rec::capturePolicy(read,next) && next.policy==source.policy);
    assert(state::encode(m,blob,next) && state::decode(blob,s));
    assert(rec::restorePolicy(s.recording) && recordingNvs==migrated);
    image.app_elf_sha256[31]=3;
    assert(rec::restorePolicy(s.recording));
    assert(rec::settings(read,false) && read.encode()==p.encode());
    read.confirm=true;
    assert(rec::settings(read,true));
    assert(rec::settings(read,false) && read.decide(true,true,42,"+390123456789")==Decision::Ask);
    read.confirm=false;
    assert(rec::settings(read,true));
    assert(rec::settings(read,false) && read.encode()==p.encode());
    assert(read.decide(true,true,42,"+390123456789")==Decision::Allow);
    assert(rec::settings(read,false) && read.encode()==p.encode());
}

static void checkHistoricalRecordings() {
    using namespace jacce::calls;
    constexpr const char* builds[]={
        "e467fa06c229b84a7f529b81166c34b9ec758a1fd92260f0a11e444072dfcf03",
        "78a8f61df8c927d5a3dde5a3a11547ec9e4721fb06e25bd9c4dc67a782dc549b",
        "d07f80c0b3ad792310a44ccb23551a4d4d03d540a4bb896f0aa414735987a37b",
        "1889c2a9b8f26318403bb2d66361a06e1b06ea86dcf5f42586df12c42c9b6fbf",
        "b3e4c9345f9eb0b5f03ff68fa28abf8e82045715f682aa6c4d1f791703697588",
        "11e2e157a5150c08af900f4415b29701872d391fb6e425d0e8d76f780baa20b8",
        "9a0fb858592fa3a86df0a13dfa9b0b1c7d1db0230695830495161edef4d6b42b",
        "30e243cce9f2f684ce61782410131bbf936fd5de6a793ab532217fb5d6522933",
        "ff013d7f6e42bf5434162da25972ebd234a67dc2e00c07b637ddc65e16e6e73e",
        "f1292998278c15f28a294bda9da2448316223d3c4b60fd532aa1ccfb7409bd1d",
        "5cae6ddf20ddebfcc8d7cdffbf03ea4d31d6830395321ca24afa520f5e5dbec3",
        "d3e3af22b8800aa0d1fc0c0a40c85120b1425c7777d2dbc00b9c9fbe84695e3c",
        "2f7d7798bc55b94578bd56ac10d4871f22224e935ccef1e134254279e5f1b58f",
        "c0044e1abb82a0dc8797867ec4fce87cc58e737fb11b60b517ead4c2d03829e8",
        "3f69bcad3d79a6ff62da39d5b74953d243bd104725a916e5e32241c928953716",
        "dba3909e95b2282da5d9522784c69c465cf9c287fd8c646cf4b86da2fbb32667",
        "2db64f74790084eb65fd976dfd669249923d4109a87582318c0c572bc785ee09",
        "cf97a611306916d3051ca9a1d5a51bf62f7df164e204cbdffd6fbc9c7fd4830e"
    };
    image={};
    model::Model m;
    std::string blob;
    state::State old;
    assert(state::encode(m,blob) && state::decode(blob,old) && blob.substr(0,4)=="JUI1");
    Policy p;
    p.mode=2; p.accepted=true; p.confirm=false;
    p.filter=4; p.beep=true; p.amr=false; p.retention=1;
    p.rules={{100,"+390123456789",true,true},{110,"+440123456789",false,true}};
    auto expected=p;
    expected.accepted=false; expected.confirm=true; expected.mode=0;
    const auto install=[](const std::string& build,const std::string& plain,bool paused=false) {
        uint8_t nonce[12],key[32];
        assert(rec::randomBytes(nonce,sizeof nonce) && rec::randomBytes(key,sizeof key));
        recordingNvs["key"].assign(reinterpret_cast<char*>(key),sizeof key);
        assert(journal::seal(key,nonce,(paused?"call-policy/suspended/1":"call-policy/1")+build,plain,recordingNvs["policy"]));
    };
    const auto checkUntouched=[&] {
        const auto before=recordingNvs;
        const auto writes=policyWrites;
        state::Recording ignored;
        assert(rec::capturePolicy({},ignored) && ignored.build.empty() && ignored.policy.empty());
        assert(rec::restorePolicy(old.recording));
        assert(recordingNvs==before && policyWrites==writes);
    };
    for (const auto* hex:builds) {
        std::string build;
        for (size_t i=0;i<64;i+=2)
            build+=char(journal::unhex(hex[i])*16+journal::unhex(hex[i+1]));
        install(build,p.encode());
        const auto original=recordingNvs;
        Policy read;
        assert(!rec::settings(read,false) && !read.accepted); // ordinary boot
        state::Recording source;
        assert(rec::capturePolicy({},source));
        assert(source.build==build && source.policy==p.encode() && recordingNvs==original);
        state::State modern;
        assert(state::encode(m,blob,source) && blob.substr(0,4)=="JUI2" && state::decode(blob,modern));
        for (const auto* sourceState:{&old,&modern}) {
            recordingNvs=original;
            failWrite=true;
            assert(!rec::restorePolicy(sourceState->recording) && recordingNvs==original);
            failWrite=false;
            assert(rec::restorePolicy(sourceState->recording));
            const auto writes=policyWrites;
            assert(recordingNvs.at("key")==original.at("key"));
            assert(rec::restorePolicy(sourceState->recording) && policyWrites==writes);
            assert(rec::settings(read,false) && read.encode()==p.encode());
            assert(read.decide(true,true,100,"+390123456789")==Decision::Allow);
            assert(read.decide(true,true,110,"+440123456789")==Decision::Block);
            assert(rec::settings(read,true));
            const auto confirmed=recordingNvs;
            assert(rec::restorePolicy(old.recording) && recordingNvs==confirmed);
            assert(rec::settings(read,false) && read.encode()==p.encode());
        }
        install(build,p.encode(),true);
        state::Recording suspended;
        assert(rec::capturePolicy({},suspended) && suspended.build==build && suspended.policy==p.encode());
        assert(rec::restorePolicy(suspended) && rec::settings(read,false) && read.encode()==expected.encode());
        assert(!rec::settings(read,true)); // suspended profiles cannot grant consent
        assert(read.decide(true,true,100,"+390123456789")==Decision::Block);
        recordingNvs=original;
        recordingNvs.at("policy").back()^=1;
        checkUntouched();
        recordingNvs=original;
        recordingNvs.at("key")[0]^=1;
        checkUntouched();
        install(build,p.encode()+"!");
        checkUntouched();
        build.back()^=1;
        install(build,p.encode());
        checkUntouched();
    }
}

static void checkSettings() {
    model::Settings live;
    live.kbd_backlight=true;
    live.frontlight=2;
    live.lora_ifac={"LoRa","test"};
    live.lora_external_antenna=true;
    live.lora_tx_power_dbm=14;
    live.gravity_lora=INT32_MIN;
    live.wifi_networks.push_back({"ssid","pass",{true,"10.0.0.2","255.255.255.0",
                                               "10.0.0.1","10.0.0.1","10.0.0.3"}});
    auto stored=live;
    assert(state::matches(live,stored));
    live.display_name="JacceOS"; assert(!state::matches(live,stored));
    live.display_name="other"; assert(!state::matches(live,stored));
    live=stored;
    stored.kbd_backlight=false; assert(!state::matches(live,stored));
    stored=live; stored.frontlight=0; assert(!state::matches(live,stored));
    stored=live; stored.lora_ifac.passphrase.clear(); assert(!state::matches(live,stored));
    stored=live; stored.lora_tx=false; assert(!state::matches(live,stored));
    stored=live; stored.lora_tx_power_dbm=22; assert(!state::matches(live,stored));
    stored=live; stored.gravity_lora++; assert(!state::matches(live,stored));
    stored=live; stored.wifi_networks[0].ip.dns2.clear(); assert(!state::matches(live,stored));
    stored=live; stored.touch_keys[2]=model::KeyAction::None; assert(!state::matches(live,stored));
    stored=live; stored.lock_preview=model::LockPreview::Full; assert(!state::matches(live,stored));
    stored=live; stored.hub_port=0; assert(!state::matches(live,stored));
    live.hub_host=stored.hub_host="example.test"; assert(!state::matches(live,stored));
}

struct SettingsStore {
    std::map<std::string,std::string> bytes;
    bool shortRead=false;
    template<class T> void save(const char* key,const T& value) {
        bytes[key].assign(reinterpret_cast<const char*>(&value),sizeof value);
    }
    bool isKey(const char* key) { return bytes.count(key)!=0; }
    size_t getBytesLength(const char* key) { return bytes.at(key).size(); }
    size_t getBytes(const char* key,void* out,size_t n) {
        assert(n==bytes.at(key).size());
        std::memcpy(out,bytes.at(key).data(),n);
        return n-shortRead;
    }
};

static void checkAlerts() {
    SettingsStore store;
    jacce::notify::Profiles profiles;
    jacce::alarm::Book alarms;
    assert(state::notificationsSaved(store,profiles) && state::alarmsSaved(store,alarms));
    auto& event=profiles.events[10];
    event.mode=1; event.source=jacce::notify::Source::Wav;
    std::strcpy(event.file,"alert_10.wav"); std::strcpy(event.pattern,"240,120,90");
    assert(!state::notificationsSaved(store,profiles));
    store.save("e10",event);
    assert(state::notificationsSaved(store,profiles));
    const std::string hub(32,'a');
    assert(profiles.setRoom(hub,"news",event));
    assert(!state::notificationsSaved(store,profiles));
    store.save("r0",profiles.rooms[0]);
    assert(state::notificationsSaved(store,profiles));
    profiles.resetRoom(hub,"news");
    assert(!state::notificationsSaved(store,profiles));
    store.bytes.erase("r0");
    assert(state::notificationsSaved(store,profiles));
    auto& last=alarms.entries.back();
    last.used=last.daily=last.enabled=1;
    last.hour=23; last.minute=59; last.tone=2; last.next=1800000001; last.snooze=1800000123;
    assert(!state::alarmsSaved(store,alarms));
    store.save("book",alarms);
    assert(state::alarmsSaved(store,alarms));
    last.snooze=0;
    assert(!state::alarmsSaved(store,alarms));
    last.snooze=1800000123;
    store.shortRead=true;
    assert(!state::notificationsSaved(store,profiles) && !state::alarmsSaved(store,alarms));
    store.shortRead=false;
    store.bytes.at("book").pop_back();
    store.bytes.at("e10").pop_back();
    assert(!state::notificationsSaved(store,profiles) && !state::alarmsSaved(store,alarms));
}

static void checkContactBindings() {
    std::vector<model::Contact> contacts={{1,"Alice","+390111111111",""},
        {2,"Mesh","",std::string(32,'a')},{3,"Bob","+390222222222",std::string(32,'b')}};
    JsonDocument doc;
    assert(state::encodeContacts(contacts,doc));
    std::string json;
    serializeJson(doc,json);
    assert(!deserializeJson(doc,json));
    const auto rows=doc.as<JsonArrayConst>();
    assert(rows.size()==2 && state::contactsSaved(contacts,rows));
    assert(rows[0]["id"].isNull() && state::contactId(rows[0],1)==1);
    const auto id=state::contactId(rows[1],2);
    assert(id==3);
    jacce::calls::Policy p;
    p.rules={{3,contacts.back().phone,true,true}};
    assert(p.find(id,contacts.back().phone) && !p.find(2,contacts.back().phone));
    assert(!p.find(id,contacts.front().phone));
    contacts.back().name="Mesh alias updated";
    assert(!state::contactsSaved(contacts,rows));
    contacts.back().name="Bob";
    struct Nodes {
        std::string hash, name;
        bool saved;
        const Nodes* findNodeByHex(const std::string& value) const {
            return value==hash ? this : nullptr;
        }
    };
    Nodes mesh{contacts[1].lxmf,"Mesh",true};
    assert(state::meshContactsSaved(contacts,mesh));
    mesh.saved=false;
    assert(!state::meshContactsSaved(contacts,mesh));
    mesh.saved=true;
    mesh.name="Stale";
    assert(!state::meshContactsSaved(contacts,mesh));
    mesh.hash.clear();
    assert(!state::meshContactsSaved(contacts,mesh));
    contacts.front().name="Local rename";
    assert(!state::contactsSaved(contacts,rows));
    contacts.front().name="Alice";
    doc[1]["id"]=UINT32_MAX;
    assert(!state::contactId(rows[1],2) && !state::contactsSaved(contacts,rows));
    doc[1].remove("id");
    assert(state::contactId(rows[1],2)==2 && !state::contactsSaved(contacts,rows));
    contacts.clear();
    assert(state::encodeContacts(contacts,doc) && state::contactsSaved(contacts,doc.as<JsonArrayConst>()));
}

static void checkSecondBoot() {
    model::Model m;
    model::CallLogEntry first,second;
    first.time=100; first.number="+39300"; first.seen=false;
    second.time=200; second.number="+39301"; second.seen=true;
    m.call_log={first};
    m.session_drafts={{"2 Peer","keep"},{"1 Host","delete"}};
    m.rrc.split="off";
    m.rrc.drafts["#home"]="first";
    std::string blob;
    assert(state::encode(m,blob) && journal::storeCheckpoint(blob));
    for (unsigned boot=0;boot<3;++boot) {
        state::State s;
        assert(journal::readCheckpoint(blob) && state::decode(blob,s));
        // A call was durably journaled just after the snapshot. Its
        // predecessor was still unread, unlike the journal default.
        m.call_log={second,first};
        m.call_log.back().seen=true;
        state::restoreCalls(m,s,true);
        assert(m.call_log.size()==2 && m.call_log.front().time==200 && !m.call_log.back().seen);
        assert(s.sessionDrafts==m.session_drafts && s.roomDrafts==m.rrc.drafts && s.split=="off");
        m.session_drafts.erase("1 Host");
        m.rrc.drafts["#home"]="edited";
        assert(state::encode(m,blob) && journal::storeCheckpoint(blob));
    }
    state::State empty;
    state::restoreCalls(m,empty,true);
    assert(m.call_log.size()==2);
    state::restoreCalls(m,empty,false);
    assert(m.call_log.empty());
    journal::clearCheckpoint();
}

static void checkExtendedDrafts() {
    model::Model m;
    m.session_drafts={{"1 test.example #room","IRC draft"},{"2 Peer","BT draft"},
                      {"3 "+std::string(320,'a'),"ESP-NOW draft"}};
    state::State s;
    std::string blob;
    assert(state::encode(m,blob) && blob.substr(0,4)=="JUI3" && state::decode(blob,s));
    assert(s.sessionDrafts==m.session_drafts && s.groups.empty() && s.recording.policy.empty());
    std::string broken=blob;
    broken.at(broken.find("1 test.example"))='4';
    assert(!state::decode(broken,s));
    broken=blob; broken.back()=char(2);
    assert(!state::decode(broken,s));
    assert(!state::decode(blob.substr(0,blob.size()-1),s) && !state::decode(blob+"!",s));
    m.session_drafts["2 bad\nkey"]="text";
    assert(!state::encode(m,blob));
    m.session_drafts=s.sessionDrafts;
    while (m.session_drafts.size()<64) m.session_drafts["1 "+std::to_string(m.session_drafts.size())]="x";
    assert(state::encode(m,blob) && state::decode(blob,s) && s.sessionDrafts.size()==64);
    m.session_drafts["1 overflow"]="text";
    assert(!state::encode(m,blob));
    m.session_drafts=s.sessionDrafts;
    model::RrcLine line;
    line.text="private reply"; line.unread=true;
    m.mesh.identity_hash.assign(32,'a');
    m.rrc.hub.assign(32,'b');
    m.rrc.replies.assign(24,line);
    for (unsigned i=0;i<7;++i)
        m.rrc.saved_replies.push_back({m.mesh.identity_hash,std::string(32,'0'+i),{line}});
    state::Recording recording;
    jacce::calls::Policy policy;
    policy.accepted=true;
    recording.build.assign(32,'c'); recording.policy=policy.encode();
    assert(state::encode(m,blob,recording) && state::decode(blob,s));
    assert(s.groups.size()==8 && s.groups.back().replies.size()==24 &&
           s.groups.back().hub==m.rrc.hub && s.groups.front().replies.front().unread);
    assert(s.recording.policy==recording.policy && s.sessionDrafts==m.session_drafts);
    broken=blob;
    broken.replace(broken.find(m.rrc.hub),32,m.rrc.saved_replies[0].hub);
    assert(!state::decode(broken,s));
    m.rrc.saved_replies.front().hub=m.rrc.hub;
    assert(!state::encode(m,blob));
    m.rrc.saved_replies.front().hub.assign(32,'0');
    m.rrc.saved_replies.push_back({m.mesh.identity_hash,std::string(32,'7'),{line}});
    assert(!state::encode(m,blob));
    m.rrc.saved_replies=std::move(s.groups);
    m.rrc.replies.clear();
    m.session_drafts.clear();
    assert(state::encode(m,blob) && state::decode(blob,s));
    assert(s.groups.size()==8 && s.sessionDrafts.empty() && s.recording.build.empty());
}

static void checkState() {
    model::Model m;
    m.settings.lock_preview=model::LockPreview::Full;
    m.call_log.push_back({"555","test",model::CallDir::Missed,1700000000,12,false});
    m.warnings.push_back({100,5300,"Cell broadcast",1700000001,true});
    model::Conversation c;
    c.kind=model::Kind::Sms; c.address="555"; c.draft="SMS draft";
    m.conversations.push_back(c);
    c.kind=model::Kind::Lxmf; c.address=std::string(32,'a'); c.draft="LXMF draft";
    m.conversations.push_back(c);
    m.rrc.split="always"; m.mesh.identity_hash.assign(32,'b'); m.rrc.hub.assign(32,'c');
    m.rrc.drafts["room"]="prova con accenti àèìòù";
    model::RrcLine line;
    line.peer.assign(32,'d'); line.text=std::string(400,'x');
    line.unread=true; line.time=1700000002; line.nick="sender";
    for (unsigned i=0;i<24;++i) m.rrc.replies.push_back(line);
    std::string blob;
    assert(state::encode(m,blob));
    assert(blob.size()>journal::kLimitPlain);
    state::State s;
    assert(state::decode(blob,s));
    assert(s.preview==m.settings.lock_preview && s.split=="always" && s.calls.size()==1);
    assert(s.calls.front().dir==model::CallDir::Missed && !s.calls.front().seen);
    assert(s.warnings.size()==1 && s.warnings[0].acknowledged && s.warnings[0].message_id==5300);
    assert(s.drafts.size()==2 && s.drafts[0].text=="SMS draft" && s.drafts[1].text=="LXMF draft");
    assert(s.groups.size()==1 && s.roomDrafts==m.rrc.drafts);
    const auto& g=s.groups.front();
    assert(g.owner==m.mesh.identity_hash && g.hub==m.rrc.hub);
    assert(g.replies.size()==24 && g.replies[23].peer==line.peer && g.replies.front().unread);
    assert(g.replies.front().time==line.time && g.replies.front().text==line.text);
    // Re-backup before the radio reconnects must still preserve private replies.
    m.rrc.saved_replies.push_back({std::move(m.mesh.identity_hash),std::move(m.rrc.hub),
                                   std::move(m.rrc.replies)});
    std::string copy;
    assert(state::encode(m,copy) && copy==blob);
    m.rrc.queued=true;
    assert(!state::encode(m,copy));
    m.rrc.queued=false;
    m.rrc.sending=true;
    assert(!state::encode(m,copy));
    m.rrc.sending=false;
    m.conversations[0].draft.resize(journal::checkpointLimit,'x');
    assert(!state::encode(m,copy));
    assert(!state::decode(blob+"!",s));
    assert(!state::decode(blob.substr(0,blob.size()-1),s));
    blob[4]=char(255);
    assert(!state::decode(blob,s));
    assert(s.groups.front().replies.size()==24 && s.groups.front().hub==m.rrc.saved_replies[0].hub);
}

static void checkStorage() {
    using namespace journal;
    std::string data="Private message";
    data.resize(3*kLimitPlain+14,'Z');
    assert(storeCheckpoint(data));
    assert(SD.files.empty());
    auto& file=LittleFS.files.at(checkpointFile);
    const auto saved=file;
    std::string plain;
    assert(saved.find("Private message")==saved.npos);
    assert(readCheckpoint(plain) && plain==data);
    failWrite=true;
    assert(!storeCheckpoint(data+"more") && !LittleFS.exists(checkpointPart));
    failWrite=false;
    assert(readCheckpoint(plain) && plain==data);
    file[0]^=1;
    assert(!readCheckpoint(plain) && plain.empty());
    file=saved;
    file.back()^=1;
    assert(!readCheckpoint(plain) && plain.empty());
    file=saved.substr(0,saved.size()-1);
    assert(!readCheckpoint(plain) && plain.empty());
    file=saved+"!";
    assert(!readCheckpoint(plain) && plain.empty());
    file=saved;
    std::swap_ranges(file.begin()+checkpointHeader,file.begin()+checkpointHeader+kLimitLine,
                     file.begin()+checkpointHeader+kLimitLine);
    assert(!readCheckpoint(plain) && plain.empty());
    assert(storeCheckpoint(data));
    auto& next=LittleFS.files.at(checkpointFile);
    assert(next!=saved);
    next.replace(checkpointHeader,kLimitLine,saved,checkpointHeader,kLimitLine);
    assert(!readCheckpoint(plain) && plain.empty());
    clearCheckpoint();
    assert(!LittleFS.exists(checkpointFile));
    failWrite=true;
    assert(!storeCheckpoint(data) && !LittleFS.exists(checkpointFile));
    failWrite=false;
    handheld::storage::flash::freeBytes=4096;
    assert(!storeCheckpoint(data) && !LittleFS.exists(checkpointFile));
    handheld::storage::flash::freeBytes=2*1024*1024;
    assert(storeCheckpoint(data));
    auto& keyBytes=persistent.at("localkey");
    keyBytes[0]^=1;
    assert(!readCheckpoint(plain) && plain.empty());
    keyBytes[0]^=1;
    assert(readCheckpoint(plain) && plain==data);
    clearCheckpoint();
}

static void checkLogDrain() {
    using namespace journal;
    for (unsigned i=0;i<5;++i) logLine(i,std::string(30000,'a'+i));
    SD.mounted=false;
    assert(!flushForBackup(1000));
    SD.mounted=true;
    failWrite=true;
    assert(!flushForBackup(2000));
    failWrite=false;
    for (unsigned i=0;i<5;++i) assert(pendingLog[i].size()>=30000);
    assert(flushForBackup(3000));
    for (unsigned i=0;i<5;++i) assert(pendingLog[i].empty());
    assert(SD.files.size()==40 && LittleFS.files.empty());
    assert(flushForBackup(4000) && SD.files.size()==40);
}

int main() {
    checkAlerts(); checkContactBindings(); checkExtendedDrafts();
    checkSettings(); checkSecondBoot(); checkState(); checkRecordings(); checkHistoricalRecordings(); checkStorage(); checkLogDrain();
    std::puts("PASS UI state, recording policy migration, drafts, radio replies, no transmission, encrypted chunk errors, log drain");
}

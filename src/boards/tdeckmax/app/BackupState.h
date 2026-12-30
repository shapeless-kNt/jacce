#pragma once

#include "app/Archive.h"
#include "app/PhoneRecordCodec.h"
#include "ui/AlarmClock.h"
#include "ui/CallRecording.h"
#include "ui/Model.h"
#include "ui/Notifications.h"
#include <ArduinoJson.h>
#include <string_view>

namespace jacce::fw::backupstate {
// A successful UI action is insufficient evidence of a durable NVS write.
// Compare the values reconstructed by the actual boot reader, once the
// owner has unlocked the device and the preview mode is active again.
inline bool matches(const model::Settings& live,const model::Settings& saved) {
    if (live.wifi_networks.size()!=saved.wifi_networks.size()) return false;
    for (size_t i=0;i<live.wifi_networks.size();++i) {
        const auto& a=live.wifi_networks[i];
        const auto& b=saved.wifi_networks[i];
        if (a.ssid!=b.ssid || a.password!=b.password || !(a.ip==b.ip)) return false;
    }
    for (size_t i=0;i<3;++i) if (live.touch_keys[i]!=saved.touch_keys[i]) return false;
    if (live.hub_port!=saved.hub_port) return false;
#define JACCE_CHECK_SAVED(name) (live.name==saved.name)
    return JACCE_CHECK_SAVED(usb_default) && JACCE_CHECK_SAVED(usb_auth) &&
        JACCE_CHECK_SAVED(usb_timeout) && JACCE_CHECK_SAVED(language) &&
        JACCE_CHECK_SAVED(display_name) && JACCE_CHECK_SAVED(lxmf_name) &&
        JACCE_CHECK_SAVED(lock_preview) &&
        JACCE_CHECK_SAVED(rrc_name) && JACCE_CHECK_SAVED(bt_name) &&
        JACCE_CHECK_SAVED(espnow_name) && JACCE_CHECK_SAVED(lora_power) &&
        JACCE_CHECK_SAVED(gnss_on) && JACCE_CHECK_SAVED(lora_tx) &&
        JACCE_CHECK_SAVED(lora_tx_power_dbm) && JACCE_CHECK_SAVED(lora_external_antenna) &&
        JACCE_CHECK_SAVED(announce_min) && JACCE_CHECK_SAVED(propagation) &&
        JACCE_CHECK_SAVED(modem_power) && JACCE_CHECK_SAVED(lte_voice) &&
        JACCE_CHECK_SAVED(lte_data) && JACCE_CHECK_SAVED(lte_data_preference) &&
        JACCE_CHECK_SAVED(lte_sync_min) && JACCE_CHECK_SAVED(rrc_hub) &&
        JACCE_CHECK_SAVED(hub_host) && JACCE_CHECK_SAVED(wifi_on) &&
        JACCE_CHECK_SAVED(uplink_priority) && JACCE_CHECK_SAVED(gravity_lora) &&
        JACCE_CHECK_SAVED(gravity_wifi) && JACCE_CHECK_SAVED(gravity_lte) &&
        JACCE_CHECK_SAVED(lora_ifac) && JACCE_CHECK_SAVED(hub_ifac) &&
        JACCE_CHECK_SAVED(stamps_enforced) && JACCE_CHECK_SAVED(ratchets_enforced) &&
        JACCE_CHECK_SAVED(radio_silence) && JACCE_CHECK_SAVED(mic) &&
        JACCE_CHECK_SAVED(voice_destination) && JACCE_CHECK_SAVED(mute_audio) &&
        JACCE_CHECK_SAVED(audio_volume) && JACCE_CHECK_SAVED(banners) &&
        JACCE_CHECK_SAVED(auto_lock_s) && JACCE_CHECK_SAVED(ntp_enabled) &&
        JACCE_CHECK_SAVED(ntp_server) && JACCE_CHECK_SAVED(step_counter) &&
        JACCE_CHECK_SAVED(motion_wake) && JACCE_CHECK_SAVED(fall_detection) &&
        JACCE_CHECK_SAVED(energy_profile) && JACCE_CHECK_SAVED(lte_watchdog) &&
        JACCE_CHECK_SAVED(power_log) && JACCE_CHECK_SAVED(vibration_on) &&
        JACCE_CHECK_SAVED(emergency_lxmf) && JACCE_CHECK_SAVED(fall_sms) &&
        JACCE_CHECK_SAVED(fall_lxmf) && JACCE_CHECK_SAVED(emergency_contact) &&
        JACCE_CHECK_SAVED(side_action) && JACCE_CHECK_SAVED(timezone_idx) &&
        JACCE_CHECK_SAVED(custom_wallpaper) && JACCE_CHECK_SAVED(builtin_wallpaper) &&
        JACCE_CHECK_SAVED(font_size) && JACCE_CHECK_SAVED(font_pack) &&
        JACCE_CHECK_SAVED(show_shortcuts) && JACCE_CHECK_SAVED(bluetooth_on) &&
        JACCE_CHECK_SAVED(key_sound) && JACCE_CHECK_SAVED(touch_feedback) &&
        JACCE_CHECK_SAVED(frontlight) && JACCE_CHECK_SAVED(kbd_backlight) &&
        JACCE_CHECK_SAVED(display_inverted);
#undef JACCE_CHECK_SAVED
}

// On first boot an absent NVS key denotes the factory default. A present
// key must be readable in full, even if its value happens to be the default.
template<class Store,class T>
bool readOptional(Store& store,const char* key,T& value) {
    return !store.isKey(key) ||
        (store.getBytesLength(key)==sizeof value && store.getBytes(key,&value,sizeof value)==sizeof value);
}

template<class Store>
bool notificationsSaved(Store& store,const notify::Profiles& live) {
    if (!live.valid()) return false;
    char key[8];
    for (unsigned i=0;i<notify::count;++i) {
        std::snprintf(key,sizeof key,"e%u",i);
        auto saved=notify::defaults(i);
        if (!readOptional(store,key,saved) || std::memcmp(&saved,&live.events[i],sizeof saved)) return false;
    }
    for (unsigned i=0;i<notify::maxRooms;++i) {
        std::snprintf(key,sizeof key,"r%u",i);
        notify::Room saved{};
        if (!readOptional(store,key,saved) || std::memcmp(&saved,&live.rooms[i],sizeof saved)) return false;
    }
    return true;
}

template<class Store>
bool alarmsSaved(Store& store,const alarm::Book& live) {
    alarm::Book saved;
    if (!readOptional(store,"book",saved) || !saved.valid() || !live.valid() ||
        live.active!=saved.active) return false;
    // Entry has tail padding on the target, so compare fields individually.
    for (unsigned i=0;i<alarm::slots;++i) {
        const auto& a=live.entries[i];
        const auto& b=saved.entries[i];
        if (a.next!=b.next || a.snooze!=b.snooze || a.used!=b.used || a.enabled!=b.enabled ||
            a.daily!=b.daily || a.hour!=b.hour || a.minute!=b.minute || a.tone!=b.tone ||
            std::strcmp(a.path,b.path)) return false;
    }
    return true;
}

// CR1 rules bind to BOTH a contact ID and a number. The phone list omits
// LXMF-only contacts, so array position alone can lose that binding. Keep
// legacy rows compact when their original ID already equals their position.
inline uint32_t contactId(JsonObjectConst row,uint32_t ordinal) {
    JsonVariantConst field=row["id"];
    if (field.isNull()) return ordinal;
    const uint32_t value=field.as<uint32_t>();
    return field.is<uint32_t>() && value<=0x7fffffffu ? value : 0;
}

inline bool encodeContacts(const std::vector<model::Contact>& contacts,JsonDocument& doc) {
    auto entries=doc.to<JsonArray>();
    for (const auto& c:contacts) {
        if (c.phone.empty()) continue;
        if (!c.id || c.id>0x7fffffffu || entries.size()>=64) return false;
        JsonObject row=entries.add<JsonObject>();
        if (c.id!=entries.size()) row["id"]=c.id;
        row["name"]=c.name; row["phone"]=c.phone;
        if (!c.lxmf.empty()) row["lxmf"]=c.lxmf;
    }
    return !doc.overflowed();
}

inline bool contactsSaved(const std::vector<model::Contact>& live,JsonArrayConst rows) {
    if (rows.isNull() || rows.size()>64) return false;
    size_t index=0;
    for (const auto& c:live) {
        if (c.phone.empty()) continue;
        if (index>=rows.size()) return false;
        auto row=rows[index++].as<JsonObjectConst>();
        if (!c.id || contactId(row,index)!=c.id || c.phone!=(row["phone"]|"") ||
            c.lxmf!=(row["lxmf"]|"") || c.name!=(row["name"]|"")) return false;
    }
    return index==rows.size();
}

// LXMF-only rows have no phone record. Admission to the async service
// does not prove that the name was committed to its contact file.
template<class Nodes>
inline bool meshContactsSaved(const std::vector<model::Contact>& live,const Nodes& nodes) {
    for (const auto& c:live) {
        if (!c.phone.empty()) continue;
        const auto* node=nodes.findNodeByHex(c.lxmf);
        if (!node || !node->saved || c.name!=node->name) return false;
    }
    return true;
}

// Persist the user data that has no journal of its own. Never serialize
// live connections, page IDs, send requests or UI callbacks.
struct Draft {
    model::Kind kind;
    bool senderId;
    std::string address,title,text;
};
// Copy the authenticated CR1 payload, including disabled settings and exact
// contact bindings. The original build ID lets us check it against the NVS
// record before re-binding it. No archive field can grant recording consent.
struct Recording {
    std::string build,policy;
    Recording()=default;
    Recording(const Recording&)=delete;
    Recording& operator=(const Recording&)=delete;
    Recording(Recording&&)=default;
    Recording& operator=(Recording&&)=default;
    ~Recording() { phonejournal::wipe(policy); }
    static constexpr size_t maxBytes=(3900-3)/2-phonejournal::kNonce-phonejournal::kTag;
    bool valid() const {
        return build.size()==32 && policy.size()<=maxBytes && calls::Policy::decode(policy).accepted;
    }
};
struct State {
    model::LockPreview preview{};
    std::vector<model::CallLogEntry> calls;
    std::vector<model::PublicWarning> warnings;
    std::vector<Draft> drafts;
    std::string split;
    std::vector<model::StoredReplies> groups;
    std::map<std::string,std::string> roomDrafts,sessionDrafts;
    Recording recording;
};

// The phone journal can contain calls committed after the last automatic
// snapshot (e.g. power loss). Never hide that newer prefix on a normal boot.
inline void restoreCalls(model::Model& m,State& state,bool ordinary) {
    auto& calls=state.calls;
    if (ordinary && !m.call_log.empty()) {
        if (calls.empty()) return;
        auto at=m.call_log.begin();
        while (at!=m.call_log.end() && at->time>=calls.front().time) {
            const auto& c=calls.front();
            if (at->time==c.time && at->number==c.number && at->dir==c.dir) break;
            ++at;
        }
        calls.insert(calls.begin(),m.call_log.begin(),at);
        if (calls.size()>80) calls.resize(80);
    }
    m.call_log=std::move(calls);
}

namespace detail {
constexpr unsigned maxGroups=8,maxSessions=64,maxSessionKey=322;
inline bool validSession(const std::string& key,const std::string& text) {
    if (key.size()<3 || key.size()>maxSessionKey || key[0]<'1' || key[0]>'3' || key[1]!=' ' ||
        text.empty() || text.find('\0')!=std::string::npos) return false;
    for (unsigned char ch:key) if (ch<32 || ch==127) return false;
    return true;
}

inline bool validGroup(const std::string& owner,const std::string& hub,
                       const std::vector<model::StoredReplies>& groups,size_t previous) {
    if (owner.size()!=32 || hub.size()!=32) return false;
    for (size_t i=0;i<previous;++i)
        if (owner==groups[i].owner && hub==groups[i].hub) return false;
    return true;
}

struct Writer {
    std::string& data;
    bool ok=true;
    void number(uint64_t value,unsigned bytes=4) {
        if (!ok || data.size()>phonejournal::checkpointLimit-bytes) { ok=false; return; }
        for (unsigned i=0;i<bytes;++i) data+=char(value>>(8*i));
    }
    void text(const std::string& value) {
        number(value.size());
        if (!ok || value.size()>phonejournal::checkpointLimit-data.size()) { ok=false; return; }
        data+=value;
    }
};

struct Reader {
    std::string_view data;
    bool ok=true;
    uint64_t number(unsigned bytes=4) {
        if (!ok || data.size()<bytes) { ok=false; return 0; }
        uint64_t n=0;
        for (unsigned i=0;i<bytes;++i) n |= uint64_t(uint8_t(data[i])) << (8*i);
        data.remove_prefix(bytes);
        return n;
    }
    unsigned bounded(unsigned limit,unsigned bytes=4) {
        const auto n=number(bytes);
        if (n>limit) { ok=false; return 0; }
        return unsigned(n);
    }
    std::string text(size_t max=phonejournal::checkpointLimit) {
        const size_t n=number();
        if (!ok || n>data.size() || n>max) { ok=false; return {}; }
        std::string value(data.substr(0,n));
        data.remove_prefix(n);
        return value;
    }
};
}

inline bool encode(const model::Model& m,std::string& data,const Recording& recording={}) {
    const auto& r=m.rrc;
    const size_t groups=r.saved_replies.size()+!r.replies.empty();
    if (r.queued || r.command_pending || r.sending || m.call_log.size()>80 ||
        m.warnings.size()>32 || r.drafts.size()>1024 || groups>detail::maxGroups ||
        m.session_drafts.size()>detail::maxSessions) return false;
    const bool profile=!recording.build.empty() || !recording.policy.empty();
    if (profile && !recording.valid()) return false;
    // Keep the original framing for archives without the extended state.
    const bool extended=groups>1 || !m.session_drafts.empty();
    data=extended?"JUI3":profile?"JUI2":"JUI1";
    detail::Writer w{data};
    w.number(unsigned(m.settings.lock_preview),1);
    w.number(m.call_log.size());
    for (const auto& c:m.call_log) {
        w.text(c.number); w.text(c.name);
        w.number(unsigned(c.dir),1); w.number(c.time,8);
        w.number(c.duration_s); w.number(c.seen,1);
    }
    w.number(m.warnings.size());
    for (const auto& a:m.warnings) {
        w.number(a.message_id,2); w.text(a.text);
        w.number(a.time,8); w.number(a.acknowledged,1);
    }
    unsigned drafts=0;
    for (const auto& c:m.conversations) if (!c.draft.empty()) ++drafts;
    if (drafts>1024) return false;
    w.number(drafts);
    for (const auto& c:m.conversations) if (!c.draft.empty()) {
        w.number(unsigned(c.kind),1); w.number(c.sms_sender_id,1);
        w.text(c.address); w.text(c.title); w.text(c.draft);
    }
    w.text(r.split);
    if (extended) w.number(groups);
    for (size_t i=0;i<(extended?groups:1);++i) {
        const auto* saved=i<r.saved_replies.size()?&r.saved_replies[i]:nullptr;
        const auto& owner=saved?saved->owner:m.mesh.identity_hash;
        const auto& hub=saved?saved->hub:r.hub;
        const auto& replies=saved?saved->replies:r.replies;
        if (replies.size()>24 || (saved && replies.empty()) ||
            (!replies.empty() && !detail::validGroup(owner,hub,r.saved_replies,i))) return false;
        w.text(owner); w.text(hub); w.number(replies.size());
        for (const auto& line:replies) {
            w.text(line.nick); w.text(line.peer); w.text(line.text); w.number(line.time,8);
            w.number(unsigned(line.state),1);
            w.number(line.outgoing | line.system<<1 | line.unavailable<<2 |
                     line.truncated<<3 | line.unread<<4,1);
        }
    }
    w.number(r.drafts.size());
    for (const auto& draft:r.drafts) { w.text(draft.first); w.text(draft.second); }
    if (extended) {
        w.number(m.session_drafts.size());
        for (const auto& d:m.session_drafts) {
            if (!detail::validSession(d.first,d.second)) return false;
            w.text(d.first); w.text(d.second);
        }
        w.number(profile,1);
    }
    if (profile) { w.text(recording.build); w.text(recording.policy); }
    return w.ok;
}

inline bool decode(std::string_view data,State& state) {
    const bool extended=data.substr(0,4)=="JUI3";
    bool profile=data.substr(0,4)=="JUI2";
    if (data.size()>phonejournal::checkpointLimit ||
        (!extended && !profile && data.substr(0,4)!="JUI1")) return false;
    detail::Reader r{data.substr(4)};
    State s;
    s.preview=model::LockPreview(r.bounded(unsigned(model::LockPreview::Full),1));
    for (unsigned n=r.bounded(80);n && r.ok;--n) {
        model::CallLogEntry c;
        c.number=r.text(); c.name=r.text();
        c.dir=model::CallDir(r.bounded(unsigned(model::CallDir::Missed),1));
        c.time=int64_t(r.number(8)); c.duration_s=uint32_t(r.number()); c.seen=r.bounded(1,1);
        s.calls.push_back(std::move(c));
    }
    for (unsigned n=r.bounded(32);n && r.ok;--n) {
        model::PublicWarning a;
        a.message_id=uint16_t(r.number(2)); a.text=r.text();
        a.time=int64_t(r.number(8)); a.acknowledged=r.bounded(1,1);
        s.warnings.push_back(std::move(a));
    }
    for (unsigned n=r.bounded(1024);n && r.ok;--n) {
        Draft d;
        d.kind=model::Kind(r.bounded(unsigned(model::Kind::Sms),1));
        d.senderId=r.bounded(1,1); d.address=r.text(); d.title=r.text(); d.text=r.text();
        if (d.address.empty() || d.text.empty()) return false;
        s.drafts.push_back(std::move(d));
    }
    s.split=r.text(6);
    if (s.split!="auto" && s.split!="always" && s.split!="off") return false;
    for (unsigned g=extended?r.bounded(detail::maxGroups):1;g && r.ok;--g) {
        model::StoredReplies group;
        group.owner=r.text(32); group.hub=r.text(32);
        const auto count=r.bounded(24);
        if (!extended && !count) continue;
        if (!count || !detail::validGroup(group.owner,group.hub,s.groups,s.groups.size())) return false;
        for (unsigned n=count;n && r.ok;--n) {
            model::RrcLine line;
            line.nick=r.text(); line.peer=r.text(); line.text=r.text(); line.time=int64_t(r.number(8));
            line.state=model::Delivery(r.bounded(unsigned(model::Delivery::Failed),1));
            const auto flags=r.bounded(31,1);
            line.outgoing=flags&1; line.system=flags&2; line.unavailable=flags&4;
            line.truncated=flags&8; line.unread=flags&16;
            group.replies.push_back(std::move(line));
        }
        s.groups.push_back(std::move(group));
    }
    for (unsigned n=r.bounded(1024);n && r.ok;--n) {
        auto key=r.text();
        auto text=r.text();
        if (key.empty() || text.empty() || !s.roomDrafts.emplace(std::move(key),std::move(text)).second)
            return false;
    }
    if (extended) {
        for (unsigned n=r.bounded(detail::maxSessions);n && r.ok;--n) {
            auto key=r.text(detail::maxSessionKey);
            auto text=r.text();
            if (!detail::validSession(key,text) ||
                !s.sessionDrafts.emplace(std::move(key),std::move(text)).second) return false;
        }
        profile=r.bounded(1,1);
    }
    if (profile) {
        s.recording.build=r.text(32);
        s.recording.policy=r.text(Recording::maxBytes);
        if (!s.recording.valid()) return false;
    }
    if (!r.ok || !r.data.empty()) return false;
    state=std::move(s);
    return true;
}
}

namespace jacce::fw::rec {
bool capturePolicy(const calls::Policy& live,backupstate::Recording& out);
bool restorePolicy(const backupstate::Recording& source);
}

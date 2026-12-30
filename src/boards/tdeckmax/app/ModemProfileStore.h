#pragma once

#include "ModemProfileCodec.h"
#include <nvs.h>
#include <atomic>

namespace jacce::fw::profiles {
// One task owns this object. Other tasks read only published atomics.
// The two-step NVS writes for initial key creation are restartable. An
// existing table is never rekeyed if the key is missing or unreadable.
class Store {
    using Random=bool (*)(uint8_t*,size_t);
    struct Handle {
        nvs_handle_t id{};
        ~Handle() { if (id) nvs_close(id); }
        bool open() { return nvs_open(space,NVS_READWRITE,&id)==ESP_OK; }
        bool get(const char* name,void* data,size_t n,bool& found) const {
            size_t length=n;
            const auto rc=nvs_get_blob(id,name,data,&length);
            found=rc==ESP_OK;
            return rc==ESP_ERR_NVS_NOT_FOUND || (found && n==length);
        }
        bool put(const char* name,const void* bytes,size_t size) const {
            if (nvs_set_blob(id,name,bytes,size)!=ESP_OK || nvs_commit(id)!=ESP_OK) return false;
            std::string check(size,'\0');
            bool found;
            const bool ok=get(name,check.data(),size,found) && found &&
                !std::memcmp(bytes,check.data(),size);
            phonejournal::wipe(check);
            return ok;
        }
    };
    struct Key {
        uint8_t bytes[phonejournal::kKey]{};
        ~Key() { phonejournal::wipe(bytes,sizeof bytes); }
    };
    Random random;
    std::atomic<ProfileState> visible{ProfileState::None};
    std::atomic<bool> cached{false};
    ProfileState result=ProfileState::None;
    Book book;
    // air_wait is a one-shot import receipt. Keep the APNs explicitly
    // imported or selected by the user bound to their stable SIM slots
    // even after that receipt is cleared. Discovery alone is not a choice.
    static constexpr char apnName[]="air_apn";
    uint8_t waiting=0,applying=0,selected=0;
    bool readable=false,unsaved=false,selectionDirty=false,checking=false;
    // Persist uncertain changes independently of the last verified value.
    // A later radio-mode report must never acknowledge a missing APN.
    std::string faults;
    bool publish() {
        const bool ok=readable && !unsaved && faults.empty();
        cached.store(ok && book.size()!=0);
        visible.store(!ok ? ProfileState::Incomplete :
            (waiting && result!=ProfileState::Failed && result!=ProfileState::Applying)
                ? ProfileState::Waiting : result);
        return ok;
    }
    bool load(Handle& h) {
        Key key;
        bool exists=false;
        if (!h.get(keyName,key.bytes,sizeof key.bytes,exists)) return false;
        std::string line(maxBytes,'\0');
        size_t length=line.size();
        auto rc=nvs_get_blob(h.id,tableName,line.data(),&length);
        if (rc==ESP_OK) {
            if (!exists || length>line.size() ||
                !book.open(key.bytes,std::string_view(line.data(),length))) return false;
        } else if (rc!=ESP_ERR_NVS_NOT_FOUND) return false;
        else unsaved=exists; // interrupted initial key provisioning
        rc=nvs_get_u8(h.id,waitName,&waiting);
        if (rc!=ESP_OK && rc!=ESP_ERR_NVS_NOT_FOUND) return false;
        if (waiting & ~book.mask()) return false;
        const bool imported=rc==ESP_OK;
        rc=nvs_get_u8(h.id,apnName,&selected);
        if (rc!=ESP_OK && rc!=ESP_ERR_NVS_NOT_FOUND) return false;
        if (selected & ~book.mask()) return false;
        // A JBK4 profile may carry only air_wait, including a zero receipt
        // after successful verification. Migrate once before adding SIMs.
        const bool migrate=imported && rc==ESP_ERR_NVS_NOT_FOUND;
        const uint8_t previous=selected;
        selected|=migrate ? book.mask() : waiting;
        for (size_t i=0;i<book.size();++i)
            if (book[i].apn.empty()) selected &= ~(1u<<i);
        if ((migrate || previous!=selected) && !receipt(apnName,selected)) return false;
        faults.resize(33*limit);
        length=faults.size();
        rc=nvs_get_blob(h.id,"air_fault",faults.data(),&length);
        if (rc==ESP_ERR_NVS_NOT_FOUND) faults.clear();
        else {
            if (rc!=ESP_OK || !length || length%33 || length>faults.size()) return false;
            faults.resize(length);
            for (size_t i=32;i<length;i+=33)
                if (uint8_t(faults[i])>15) return false;
            if (faults.size()==33 && !faults[32]) faults.clear();
        }
        // Keep the unresolved owner across SIM swaps. pdp_owner itself may
        // change on the next successful discovery, even before a reboot.
        bool owned;
        SimDigest owner{};
        if (!h.get("pdp_owner",owner.bytes,sizeof owner.bytes,owned)) return false;
        if (owned && !book.covers(owner) && !fault(owner,1,true)) return false;
        // A SIM profile may omit one or both radio switches.
        // Read each missing value from the modem before storing it.
        if (!book.size()) {
            if (!h.get("digest",owner.bytes,sizeof owner.bytes,owned)) return false;
            if (owned && !fault(owner,6,true)) return false;
        }
        return true;
    }
    bool store() {
        Handle h;
        Key key;
        bool exists;
        if (!h.open() || !h.get(keyName,key.bytes,sizeof key.bytes,exists)) return false;
        if (!exists) {
            size_t n=0;
            if (nvs_get_blob(h.id,tableName,nullptr,&n)!=ESP_ERR_NVS_NOT_FOUND ||
                !random(key.bytes,sizeof key.bytes) || !h.put(keyName,key.bytes,sizeof key.bytes)) return false;
        }
        uint8_t nonce[phonejournal::kNonce];
        std::string line;
        return random(nonce,sizeof nonce) && book.seal(key.bytes,nonce,line) &&
            h.put(tableName,line.data(),line.size());
    }
    bool receipt(const char* name,uint8_t value) {
        Handle h;
        uint8_t check;
        return h.open() && nvs_set_u8(h.id,name,value)==ESP_OK && nvs_commit(h.id)==ESP_OK &&
            nvs_get_u8(h.id,name,&check)==ESP_OK && check==value;
    }
    bool fault(const SimDigest& owner,uint8_t fields,bool set) {
        size_t i=0;
        while (i<faults.size() && std::memcmp(faults.data()+i,owner.bytes,32)) i+=33;
        if (i==faults.size()) {
            if (!set) return true;
            if (i>=limit*33 || !fields || (fields&~15)) return false;
            faults.append(reinterpret_cast<const char*>(owner.bytes),32);
            faults+=char(fields);
        } else {
            const auto before=uint8_t(faults[i+32]);
            const auto after=uint8_t(set ? before|fields : before&~fields);
            if (before==after) return true;
            if (after) faults[i+32]=char(after);
            else faults.erase(i,33);
        }
        Handle h;
        const uint8_t cleared[33]{};
        return h.open() && (faults.empty() ? h.put("air_fault",cleared,sizeof cleared) :
            h.put("air_fault",faults.data(),faults.size()));
    }
public:
    explicit Store(Random fill):random(fill) {}
    void begin(bool restored) {
        Handle h;
        readable=h.open() && load(h);
        if (restored && !book.size()) result=ProfileState::Unavailable;
        publish();
    }
    ProfileState state() const { return visible.load(); }
    bool hasCache() const { return cached.load(); }
    // Called by the modem task only, after validating identity at both
    // ends of the read. CID 1 is persistent in the modem and may still
    // belong to a different SIM after a hot swap or an offline boot.
    bool capture(const NetworkProfile& p) {
        if (!canRecord(p.owner) || same(p.owner,SimDigest{})) return false;
        const auto i=book.index(p.owner);
        if (waiting && (i==book.size() || (waiting & (1u<<i)))) return hasCache();
        Handle h;
        SimDigest owner{};
        bool known;
        if (!h.open() || !h.get("pdp_owner",owner.bytes,sizeof owner.bytes,known)) return false;
        if (known && !same(owner,p.owner)) return hasCache() && book.covers(owner);
        if (p.apn.empty() && p.mode<0 && p.ims<0 && !p.operator_set)
            return !known && readable && !unsaved && faults.empty();
        observe(p);
        return hasCache() && (!known || book.covers(owner));
    }
    bool canRecord(const SimDigest& owner) const {
        return readable && (book.size()<limit || book.index(owner)<limit);
    }
    // Phone task only. An imported or uncommitted choice is not evidence
    // of a previously confirmed manual network for this SIM.
    std::string savedGsm(const SimDigest& owner) const {
        if (!readable || unsaved || !faults.empty() || same(owner,SimDigest{})) return {};
        const auto i=book.index(owner);
        if (i>=book.size() || (waiting & (1u<<i))) return {};
        const auto& p=book[i];
        if (!p.operator_set || (p.operator_act!=0 && p.operator_act!=3)) return {};
        return p.operator_plmn;
    }
    ProfileState pending(NetworkProfile& p, bool deferGsm=false) {
        applying=0;
        checking=false;
        if (!canRecord(p.owner)) return ProfileState::Failed;
        const auto pos=book.index(p.owner);
        if (pos<book.size()) {
            const auto bit=uint8_t(1u<<pos);
            if (!((waiting|selected) & bit) && book[pos].operator_plmn.empty()) return ProfileState::None;
            // A newer manual write may have reached the modem but failed
            // to reach NVS. Never replay a stale profile over that choice.
            if (unsaved) return ProfileState::Failed;
            for (size_t i=0;i<faults.size();i+=33)
                if (!std::memcmp(faults.data()+i,p.owner.bytes,32)) return ProfileState::Failed;
            applying=waiting & bit;
            p=book[pos];
            // COPS manual selection is volatile. Reapply only this SIM's
            // explicit PLMN on a normal boot, alongside any selected APN.
            checking=!applying;
            if (checking) {
                p.ims=p.mode=-1;
                if (!(selected & bit)) { p.apn.clear(); p.ipv4=false; }
                // Manual GSM selection requires a registered baseline.
                // Defer the volatile replay only in this working
                // copy, never an import, the APN or the stored selection.
                if (deferGsm && p.operator_set && (p.operator_act==0 || p.operator_act==3)) {
                    p.operator_plmn.clear();
                    p.operator_act=-1;
                    p.operator_set=false;
                    if (p.apn.empty()) {
                        checking=false;
                        return ProfileState::None;
                    }
                }
                if (p.operator_plmn.empty()) p.operator_set=false;
            }
        } else {
            if (!waiting) return result==ProfileState::Unavailable && faults.empty()
                ? ProfileState::Unavailable : ProfileState::None;
            // Provide the real owner so the modem can reject the mismatch
            // and suppress ordinary first-boot auto-configuration.
            for (size_t i=0;i<book.size();++i)
                if (waiting & (1u<<i)) { p=book[i]; break; }
        }
        return ProfileState::Waiting;
    }
    void progress(ProfileState value) {
        const bool complete=value==ProfileState::Applied || value==ProfileState::Mismatch;
        if (checking) {
            if (complete) value=ProfileState::None;
            if (value!=ProfileState::Applying) checking=false;
        } else if (complete) {
            const uint8_t left=waiting & ~applying;
            if (!applying || left==waiting || !receipt(waitName,left)) value=ProfileState::Failed;
            else waiting=left;
            applying=0;
        }
        result=value;
        publish();
    }
    void incomplete(const SimDigest& owner,uint8_t fields) {
        if (readable && !fault(owner,fields,true)) readable=false;
        publish();
    }
    void observe(const NetworkProfile& p,bool chosen=false) {
        if (!canRecord(p.owner)) return;
        const auto pos=book.index(p.owner);
        // A diagnostic read must not replace a profile awaiting its SIM.
        // A later confirmed user choice supersedes just that one field.
        // Keep the receipt pending for verification of the remaining fields.
        if (!chosen && waiting && (pos==book.size() || (waiting & (1u<<pos)))) return;
        if (!chosen && (selected & (1u<<pos)) && !p.apn.empty() &&
            (p.apn!=book[pos].apn || p.ipv4!=book[pos].ipv4)) {
            // A reset or a different SIM can replace the modem's single
            // CID 1 before this SIM gets its next opportunity to attach.
            if (p.ims>=0 || p.mode>=0 || p.operator_set) {
                auto switches=p;
                phonejournal::wipe(switches.apn);
                switches.apn.clear();
                switches.ipv4=false;
                observe(switches);
            }
            return;
        }
        bool changed;
        if (!book.merge(p,changed)) {
            readable=false;
        } else {
            if (chosen && !p.apn.empty() && !(selected & (1u<<pos))) {
                selected|=1u<<pos;
                selectionDirty=true;
            }
            if (changed || unsaved) unsaved=!store();
            if (!unsaved && selectionDirty)
                unsaved=selectionDirty=!receipt(apnName,selected);
            const uint8_t fields=uint8_t((p.apn.empty()?0:1) | (p.ims>=0?2:0) |
                                         (p.mode>=0?4:0) | (p.operator_set?8:0));
            if (unsaved) {
                if (!fault(p.owner,fields,true)) readable=false;
            } else {
                if (!fault(p.owner,fields,false)) readable=false;
                if (result==ProfileState::Unavailable) result=ProfileState::None;
            }
        }
        publish();
    }
};
} // namespace jacce::fw::profiles

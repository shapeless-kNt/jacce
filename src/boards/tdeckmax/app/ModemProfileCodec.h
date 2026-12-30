#pragma once

#include "PhoneRecordCodec.h"
#include "modem/ModemPlatform.h"
#include "modem/PdpContext.h"
#include <cstring>
#include <memory>
#include <new>

namespace jacce::fw::profiles {
using modem::NetworkProfile;
using modem::ProfileState;
using modem::SimDigest;

inline constexpr char space[]="jacce_sim";
inline constexpr char tableName[]="air_v1", keyName[]="air_key", waitName[]="air_wait";
inline constexpr char context[]="jacce.modem.network.v1";
inline constexpr size_t limit=8;
inline constexpr size_t maxBytes=3+2*(phonejournal::kNonce+phonejournal::kTag+5+limit*(36+62+8));

inline bool same(const SimDigest& a,const SimDigest& b) {
    return std::memcmp(a.bytes,b.bytes,sizeof a.bytes)==0;
}

inline bool valid(const NetworkProfile& p) {
    if (p.operator_plmn.empty()) {
        if (p.operator_act!=-1) return false;
    } else if (!p.operator_set || (p.operator_plmn.size()!=5 && p.operator_plmn.size()!=6) ||
               p.operator_plmn.find_first_not_of("0123456789")!=std::string::npos ||
               (p.operator_act!=-1 && p.operator_act!=0 && p.operator_act!=3 && p.operator_act!=7))
        return false;
    return !same(p.owner,SimDigest{}) &&
        (p.apn.empty() ? !p.ipv4 : modem::apn::internet(p.apn)) &&
        (p.ims==-1 || p.ims==0 || p.ims==1) &&
        (p.mode==-1 || p.mode==2 || p.mode==13 || p.mode==38) &&
        (!p.apn.empty() || p.ims!=-1 || p.mode!=-1 || p.operator_set);
}

// The index is stable across power cuts and SIM swaps. No eviction or
// replacement of a different SIM. Do not retain ICCID, IMSI or AT text.
struct Book {
private:
    // Allocate once, outside the boot stack. Never reallocate and leave
    // stale short APN strings behind when adding another SIM.
    std::unique_ptr<NetworkProfile[]> items;
    size_t used=0;
    bool allocate() {
        if (!items) items.reset(new(std::nothrow) NetworkProfile[limit]);
        return bool(items);
    }
public:
    ~Book() {
        if (items) for (size_t i=0;i<limit;++i) {
            phonejournal::wipe(items[i].apn);
            phonejournal::wipe(items[i].operator_plmn);
        }
    }
    const NetworkProfile& operator[](size_t i) const { return items[i]; }
    size_t size() const { return used; }
    size_t index(const SimDigest& d) const {
        for (size_t i=0;i<used;++i) if (same(items[i].owner,d)) return i;
        return used;
    }
    uint8_t mask() const { return uint8_t((1u<<used)-1u); }
    bool covers(const SimDigest& owner) const {
        const auto i=index(owner);
        return i<used && !items[i].apn.empty();
    }
    bool merge(const NetworkProfile& update,bool& changed) {
        if (!valid(update)) return false;
        const auto i=index(update.owner);
        if (i==used) {
            if (i>=limit || !allocate()) return false;
            items[used++]=update;
            changed=true;
            return true;
        }
        auto& current=items[i];
        changed=false;
        if (!update.apn.empty() && (current.apn!=update.apn || current.ipv4!=update.ipv4)) {
            phonejournal::wipe(current.apn);
            current.apn=update.apn;
            current.ipv4=update.ipv4;
            changed=true;
        }
        if (update.ims!=-1 && current.ims!=update.ims) { current.ims=update.ims; changed=true; }
        if (update.mode!=-1 && current.mode!=update.mode) { current.mode=update.mode; changed=true; }
        if (update.operator_set && (!current.operator_set || current.operator_plmn!=update.operator_plmn ||
                                    current.operator_act!=update.operator_act)) {
            current.operator_set=true;
            phonejournal::wipe(current.operator_plmn);
            current.operator_plmn=update.operator_plmn;
            current.operator_act=update.operator_act;
            changed=true;
        }
        return true;
    }

    // Keep JMP1 until a SIM has an explicit operator choice. JMP2 appends
    // 0xff (unknown), zero (automatic), or a 5/6 digit length, PLMN and
    // AcT per profile. Keep leading zeroes, including a three-digit MNC.
    bool seal(const uint8_t* key,const uint8_t* nonce,std::string& line) const {
        if (!used || used>limit) return false;
        bool operators=false;
        for (size_t i=0;i<used;++i) operators|=items[i].operator_set;
        std::string plain(operators?"JMP\2":"JMP\1",4);
        plain.reserve(5+used*(36+62+8));
        plain+=char(used);
        for (size_t i=0;i<used;++i) {
            const auto& p=items[i];
            plain.append(reinterpret_cast<const char*>(p.owner.bytes),32);
            plain+=char(p.ims); plain+=char(p.mode); plain+=char(p.ipv4);
            plain+=char(p.apn.size()); plain+=p.apn;
            if (operators) {
                plain+=char(p.operator_set?p.operator_plmn.size():255);
                if (!p.operator_plmn.empty()) { plain+=p.operator_plmn; plain+=char(p.operator_act); }
            }
        }
        const bool ok=phonejournal::seal(key,nonce,context,plain,line);
        phonejournal::wipe(plain);
        return ok;
    }
    bool open(const uint8_t* key,std::string_view line) {
        if (used || line.size()>maxBytes) return false;
        std::string plain;
        // A malformed final record must never leave the earlier SIMs
        // visible or affect a subsequent attempt with a different image.
        Book candidate;
        const bool ok=phonejournal::open(key,context,line,plain) && candidate.decode(plain);
        phonejournal::wipe(plain);
        if (ok) {
            items=std::move(candidate.items);
            used=candidate.used;
        }
        return ok;
    }
private:
    bool decode(std::string_view data) {
        if (data.size()<5 || data.substr(0,3)!="JMP" || (data[3]!=1 && data[3]!=2)) return false;
        const bool operators=data[3]==2;
        const auto count=uint8_t(data[4]);
        if (!count || count>limit) return false;
        data.remove_prefix(5);
        if (!allocate()) return false;
        for (unsigned i=0;i<count;++i) {
            if (data.size()<36 || uint8_t(data[34])>1) return false;
            auto& p=items[used];
            std::memcpy(p.owner.bytes,data.data(),32);
            p.ims=int8_t(data[32]); p.mode=int8_t(data[33]); p.ipv4=data[34]!=0;
            const size_t n=uint8_t(data[35]);
            data.remove_prefix(36);
            if (n>62 || data.size()<n || index(p.owner)!=used) return false;
            p.apn.assign(data.data(),n);
            data.remove_prefix(n);
            if (operators) {
                if (data.empty()) return false;
                const auto digits=uint8_t(data[0]);
                data.remove_prefix(1);
                p.operator_set=digits!=255;
                if (p.operator_set && digits) {
                    if ((digits!=5 && digits!=6) || data.size()<=digits) return false;
                    p.operator_plmn.assign(data.data(),digits);
                    p.operator_act=int8_t(data[digits]);
                    data.remove_prefix(digits+1);
                }
            }
            if (!valid(p)) return false;
            ++used;
        }
        return data.empty();
    }
};
} // namespace jacce::fw::profiles

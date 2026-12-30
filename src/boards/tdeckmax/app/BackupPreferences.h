#pragma once

#include "BackupStream.h"
#include "ModemProfileCodec.h"
#include <nvs.h>
#include <mbedtls/platform_util.h>
#include <cstring>

namespace jacce::fw::backup {
// Use NVS's public, typed interface. No offset from the archive ever
// addresses flash. Preserve the destination's calibration, SDK state,
// boot guards and our own recovery journal.
class PreferencesImage {
    struct Entry {
        char space[16], name[16];
        uint8_t type, reserved;
        uint16_t length;
    };
    static_assert(sizeof(Entry)==36);
    static constexpr unsigned Limit = 630; // five NVS pages
    static constexpr size_t Capacity = 48*1024;
    uint32_t used=0;
    uint8_t data[Capacity];
    uint8_t scratch[0x5000];

    struct Handle {
        nvs_handle_t id=0;
        bool open(const char* ns,nvs_open_mode_t mode) { return nvs_open(ns,mode,&id)==ESP_OK; }
        ~Handle() { if (id) nvs_close(id); }
    };

    static bool owned(const char* ns) {
        return !std::strcmp(ns,"nimble_bond") ||
            (!std::strncmp(ns,"jacce_",6) && std::strcmp(ns,"jacce_bb") &&
             std::strcmp(ns,"jacce_btguard") && std::strcmp(ns,"jacce_boot"));
    }
    static bool validName(const char name[16]) {
        return name[0] && std::memchr(name,0,16);
    }
    static bool validValue(const Entry& e,const uint8_t* v) {
        switch (e.type) {
        case NVS_TYPE_U8:  case NVS_TYPE_I8:  return e.length==1;
        case NVS_TYPE_U16: case NVS_TYPE_I16: return e.length==2;
        case NVS_TYPE_U32: case NVS_TYPE_I32: return e.length==4;
        case NVS_TYPE_U64: case NVS_TYPE_I64: return e.length==8;
        case NVS_TYPE_STR: return e.length && e.length<=4000 && !v[e.length-1] &&
                                  !std::memchr(v,0,e.length-1);
        case NVS_TYPE_BLOB: return e.length<=0x5000;
        default: return false;
        }
    }

    // Aligned locals are required even on an unaligned wire boundary.
    static bool transfer(nvs_handle_t h,Entry& e,uint8_t* value,bool save) {
        size_t n=0x5000;
        switch (e.type) {
#define JBK_SCALAR(tag, suffix, T) case NVS_TYPE_##tag: { \
            T x{}; \
            if (save) { std::memcpy(&x,value,sizeof x); return nvs_set_##suffix(h,e.name,x)==ESP_OK; } \
            if (nvs_get_##suffix(h,e.name,&x)!=ESP_OK) return false; \
            std::memcpy(value,&x,sizeof x); n=sizeof x; break; }
        JBK_SCALAR(U8,u8,uint8_t)
        JBK_SCALAR(I8,i8,int8_t)
        JBK_SCALAR(U16,u16,uint16_t)
        JBK_SCALAR(I16,i16,int16_t)
        JBK_SCALAR(U32,u32,uint32_t)
        JBK_SCALAR(I32,i32,int32_t)
        JBK_SCALAR(U64,u64,uint64_t)
        JBK_SCALAR(I64,i64,int64_t)
#undef JBK_SCALAR
        case NVS_TYPE_STR:
            if (save) return nvs_set_str(h,e.name,reinterpret_cast<char*>(value))==ESP_OK;
            if (nvs_get_str(h,e.name,reinterpret_cast<char*>(value),&n)!=ESP_OK) return false;
            break;
        case NVS_TYPE_BLOB:
            if (save) return nvs_set_blob(h,e.name,value,e.length)==ESP_OK;
            if (nvs_get_blob(h,e.name,value,&n)!=ESP_OK) return false;
            break;
        default: return false;
        }
        if (n>0x5000) return false;
        e.length=uint16_t(n);
        return true;
    }

    template<class Visitor> static bool enumerate(Visitor visit) {
        nvs_iterator_t it=nullptr;
        esp_err_t rc=nvs_entry_find("nvs",nullptr,NVS_TYPE_ANY,&it);
        while (rc==ESP_OK) {
            nvs_entry_info_t item{};
            if (nvs_entry_info(it,&item)!=ESP_OK || (owned(item.namespace_name) && !visit(item))) {
                nvs_release_iterator(it);
                return false;
            }
            rc=nvs_entry_next(&it);
        }
        nvs_release_iterator(it);
        return rc==ESP_ERR_NVS_NOT_FOUND;
    }

    template<class Visitor> bool walk(Visitor visit) {
        bool auth=false;
        unsigned count=0;
        for (size_t pos=0;pos<used;) {
            Entry e;
            if (++count>Limit || used-pos<sizeof e) return false;
            std::memcpy(&e,data+pos,sizeof e);
            pos+=sizeof e;
            if (!validName(e.space) || !validName(e.name) || !owned(e.space) || e.reserved ||
                e.length>used-pos || !validValue(e,data+pos)) return false;
            if (!std::strcmp(e.space,"jacce_auth") && !std::strcmp(e.name,"record")) {
                if (auth || e.type!=NVS_TYPE_BLOB || e.length!=56 || std::memcmp(data+pos,"BPC\1",4))
                    return false;
                auth=true;
            }
            if (!visit(e,data+pos)) return false;
            pos+=e.length;
        }
        return auth;
    }

    bool valid() {
        size_t end=0;
        return walk([&](const Entry& e,uint8_t*) {
            for (size_t p=0;p<end;) {
                Entry prev;
                std::memcpy(&prev,data+p,sizeof prev);
                if (!std::strcmp(prev.space,e.space) && !std::strcmp(prev.name,e.name)) return false;
                p+=sizeof prev+prev.length;
            }
            end+=sizeof e+e.length;
            return true;
        });
    }

    // Namespace IDs survive nvs_erase_all(). Track each one once, including
    // empty namespaces that can be reopened but do not appear in an iterator.
    bool remember(const char* name,size_t& end,bool& added) {
        added=false;
        for (size_t i=0;i<end;i+=16)
            if (!std::strcmp(reinterpret_cast<char*>(scratch+i),name)) return true;
        if (end+16>sizeof scratch) return false;
        std::strcpy(reinterpret_cast<char*>(scratch+end),name);
        end+=16;
        added=true;
        return true;
    }

    static size_t units(size_t bytes) { return (bytes+31)/32; }
    static unsigned priority(const Entry& e) {
        // Strings cannot cross page boundaries. Blobs may span pages but
        // IDF skips a short first chunk smaller than 1/10 of a data page.
        const auto n=units(e.length);
        if (e.type==NVS_TYPE_STR) return unsigned(14+n);
        if (e.type==NVS_TYPE_BLOB) return unsigned(1+(n>13 ? 13 : n));
        return 0;
    }

public:
    ~PreferencesImage() { mbedtls_platform_zeroize(this,sizeof *this); }
    bool capture() {
        used=0;
        return enumerate([&](const nvs_entry_info_t& item) {
            Handle h;
            Entry e{};
            std::memcpy(e.space,item.namespace_name,sizeof e.space);
            std::memcpy(e.name,item.key,sizeof e.name);
            e.type=uint8_t(item.type);
            if (!h.open(e.space,NVS_READONLY) || !transfer(h.id,e,scratch,false) ||
                sizeof e+e.length>Capacity-used) return false;
            std::memcpy(data+used,&e,sizeof e); used+=sizeof e;
            std::memcpy(data+used,scratch,e.length); used+=e.length;
            return true;
        }) && valid();
    }
    bool write(Writer& out) const {
        return out.write(&used,sizeof used) && out.write(data,used);
    }
    bool read(Reader& in) {
        return in.read(&used,sizeof used) && used<=Capacity && in.read(data,used) && valid();
    }
    // Only the exported copy is armed. The live source, the rollback
    // preferences and their existing per-SIM receipts are never edited.
    bool modemProfiles(uint8_t version,bool exporting=false) {
        const uint8_t* key=nullptr;
        std::string_view sealed;
        uint8_t* pending=nullptr;
        const uint8_t* selected=nullptr;
        profiles::SimDigest owner;
        bool hasOwner=false,hasVolume=false;
        if (!walk([&](const Entry& e,uint8_t* value) {
            if (version>=4 && !std::strcmp(e.space,"jacce_ui") && !std::strcmp(e.name,"call_vol")) {
                hasVolume=true;
                return e.type==NVS_TYPE_U8 && e.length==1 && *value<=5;
            }
            if (std::strcmp(e.space,profiles::space)) return true;
            if (!std::strcmp(e.name,profiles::keyName)) {
                if (e.type!=NVS_TYPE_BLOB || e.length!=phonejournal::kKey) return false;
                key=value;
            } else if (!std::strcmp(e.name,profiles::tableName)) {
                if (e.type!=NVS_TYPE_BLOB || !e.length || e.length>profiles::maxBytes) return false;
                sealed={reinterpret_cast<const char*>(value),e.length};
            } else if (!std::strcmp(e.name,profiles::waitName)) {
                if (e.type!=NVS_TYPE_U8) return false;
                pending=value;
            } else if (!std::strcmp(e.name,"air_apn")) {
                if (e.type!=NVS_TYPE_U8) return false;
                selected=value;
            } else if (version>=4 && !std::strcmp(e.name,"air_fault")) {
                if (e.type!=NVS_TYPE_BLOB || e.length!=33 || value[32]!=0) return false;
            } else if (version>=4 && !std::strcmp(e.name,"pdp_owner")) {
                if (e.type!=NVS_TYPE_BLOB || e.length!=sizeof owner.bytes) return false;
                std::memcpy(owner.bytes,value,sizeof owner.bytes);
                hasOwner=true;
            }
            return true;
        })) return false;
        if (version<4) return !key && sealed.empty() && !pending && !selected;
        // The first JBK4 writer could omit this key. Accept those copies,
        // but never publish a new file without a confirmed call level.
        if ((exporting || version>=5) && !hasVolume) return false;
        if (sealed.empty()) return !key && !pending && !hasOwner && !selected;
        profiles::Book book;
        if (!key || !book.open(key,sealed) || (hasOwner && !book.covers(owner))) return false;
        if (selected) {
            if (*selected & ~book.mask()) return false;
            for (size_t i=0;i<book.size();++i)
                if ((*selected & (1u<<i)) && book[i].apn.empty()) return false;
        }
        if (!exporting) return pending && *pending==book.mask();
        if (!pending) {
            Entry e{};
            std::strcpy(e.space,profiles::space);
            std::strcpy(e.name,profiles::waitName);
            e.type=NVS_TYPE_U8; e.length=1;
            if (used+sizeof e+1>Capacity) return false;
            std::memcpy(data+used,&e,sizeof e);
            used+=sizeof e;
            pending=data+used++;
        } else if (*pending & ~book.mask()) return false;
        *pending=book.mask();
        return valid();
    }
    // The iterator is not ordered, and writes to later namespaces can
    // trigger NVS garbage collection. Compare the complete live key set
    // after the last commit and on recovery, not just each immediate write.
    bool matches() {
        size_t current=0,expected=0;
        if (!enumerate([&](const nvs_entry_info_t&) { ++current; return true; })) return false;
        return walk([&](Entry e,uint8_t* value) {
            ++expected;
            Handle h;
            const auto length=e.length;
            return h.open(e.space,NVS_READONLY) && transfer(h.id,e,scratch,false) &&
                length==e.length && !std::memcmp(value,scratch,length);
        }) && expected==current;
    }

    // Admission check for a NEW transaction, before the Undo marker or
    // any namespace allocation. Never apply this to recovery: its marker
    // already exists and the live settings may have been partly replaced.
    bool fitsRestore(size_t journalBytes) {
        constexpr size_t page=126; // IDF 5.5 NVS uses 32-byte entries in 4 KiB
        nvs_stats_t stats{};
        if (nvs_get_stats("nvs",&stats)!=ESP_OK || stats.total_entries<2*page ||
            stats.total_entries%page || stats.namespace_count>254 ||
            stats.used_entries>stats.total_entries-page ||
            stats.available_entries>stats.total_entries-page-stats.used_entries) return false;

        size_t names=0,reclaimed=0;
        if (!enumerate([&](const nvs_entry_info_t& item) {
            bool added;
            if (!remember(item.namespace_name,names,added)) return false;
            if (!added) return true;
            Handle h;
            size_t n=0;
            // Count only values, never the permanent namespace ID.
            if (!h.open(item.namespace_name,NVS_READONLY) ||
                nvs_get_used_entry_count(h.id,&n)!=ESP_OK || n>stats.used_entries-reclaimed) return false;
            reclaimed+=n;
            return true;
        })) return false;

        size_t missing=0,needed=0;
        bool table=false,selection=false;
        const auto countSpace=[&](const char* name) {
            bool added;
            if (!remember(name,names,added)) return false;
            if (!added) return true;
            Handle h;
            const auto rc=nvs_open(name,NVS_READONLY,&h.id);
            if (rc==ESP_ERR_NVS_NOT_FOUND) ++missing;
            return rc==ESP_OK || rc==ESP_ERR_NVS_NOT_FOUND;
        };
        if (!countSpace("jb_replay") || !walk([&](const Entry& e,uint8_t*) {
            needed+=e.type==NVS_TYPE_STR ? 1+units(e.length) :
                    e.type==NVS_TYPE_BLOB ? 2+units(e.length) : 1;
            if (!std::strcmp(e.space,profiles::space)) {
                table|=!std::strcmp(e.name,profiles::tableName);
                selection|=!std::strcmp(e.name,"air_apn");
            }
            return countSpace(e.space);
        }) || missing>254-stats.namespace_count) return false;
        if (table && !selection) ++needed; // first boot migrates early JBK4 receipts

        // available_entries already excludes the GC page. Each additional
        // blob chunk occupies a header and fills a page. Keep headroom for
        // the next marker while the previous one is still live. The page
        // with most reclaimable entries must fit its data plus chunk header.
        const size_t pages=stats.total_entries/page-1;
        const size_t marker=2+units(journalBytes);
        const size_t reserve=1+pages*units(journalBytes);
        const size_t overhead=missing+marker+pages-1;
        return stats.available_entries>=overhead+1 &&
               stats.available_entries>=missing+reserve &&
               stats.available_entries+reclaimed>=needed+overhead+(reserve>marker ? reserve : marker);
    }

    bool replace() {
        // Never mutate NVS under a live iterator. Removing complete app
        // namespaces also removes settings created *after* the snapshot.
        size_t names=0;
        if (!valid() || !enumerate([&](const nvs_entry_info_t& item) {
            bool added;
            return remember(item.namespace_name,names,added);
        })) return false;
        const size_t previous=names;
        // Allocate new namespace IDs before removing old values. They must
        // not occupy the space needed to put the old strings back on Undo.
        if (!walk([&](const Entry& e,uint8_t*) {
            bool added;
            Handle h;
            return remember(e.space,names,added) && (!added || h.open(e.space,NVS_READWRITE));
        })) return false;
        for (size_t i=0;i<previous;i+=16) {
            Handle h;
            if (!h.open(reinterpret_cast<char*>(scratch+i),NVS_READWRITE) ||
                nvs_erase_all(h.id)!=ESP_OK || nvs_commit(h.id)!=ESP_OK) return false;
        }
        // Largest contiguous allocations first, scalars last. Scan only
        // occupied size classes without another per-key RAM allocation.
        unsigned group=UINT16_MAX;
        for (;;) {
            unsigned next=0;
            if (!walk([&](Entry e,uint8_t* value) {
                const auto rank=priority(e);
                if (rank<group && rank>next) next=rank;
                if (rank!=group) return true;
                Handle h;
                const auto n=e.length;
                return h.open(e.space,NVS_READWRITE) && transfer(h.id,e,value,true) &&
                    nvs_commit(h.id)==ESP_OK && transfer(h.id,e,scratch,false) &&
                    n==e.length && !std::memcmp(value,scratch,n);
            })) return false;
            if (!group) break;
            group=next;
        }
        return matches();
    }
};
}

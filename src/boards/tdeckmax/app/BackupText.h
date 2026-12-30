#pragma once
#include "BackupArchive.h"
#include <mbedtls/base64.h>
#include <memory>
#include <new>

namespace jacce::fw::backup {

// JBK5 uses the same bounded ASCII records twice. The decrypted document
// groups preferences and file streams by name. The SD document contains
// only the public envelope header and authenticated ciphertext. Neither
// document depends on file seek, source offsets or an in-memory archive.
class TextStream final : public Writer, public Reader {
    static constexpr size_t block=3072, width=block/3*4;
    struct Buffer {
        uint8_t bytes[block], line[4+width+1], canonical[width+1];
        ~Buffer() { mbedtls_platform_zeroize(this,sizeof *this); }
    };
    std::unique_ptr<Buffer> b;
    Reader* src=nullptr;
    Writer* dst=nullptr;
    size_t pos=0,used=0;
    bool shortLine=false;
    static constexpr char hex[]="0123456789abcdef";
    bool flush() {
        if (!used) return true;
        auto* p=b->line;
        for (unsigned i=0;i<3;i++) p[i]=hex[(used>>(8-4*i))&15];
        p[3]=':';
        size_t n;
        if (mbedtls_base64_encode(p+4,width+1,&n,b->bytes,used)) return false;
        p[4+n]='\n';
        used=0;
        return dst->write(p,5+n);
    }
    bool next() {
        auto* p=b->line;
        if (shortLine || !src->read(p,4) || p[3]!=':') return false;
        size_t length=0;
        for (unsigned i=0;i<3;i++) {
            const char* digit=std::strchr(hex,p[i]);
            if (!p[i] || !digit) return false;
            length=length*16+size_t(digit-hex);
        }
        if (!length || length>block) return false;
        const size_t n=4*((length+2)/3);
        size_t check;
        // Reject whitespace, alternate pad bits, hidden bytes and any
        // change to line boundaries, even if a lenient decoder accepts it.
        if (!src->read(p,n+1) || p[n]!='\n' ||
            mbedtls_base64_decode(b->bytes,block,&used,p,n) || used!=length ||
            mbedtls_base64_encode(b->canonical,width+1,&check,b->bytes,used) ||
            check!=n || std::memcmp(p,b->canonical,n)) return false;
        shortLine=length<block;
        pos=0;
        return true;
    }
public:
    bool begin(Reader* in,Writer* out) {
        src=in; dst=out;
        b.reset(new(std::nothrow) Buffer);
        return b && (bool(src)!=bool(dst));
    }
    bool write(const void* data,size_t n) override {
        const auto* p=static_cast<const uint8_t*>(data);
        while (n) {
            const size_t k=std::min(n,block-used);
            std::memcpy(b->bytes+used,p,k);
            used+=k; n-=k; p+=k;
            if (used==block && !flush()) return false;
        }
        return true;
    }
    bool read(void* data,size_t n) override {
        auto* p=static_cast<uint8_t*>(data);
        while (n) {
            if (pos==used && !next()) return false;
            const size_t k=std::min(n,used-pos);
            std::memcpy(p,b->bytes+pos,k);
            pos+=k; n-=k; p+=k;
        }
        return true;
    }
    bool section(const char* label) {
        const auto n=std::strlen(label);
        if (!b || n>width) return false;
        if (dst) return flush() && dst->write(label,n);
        shortLine=false;
        return pos==used && src->read(b->line,n) && !std::memcmp(b->line,label,n);
    }
};

inline constexpr char textHeader[]="jacceOS encrypted backup JBK5\n";
inline constexpr char body[]="[ciphertext]\n";
inline constexpr char preferences[]="jacceOS configuration 1\n[preferences]\n";
inline constexpr char internalFiles[]="[littlefs]\n";
inline constexpr char cardFiles[]="[microSD]\n";
inline constexpr char endText[]="[end]\n";
} // namespace jacce::fw::backup

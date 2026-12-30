#pragma once

#include "BackupStream.h"
#include <algorithm>
#include <cstring>
#include <mbedtls/gcm.h>
#include <mbedtls/platform_util.h>

namespace jacce::fw::backup {
// All generations share the board profile, KDF, chunk size and tag length.
// Only the authenticated payload layout changes. All integers little endian.
struct Header {
    uint8_t format[8] = {'J','B','K',5,'M','A','X',1};
    uint8_t salt[16]{};
    uint8_t prefix[8]{};

    bool legacy() const { return format[3]==1; }
    bool valid() const {
        return format[3]>=1 && format[3]<=5 && !std::memcmp(format,"JBK",3) &&
               !std::memcmp(format+4,"MAX\1",4);
    }
};
static_assert(sizeof(Header)==32);

struct Secret {
    uint8_t bytes[32]{};
    ~Secret() { mbedtls_platform_zeroize(bytes,sizeof bytes); }
};

struct Buffers {
    static constexpr size_t Size = 16384;
    uint8_t plain[Size], cipher[Size];
    ~Buffers() { mbedtls_platform_zeroize(this,sizeof *this); }
};

class Frames {
protected:
    Buffers& buf;
    mbedtls_gcm_context gcm;
    struct Aad {
        Header header;
        uint8_t number[4], length[4];
    } aad{};
    uint8_t nonce[12]{};
    uint32_t sequence = 0;
    bool ok;
    static void put32(uint8_t* p, uint32_t n) {
        for (unsigned i=0;i<4;i++) p[i]=uint8_t(n>>(8*i));
    }
    void frame() {
        put32(aad.number,sequence++);
        std::memcpy(nonce+8,aad.number,4);
    }
    Frames(Buffers& b,const Header& h,const Secret& k) : buf(b) {
        static_assert(sizeof(Aad)==40);
        aad.header=h;
        std::memcpy(nonce,h.prefix,8);
        mbedtls_gcm_init(&gcm);
        ok=h.valid() && mbedtls_gcm_setkey(&gcm,MBEDTLS_CIPHER_ID_AES,k.bytes,256)==0;
    }
    ~Frames() { mbedtls_gcm_free(&gcm); }
    Frames(const Frames&)=delete;
};

// Length zero is an authenticated terminal frame, required even if the
// preceding payload ends exactly at a chunk boundary.
class Encoder final : private Frames, public Writer {
    Writer& output;
    size_t used=0;
    bool flush() {
        if (!ok || sequence==UINT32_MAX) return false;
        put32(aad.length,used);
        frame();
        uint8_t tag[16];
        ok=!mbedtls_gcm_crypt_and_tag(&gcm,MBEDTLS_GCM_ENCRYPT,used,nonce,sizeof nonce,
            reinterpret_cast<const uint8_t*>(&aad),sizeof aad,buf.plain,buf.cipher,sizeof tag,tag)
            && output.write(aad.length,4) && (!used || output.write(buf.cipher,used))
            && output.write(tag,sizeof tag);
        used=0;
        return ok;
    }
public:
    Encoder(Writer& sink,Buffers& b,const Header& h,const Secret& k)
        : Frames(b,h,k),output(sink) { ok=ok && output.write(&h,sizeof h); }
    bool write(const void* src,size_t size) override {
        auto* p=static_cast<const uint8_t*>(src);
        while (ok && size) {
            const size_t n=std::min(size,Buffers::Size-used);
            std::memcpy(buf.plain+used,p,n);
            used+=n; p+=n; size-=n;
            if (used==Buffers::Size && !flush()) return false;
        }
        return ok;
    }
    bool finish() {
        const bool complete=ok && (!used || flush()) && flush();
        ok=false;
        return complete;
    }
};

class Decoder final : private Frames, public Reader {
    Reader& input;
    size_t pos=0, size=0;
    bool next() {
        if (!ok || sequence==UINT32_MAX || !input.read(aad.length,4)) return ok=false;
        uint32_t n=0;
        for (unsigned i=0;i<4;i++) n|=uint32_t(aad.length[i])<<(8*i);
        uint8_t tag[16];
        if (n>Buffers::Size || (n && !input.read(buf.cipher,n)) || !input.read(tag,sizeof tag))
            return ok=false;
        frame();
        pos=0; size=n;
        return ok=!mbedtls_gcm_auth_decrypt(&gcm,n,nonce,sizeof nonce,
            reinterpret_cast<const uint8_t*>(&aad),sizeof aad,tag,sizeof tag,buf.cipher,buf.plain);
    }
public:
    // The caller has consumed the fixed-size header to derive the key.
    Decoder(Reader& src,Buffers& b,const Header& h,const Secret& k)
        : Frames(b,h,k),input(src) {}
    bool read(void* dest,size_t count) override {
        auto* p=static_cast<uint8_t*>(dest);
        while (ok && count) {
            if (pos==size && (!next() || !size)) return ok=false;
            const size_t n=std::min(count,size-pos);
            std::memcpy(p,buf.plain+pos,n);
            pos+=n; p+=n; count-=n;
        }
        return ok;
    }
    // The underlying reader must also check for physical EOF.
    bool finish() {
        const bool complete=ok && pos==size && next() && !size;
        ok=false;
        return complete;
    }
};
}

#ifndef JACCE_BACKUP_SD_ROOT
#define JACCE_BACKUP_SD_ROOT "sd"
#endif
#include "BackupTransaction.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string_view>

#ifdef NDEBUG
#error Assertions required
#endif

using namespace jacce::fw::backup;
namespace fs=std::filesystem;
static_assert(std::string_view(JACCE_BACKUP_SD_ROOT)=="sd");

namespace {
void selected(const char* expected) {
    const auto* path=selectedArchive();
    assert(path && !std::strcmp(path,expected));
}
std::string bytes(const char* path) {
    std::ifstream in(path,std::ios::binary);
    assert(in);
    return {std::istreambuf_iterator<char>(in),{}};
}
void copyAt(const char* path,uint8_t version,uint8_t serial) {
    FileStream file;
    assert(file.open(path,true));
    Header h;
    h.format[3]=version;
    h.prefix[0]=serial;
    Buffers buffers;
    Secret key;
    Encoder encoder(file,buffers,h,key);
    const uint32_t length=42;
    assert((version==5 ? encoder.write(preferences,sizeof preferences-1) :
            encoder.write(&length,sizeof length)) && encoder.finish() && file.finish());
}
void nextCopy(uint8_t serial) { copyAt(part,5,serial); }
void preflight(const char* expected,uint8_t version) {
    selected(expected);
    FileStream file;
    Header header;
    assert(file.open(selectedArchive()) && file.read(&header,sizeof header));
    assert(header.valid() && header.format[3]==version);
    Buffers buffers;
    Secret key;
    Decoder decoded(file,buffers,header,key);
    if (version==5) {
        char label[sizeof preferences-1];
        assert(decoded.read(label,sizeof label) && !std::memcmp(label,preferences,sizeof label));
    } else {
        uint32_t first=0;
        assert(decoded.read(&first,sizeof first) && first==42);
    }
}
}

int main() {
    char tmp[]="/tmp/jacce-publish-XXXXXX";
    assert(mkdtemp(tmp));
    const auto before=fs::current_path();
    fs::current_path(tmp);
    fs::create_directory("sd");
    assert(!selectedArchive() && errno==ENOENT);
    for (uint8_t v=1;v<=4;++v) {
        copyAt(previous,v,v);
        const auto old=bytes(previous);
        preflight(previous,v);
        assert(recoverArchive() && !fs::exists(archive) && !fs::exists(previous));
        preflight(legacyArchive,v);
        assert(bytes(legacyArchive)==old);
        fs::remove(legacyArchive);
    }

    copyAt(legacyArchive,4,40);
    const auto original=bytes(legacyArchive);
    copyAt(previous,3,30);
    const auto old=bytes(previous);
    preflight(previous,3);
    assert(recoverArchive() && bytes(previous)==old && bytes(legacyArchive)==original);
    selected(previous);
    nextCopy(1);
    assert(publish());
    preflight(archive,5);
    assert(bytes(legacyArchive)==original);
    nextCopy(2);
    assert(publish() && !fs::exists(previous) && bytes(legacyArchive)==original);

    // Power cut after renaming .txt away but before installing .part.
    const auto active=bytes(archive);
    nextCopy(3);
    fs::rename(archive,previous);
    preflight(previous,5);
    assert(recoverArchive() && bytes(archive)==active && !fs::exists(part));
    selected(archive);
    // Power cut after installing .part but before removing .prev.
    nextCopy(4);
    const auto fresh=bytes(part);
    fs::rename(archive,previous);
    fs::rename(part,archive);
    assert(recoverArchive() && bytes(archive)==fresh && bytes(legacyArchive)==original);
    selected(archive);

    // Invalid .txt takes precedence over valid .prev and .jbk. Neither
    // recovery nor publication may overwrite a foreign file.
    std::ofstream(archive)<<"personal document";
    selected(archive);
    nextCopy(5);
    assert(!recoverArchive() && !publish() && bytes(archive)=="personal document");
    assert(bytes(previous)==active && bytes(legacyArchive)==original);
    fs::remove(archive);
    fs::create_directory(archive);
    assert(!selectedArchive() && errno==EINVAL && !recoverArchive() && !publish());
    fs::remove(archive);
    assert(recoverArchive() && bytes(archive)==active && !fs::exists(part));
    std::ofstream(previous)<<"foreign";
    nextCopy(6);
    assert(!publish() && bytes(previous)=="foreign" && bytes(archive)==active);
    assert(bytes(legacyArchive)==original);
    fs::remove(previous);
    copyAt(previous,3,30);
    std::ofstream(legacyArchive)<<"foreign";
    assert(!publish() && bytes(legacyArchive)=="foreign" && bytes(previous)==old);
    fs::current_path(before);
    fs::remove_all(tmp);
    std::puts("PASS .txt priority, .prev recovery by generation, preserved .jbk and interrupted rotation");
}

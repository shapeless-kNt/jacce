#!/usr/bin/env python3
"""Exercise the actual contact sync and atomic replacement with in-memory files."""
from pathlib import Path
import tempfile
import subprocess

core = Path(__file__).resolve().parents[1] / "src/core"
cpp = (core / "reticulum/AnnounceManager.cpp").read_text()
assert "return syncContact(*_sd, filename, source);" in cpp
impl = cpp[cpp.index("class ContactSource final"):cpp.index("template<class Visit> bool readNames")]
mock = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <cstring>
#include <algorithm>
using String = std::string;
void yield() {}
#define SD_PATH_CONTACTS "/jacce/contacts"
struct File {
    String* data = nullptr;
    size_t pos = 0;
    bool dir = false, shortRead = false, failSeek = false, failWrite = false;
    operator bool() const { return data != nullptr; }
    bool isDirectory() const { return dir; }
    size_t size() const { return data->size(); }
    bool seek(size_t at) { pos = at; return !failSeek; }
    size_t read(uint8_t* b, size_t n) {
        n = std::min(n, size()-pos);
        if (shortRead && n) --n;
        memcpy(b, data->data()+pos, n); pos+=n; return n;
    }
    size_t write(const uint8_t* b, size_t n) {
        if (failWrite) return 0;
        data->append(reinterpret_cast<const char*>(b), n); return n;
    }
    void close() { data = nullptr; }
    void flush() {}
};
#include "storage/AtomicStream.h"
const String name = "0123456789abcdef.json";
const String key = SD_PATH_CONTACTS "/" + name;
struct SDStore {
    std::map<String,String> files;
    int writes = 0, mutations = 0;
    bool dir = false, shortRead = false, failWrite = false, failRename = false;
    bool isReady() { return true; }
    bool ensureDir(const char*) { return true; }
    bool exists(const char* p) { return files.count(p); }
    File openFile(const char* p, const char* mode="r") {
        if (*mode=='w') {
            assert(p == key+".tmp"); ++writes; files[p].clear();
            return {&files[p],0,false,false,false,failWrite};
        }
        if (!exists(p)) return {};
        return {&files[p],0,p==key && dir,p==key && shortRead};
    }
    bool remove(const char* p) { ++mutations; return files.erase(p); }
    bool rename(const char* p, const char* q) {
        ++mutations;
        if ((failRename && p==key+".tmp") || !exists(p) || exists(q)) return false;
        files[q]=files.at(p); files.erase(p); return true;
    }
    auto writeAtomic(const char* p, const handheld::storage::AtomicSource& s) {
        assert(key==p);
        return handheld::storage::atomicStream(*this,p,s);
    }
};
'''
impl += r'''
#include <vector>
namespace handheld { void assertDeviceOwner() {} }
struct DiscoveredNode {
    bool saved = true, contactDirty = false, fail = false;
    int attempts = 0;
};
struct AnnounceManager {
    std::vector<DiscoveredNode> _nodes{128};
    bool _contactsDirty = true;
    bool saveContacts();
    bool persistContacts(bool);
    bool saveContact(DiscoveredNode& n) {
        ++n.attempts;
        if (n.fail) return false;
        n.contactDirty = false;
        return true;
    }
};
'''
impl += cpp[cpp.index("bool AnnounceManager::saveContacts()"):cpp.index("bool AnnounceManager::flushPending()")]
assert "if (rename && node.saved) node.contactDirty = _contactsDirty = true;" in cpp
assert "if (!commitContact(node.hash.toHex(), json)) return false;" in cpp
assert cpp.count("persistContacts(false)") == 2
cases = r'''
int main() {
    AnnounceManager book;
    auto& nodes = book._nodes;
    nodes[5].contactDirty = true;
    assert(book.persistContacts(false) && !book._contactsDirty);
    assert(book.persistContacts(false));
    for (size_t i=0;i<nodes.size();++i) assert(nodes[i].attempts==(i==5));
    nodes[6].contactDirty = nodes[6].fail = nodes[7].contactDirty = true;
    assert(!book.persistContacts(false) && book._contactsDirty);
    nodes[6].fail = false;
    assert(book.persistContacts(false) && !book._contactsDirty);
    assert(nodes[6].attempts==2 && nodes[7].attempts==1);
    nodes[8].saved = false;
    nodes[2].fail = true;
    assert(!book.saveContacts() && book._contactsDirty);
    nodes[2].fail = false;
    assert(book.persistContacts(false) && !book._contactsDirty);
    for (size_t i=0;i<nodes.size();++i)
        assert(nodes[i].attempts == (i!=8)+(i==2)+(i==5)+2*(i==6)+(i==7));
    puts("128 nodes: one rename -> one write attempt, selective retry and explicit full save passed");
    int tests = 0;
    for (int n : {1,511,512,513,1024,1025,32768}) {
        String data(n,'x');
        for (int j=0;j<n;++j) data[j]=char(j%251);
        for (int i=0;i<15;++i) {
            SDStore sd;
            File input{&data};
            sd.files[key]=data;
            switch (i) {
                case 0: break;
                case 1: sd.files.clear(); break;
                case 2: sd.files[key][0]^=1; break;
                case 3: sd.files[key][n-1]^=1; break;
                case 4: sd.files[key].pop_back(); break;
                case 5: sd.files[key]+='z'; break;
                case 6: sd.files[key+".tmp"]="partial"; break;
                case 7: sd.files[key+".bak"]="old"; break;
                case 8: sd.shortRead=true; break;
                case 9: sd.dir=true; break;
                case 10: input.failSeek=true; break;
                case 11: input.shortRead=true; break;
                case 12: sd.files[key]="old"; sd.failWrite=true; break;
                case 13: sd.files[key]="old"; sd.failRename=true; break;
                case 14: sd.files[key][n/2]^=1; break;
            }
            const auto prior = sd.files;
            const ContactSource src(input);
            const bool ok = syncContact(sd,name.c_str(),src);
            assert(ok == (i<10 || i==14));
            assert(sd.writes==(i==0?0:1));
            if (!i) assert(!sd.mutations);
            if (ok) assert(sd.files.size()==1 && sd.files.at(key)==data);
            else assert(sd.files==prior);
            ++tests;
        }
    }
    printf("%d mirror cases passed; identical files: zero writes, removes or renames\n",tests);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    (path / "FS.h").touch()
    (path / "test.cpp").write_text(mock + impl + cases)
    subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-fsanitize=undefined",
                    "-fno-sanitize-recover=all", "-I", str(core), "-I", tmp,
                    "test.cpp", "-o", "test"], cwd=tmp, check=True)
    subprocess.run([str(path / "test")], check=True)

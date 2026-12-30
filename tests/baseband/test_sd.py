#!/usr/bin/env python3
"""Verify the offline CLI against the board SD reader and host Mbed TLS.

Run with IDF_PATH set, passing the path of a host-built libmbedcrypto.a.
Only temporary directories are used. No network, modem or physical SD.
"""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
APP = ROOT / "src/boards/tdeckmax/app"
SOURCE = "A011B18V03A7682M7_A7682E_V102210927"
TARGET = "A011B15V01A7682M7_A7682E_V102210927"

HARNESS = r"""
#include <cassert>
#include <fstream>
#include <cstdlib>
#include <cstdio>
#include <string>
struct SharedSPILock {
    explicit SharedSPILock(unsigned=0) {}
    bool locked() const { return true; }
};
constexpr int CARD_NONE=0, FILE_READ=1;
unsigned pdMS_TO_TICKS(unsigned n) { return n; }
unsigned millis() { static unsigned t=0; return ++t; }
void delay(unsigned) {}
bool jacceServiceLink() {return true;}
struct File {
    std::ifstream in;
    explicit operator bool() const {return bool(in);}
    bool isDirectory() const {return false;}
    size_t size() {in.seekg(0,std::ios::end); auto n=in.tellg(); in.seekg(0); return size_t(n);}
    size_t read(uint8_t* d,size_t n) {
        in.read(reinterpret_cast<char*>(d),n);
        return size_t(in.gcount());
    }
    void close() {in.close();}
};
struct {
    int cardType() {return 1;}
    File open(const std::string& path,int mode) {
        assert(mode==FILE_READ && (path=="/lfota.bin" || path=="/jacce/lfota.txt"));
        return File{std::ifstream("."+path,std::ios::binary)};
    }
} SD;
"""

CHECK = r"""
int main(int argc,char** argv) {
    assert(argc==3);
    using namespace jacce::fw::baseband::ota;
    using namespace jacce::modem::package;
    const std::string source=argv[1],target=argv[2];
    assert(download({source,"wifi"})==State::Manifest);
    assert(download({"A011B18A7682M7",""})==State::Ready && verifiedTarget==target);
    status=State::Ready;
    assert(select());
    Staged stage{takePin()};
    assert(stage.pin.size()==64 && takePin().empty());
    Upload upload;
    assert(stage.prepare(source,upload) && stage.local && upload.target==target);
    assert(upload.action=="DOWNGRADE" && upload.approval=="SIMCOM-CASE123");
    Pages data;
    assert(data.reserve(upload.size,std::malloc,std::free) && stage.read(data));
    upload.used=upload.size;
    assert(upload.complete(data,hashPages(data)));
    // The pinned manifest must reject even a valid change to the case number.
    std::ifstream input("jacce/lfota.txt",std::ios::binary);
    std::string plan((std::istreambuf_iterator<char>(input)),{});
    input.close();
    auto other=plan;
    other[other.find("CASE123")]='X';
    std::ofstream("jacce/lfota.txt",std::ios::binary)<<other;
    Upload swapped;
    assert(!stage.prepare(source,swapped));
    std::ofstream("jacce/lfota.txt",std::ios::binary)<<plan;
    std::fstream payload("lfota.bin",std::ios::in|std::ios::out|std::ios::binary);
    payload.seekp(std::streamoff(upload.size-1));
    payload.put(char(*data.at(upload.size-1,1)^1));
    payload.close();
    assert(download({source,""})==State::Digest);
    assert(std::remove("lfota.bin")==0 && download({source,""})==State::Storage);
    // No new reads from the card during post-consent verification.
    assert(upload.complete(data,hashPages(data)));
    *data.at(upload.size-1,1)^=1;
    assert(!upload.complete(data,hashPages(data)));
    std::puts("PASS CLI to SD, independent SHA-256, pinned manifest and immutable staged image");
}
"""


def main(library):
    source = (APP / "BasebandOta.cpp").read_text()
    # Keep production parsing, I/O, hashing and handoff. Any attempt to fetch
    # via HTTP is a test failure. No networking or RTOS headers are needed.
    first = source.index("namespace jacce::fw::baseband::ota")
    core = (source[first:source.index("struct Client {")]
            + source[source.index("bool expired("):source.index("State fetch(")]
            + "template<class... T> State fetch(T&&...) { std::abort(); }\n"
            + source[source.index("State download("):source.index("void worker(")]
            + "}\n"
            + source[source.index("State state()"):source.index("bool start(")]
            + source[source.index("bool select()"):])
    headers = ('#include "BasebandOta.h"\n#include "BasebandPlan.h"\n'
               '#include <memory>\n#include <atomic>\n#include <mbedtls/sha256.h>\n')
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        cpp = root / "sd.cpp"
        exe = root / "sd"
        cpp.write_text(headers + HARNESS + core + CHECK)
        includes = Path(os.environ["IDF_PATH"]) / "components/mbedtls/mbedtls/include"
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++17", "-Wall", "-Wextra", "-Werror",
                        "-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                        f"-I{APP}", f"-I{ROOT / 'src'}", f"-I{includes}", cpp, library, "-o", exe], check=True)
        data = (bytes(range(251))*21000)[:5*1024*1024-7]
        item = dict(source=SOURCE,target=TARGET,file="delta.bin",size=len(data),operation="DOWNGRADE",
                    approval="SIMCOM-CASE123",sha256=hashlib.sha256(data).hexdigest())
        (root / "delta.bin").write_bytes(data)
        catalog = root / "catalog.json"
        catalog.write_text(json.dumps(dict(schema=2,model="A7682E",format="LFOTA",updates=[item])))
        subprocess.run([sys.executable, ROOT / "scripts/jacce-baseband.py", "--prepare-sd",root,
                        "--source", SOURCE, "--target", TARGET, "--operation", "downgrade",
                        "--catalog",catalog],check=True)
        subprocess.run([exe,SOURCE,TARGET],cwd=root,check=True)


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())

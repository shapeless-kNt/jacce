// Standalone: c++ -std=c++17 -Isrc tests/baseband/test_package.cpp -o /tmp/test_package
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "modem/BasebandUsb.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {
using namespace jacce::modem::package;
using namespace std::literals::string_view_literals;

const std::string source = "A011B17V02A7682M7_A7682E_V102210927";
const std::string target = "A011B18V03A7682M7_A7682E_V102210927";
const std::string sha = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
constexpr char hex[] = "0123456789abcdef";

std::string beginLine(const std::string& n = "1024", const std::string& hash = sha) {
    return "JACCE7 BEGIN " + source + " " + target + " " + n + " " + hash;
}

std::string dataLine(size_t offset, size_t count) {
    std::string line = "JACCE7 DATA " + std::to_string(offset) + " ";
    for (size_t i = 0; i < count; ++i) {
        const auto value = uint8_t(offset + i);
        line.push_back(hex[value >> 4]);
        line.push_back(hex[value & 15]);
    }
    return line;
}

void revisions() {
    assert(madlRevision == target && maxSize == 5242880);
    for (const auto& r : splitRevisions) {
        assert(r.matches(r.brief) && r.matches(r.canonical.substr(0,17)));
        assert(!r.matches(r.canonical) && !r.matches(r.brief.substr(0,13)));
        assert(r.canonical.substr(4,6) == r.build.substr(8,6));
        assert(!upgrade(r.brief,target) && !upgrade(r.canonical.substr(0,17),target));
        for (const auto& other : splitRevisions)
            assert(r.matches(other.brief) == (r.canonical == other.canonical));
    }
    assert(madlCandidate(source) && !madlCandidate(target));
    assert(!upgrade(target, source) && !upgrade(source, source));
    assert(!upgrade("A011B18A7682M7_A7682E_V102210927", target));
    assert(upgrade("A011B10A7682M7_A7682E_V102210927", target));
    assert(!upgrade("A011B09A7682M7_A7682E_V102210927", target));
    assert(!upgrade(source, "A011B19V03A7682M7_A7682E_V102210928"));
    assert(!upgrade(source, "A124B19V03A7682M7_A7682E_V102210927"));
    assert(!upgrade(source, "A110B19V03A7682M6_A7682E_V102210927"));
    assert(!upgrade(source, "A011B19V03A7682M6_A7682E_V102210927"));
    for (std::string family : {"A011", "A110", "A124"}) {
        const std::string sku = family == "A110" ? "A7682M6_A7682E_V102210927" : "A7682M7_A7682E_V102210927";
        Revision r{};
        const std::string v = family + "B10V09" + sku;
        assert(r.parse(v) && r.family == family && r.build == 10 && r.sku == sku);
        assert(upgrade(v, family + "B11" + sku));
        assert(upgrade(family + "B10" + sku, family + "B99V00" + sku));
        assert(!upgrade(v, family + "B10V99" + sku));
        assert(!upgrade(v, family + "B09V99" + sku));
        assert(!upgrade(v, family + "B11" + sku + "0"));
        for (size_t i = 0; i < v.size(); ++i) {
            assert(!r.parse(View(v).substr(0, i)));
            std::string bad = v;
            bad[i] = '?';
            assert(!r.parse(bad));
            bad[i] = '\0';
            assert(!r.parse(bad));
        }
    }
    for (View bad : {"A011B18", "A7682M7_V1.11.1", "A011B18V03A7682M7_A7682S_V102210927",
             "A110B18V03A7682M7_A7682E_V102210927", "A124B18V03A7682M6_A7682E_V102210927",
             "A999B18V03A7682M7_A7682E_V102210927", "a011B18V03A7682M7_A7682E_V102210927"}) {
        Revision r{};
        assert(!r.parse(bad) && !upgrade(bad, target) && !upgrade(source, bad));
    }
}

void approvedChanges() {
    const std::string variant = "A011B17V04A7682M7_A7682E_V102210927";
    const std::string branch = "A124B17V02A7682M7_A7682E_V102210927";
    const std::string ref = "SIMCOM-CASE123";
    auto tryChange = [&](const std::string& command,const std::string& from,const std::string& to) {
        Upload u;
        bool ok = u.begin("JACCE7 "+command+" "+from+" "+to+" 1024 "+sha,from);
        if (ok) {
            assert(u.action==operation(from,to) && u.source==from && u.target==to);
            assert(u.approval==(u.action=="UPGRADE" ? "" : ref));
        } else assert(!u.size && u.approval.empty() && u.action.empty());
        return ok;
    };
    assert(tryChange("BEGIN",source,target));
    assert(tryChange("DOWNGRADE "+ref,target,source));
    assert(tryChange("CROSSGRADE "+ref,source,variant));
    assert(tryChange("CROSSGRADE "+ref,variant,source));
    assert(tryChange("CROSSGRADE "+ref,source,branch));
    assert(tryChange("CROSSGRADE "+ref,branch,target));
    for (const auto& cmd : {std::string("BEGIN"), "DOWNGRADE "+ref, "CROSSGRADE "+ref}) {
        for (const std::string bad : {"A110B18V03A7682M6_A7682E_V102210927",
            "A124B18V03A7682M7_A7682E_V102210928", "A011B17A7682M7_A7682E_V102210927",
            "A011B11A7682M7_A7682E_V102210927", "A011B17V02A7682M7_A7682E_V102210927"})
            assert(!tryChange(cmd,source,bad));
    }
    assert(!tryChange("DOWNGRADE "+ref,source,target));
    assert(!tryChange("DOWNGRADE "+ref,source,branch));
    assert(!tryChange("CROSSGRADE "+ref,target,source));
    for (const std::string bad : {"BEGIN","DOWNGRADE","DOWNGRADE SIMCOM-AAA",
        "DOWNGRADE SIMCOM-abcd","DOWNGRADE SIMCOM-ABCD/EF","DOWNGRADE SIMCOM-0123456789ABCDEFG",
        "DOWNGRADE  SIMCOM-CASE123","DOWNGRADE UNKNOWN-CASE123"})
        assert(!tryChange(bad,target,source));
}

void framing() {
    assert(decimal("0") == 0 && decimal("9999999") == 9999999 && decimal("5242880") == maxSize);
    for (View s : {"", " ", "00", "01", " 1", "1 ", "10000000", "+1", "-1", "0x1", "1.5", "1e2"})
        assert(decimal(s) == SIZE_MAX);
    for (int c = 0; c < 256; ++c) {
        const auto pos = View(hex).find(char(c));
        assert(nibble(char(c)) == (pos == View::npos ? -1 : int(pos)));
        Line framed;
        View result;
        const int expected = c == '\n' ? 1 : (c == '\r' || (c >= 32 && c <= 126)) ? 0 : -1;
        assert(framed.push(c, result) == expected);
    }
    Line frame;
    View out;
    for (const std::string& message : {std::string("JACCE7 INFO"), beginLine(), dataLine(5242624,256),
                                        std::string(552, 'a'), std::string()}) {
        for (bool cr : {false,true}) {
            for (char c : message) assert(frame.push(c, out) == 0);
            if (cr) assert(frame.push('\r', out) == 0);
            assert(frame.push('\n', out) == 1 && out == message);
        }
    }
    for (int bad : {0, 7, 9, 27, 31, 127, 128, 255, -1, 256}) {
        Line partial;
        for (char c : View("JACCE7 BEGIN")) assert(partial.push(c, out) == 0);
        assert(partial.push(bad, out) == -1);
    }
    for (int bad : {13, 0, 65, 32}) {
        Line partial;
        assert(partial.push('\r', out) == 0 && partial.push(bad, out) == -1);
    }
    Line longFrame;
    for (size_t i = 0; i < 552; ++i) assert(longFrame.push('a', out) == 0);
    assert(longFrame.push('a', out) == -1);
}

void metadata() {
    Upload u;
    assert(!u.complete(nullptr, sha));
    assert(!u.begin(beginLine(), "A011B17V01A7682M7_A7682E_V102210927"));
    assert(!u.begin(beginLine(), target));
    assert(!u.begin("JACCE7 BEGIN " + source + " " + source + " 1024 " + sha, source));
    assert(!u.begin("JACCE7 BEGIN " + target + " " + source + " 1024 " + sha, target));
    assert(!u.begin("JACCE7 BEGIN " + source + " A124B19V03A7682M7_A7682E_V102210927 1024 " + sha, source));
    for (View n : {"0", "1023", "5242881", "9999999", "10000000", "01024", "-1024", "+1024", "", " 1024", "1024 "})
        assert(!u.begin(beginLine(std::string(n)), source));
    for (const auto& h : {sha.substr(1), sha + "0", std::string(64,'A'), std::string(64,'g'),
                           std::string(64,' '), std::string(64,'\0'), std::string()})
        assert(!u.begin(beginLine("1024",h), source));
    for (const auto& h : {"f566c1b65be1dfd0c1d980bcaeb509e9297bfbdc0edb095b563bf59eed5bdc77",
                           "cb5358844469af2b20a93719415ec500e8c90eebbacf0b50ad705c5b8d4a5b21",
                           "150b788bcd440da833dcab87d4e324945013374ac588640970237b394ee858d1",
                           "df3eea395e5fdf0c6f1f3e9063a4c1814fbbbe00de31f7046cebd45bfba91f12"})
        assert(isMadl(h) && !u.begin(beginLine("1024",h), source));
    const auto line = beginLine();
    for (size_t n = 0; n < line.size(); ++n) assert(!u.begin(View(line).substr(0,n), source));
    assert(!u.begin(" " + line, source) && !u.begin(line + " ", source));
    assert(!u.begin("JACCE6" + line.substr(6), source));
    assert(!u.begin("JACCE7 DATA" + line.substr(12), source));
    assert(!u.size && !u.used && u.target.empty() && u.sha.empty());
    assert(u.begin(line,source) && u.size == 1024 && u.used == 0 && u.target == target && u.sha == sha);
    assert(!u.begin(beginLine("2048"),source) && u.size == 1024);
}

void payloads() {
    std::vector<uint8_t> bytes(1024, 0x55);
    assert(container(nullptr, 1024) && container(bytes.data(),1023) && !container(bytes.data(),1024));
    for (View magic : {"Rar!"sv,"PK\x03\x04"sv,"PK\x05\x06"sv,"PK\x07\x08"sv,
             "7z\xbc\xaf\x27\x1c"sv,"\x1f\x8b"sv,"BZh"sv,"\xfd\x37zXZ\x00"sv,"!CRANE!"sv,
             "BTPA"sv,"UBI#"sv,"FNIF"sv,"\x01\x00\x64\xaa\x78\x56\x34\x12"sv,
             "\xfe\xca\xfe\xca"sv,"\x7f" "ELF"sv,"MZ"sv,"ustar"sv}) {
        auto copy = bytes;
        std::copy(magic.begin(),magic.end(),copy.begin() + (magic == "ustar" ? 257 : 0));
        assert(container(copy.data(),copy.size()));
    }
    bytes[0] = 0xe9;
    bytes[12] = 9;
    bytes[13] = 0;
    for (unsigned count : {0,1,16,17}) {
        bytes[1] = uint8_t(count);
        assert(container(bytes.data(),bytes.size()) == (count == 1 || count == 16));
    }
}

void malformedData() {
    Upload u;
    std::vector<uint8_t> bytes(1025, 0x55);
    const auto first = dataLine(0,256);
    assert(!u.append(first,bytes.data()));
    assert(u.begin(beginLine("1025"),source));
    assert(!u.append(first,nullptr));
    for (const auto& wrong : {first.substr(1), first + "0", first.substr(0,first.size()-1),
                  dataLine(1,256),dataLine(256,256),dataLine(0,255),dataLine(0,257),
                  "JACCE7 DATA 00 " + first.substr(14), "JACCE7 DATA -1 " + first.substr(14),
                  "JACCE7 DATA  0 " + first.substr(14), "JACCE6 DATA 0 " + first.substr(14)})
        assert(!u.append(wrong,bytes.data()) && u.used == 0);
    for (size_t i = 14; i < first.size(); ++i) {
        auto wrong = first;
        wrong[i] = i % 2 ? 'Z' : 'A';
        assert(!u.append(wrong,bytes.data()) && !u.used);
    }
    for (size_t off = 0; off < 1024; off += 256) {
        const auto chunk = dataLine(off,256);
        assert(u.append(chunk,bytes.data()));
        assert(!u.append(chunk,bytes.data()) && u.used == off + 256);
        assert(!u.complete(bytes.data(),sha));
    }
    assert(!u.append(dataLine(1024,2),bytes.data()) && u.used == 1024);
    assert(!u.append(dataLine(1024,0),bytes.data()) && u.used == 1024);
    assert(u.append(dataLine(1024,1),bytes.data()) && u.used == 1025);
    assert(!u.append(dataLine(1025,1),bytes.data()));
    assert(!u.complete(nullptr,sha) && !u.complete(bytes.data(),std::string(64,'0')));
    assert(u.complete(bytes.data(),sha));
    std::memcpy(bytes.data(),"Rar!",4);
    assert(!u.complete(bytes.data(),sha));
}

size_t failedAt=0, attempts=0, outstanding=0;
void* fragmentedHeap(size_t bytes) {
    assert(bytes && bytes<=Pages::width);
    if (++attempts==failedAt) return nullptr;
    ++outstanding;
    return std::malloc(bytes);
}
void returnBlock(void* address) {
    assert(address && outstanding);
    --outstanding;
    std::free(address);
}

void pageFailures() {
    // Fail at the directory, each full page and the final one-byte page.
    constexpr size_t n=3*Pages::width+1;
    for (size_t i=1; i<=5; ++i) {
        Pages data;
        attempts=0;
        failedAt=i;
        assert(!data.reserve(n,fragmentedHeap,returnBlock));
        assert(!data.size() && !outstanding && attempts==i && !data.at(0,1));
        assert(!data.reserve(1023,fragmentedHeap,returnBlock));
        assert(!data.reserve(maxSize+1,fragmentedHeap,returnBlock));
        assert(data.reserve(n,fragmentedHeap,returnBlock));
        assert(!data.reserve(n,fragmentedHeap,returnBlock));
        assert(!data.at(SIZE_MAX,1) && !data.at(0,SIZE_MAX) && !data.at(0,0));
        assert(!data.at(n,1) && !data.at(n-1,2) && !data.at(Pages::width-1,2));
        assert(data.at(n-1,1) && data.at(0,Pages::width));
        unsigned count=0;
        assert(!data.visit([&](const uint8_t*,size_t){return ++count!=2;}));
        assert(count==2);
    }
    assert(!outstanding);
    {
        Pages data;
        assert(data.reserve(maxSize,fragmentedHeap,returnBlock));
        assert(outstanding==1+maxSize/Pages::width);
        assert(data.at(maxSize-256,256));
    }
    assert(!outstanding);
}

void fullUpload(size_t count) {
    // The device supplies its independently computed digest to complete().
    // Here a synthetic token isolates the framing/length/digest comparison.
    Line parser;
    Upload u;
    View line;
    std::vector<uint8_t> buffer(count + 2,0xa5);
    auto* data = buffer.data() + 1;
    auto frame = [&](const std::string& input) {
        for (char c : input) assert(parser.push(c,line) == 0);
        assert(parser.push('\n',line) == 1 && line == input);
    };
    frame(beginLine(std::to_string(count)));
    assert(u.begin(line,source));
    while (u.used < count) {
        const size_t n = std::min<size_t>(256,count-u.used);
        const size_t before = u.used;
        frame(dataLine(before,n));
        assert(u.append(line,data) && u.used == before + n);
    }
    assert(u.complete(data,sha));
    assert(buffer.front() == 0xa5 && buffer.back() == 0xa5);
    for (size_t i = 0; i < count; ++i) assert(data[i] == uint8_t(i));
}
} // namespace

int main() {
    revisions();
    approvedChanges();
    pageFailures();
    framing();
    metadata();
    payloads();
    malformedData();
    for (size_t n : {size_t(1024),size_t(1025),size_t(1279),size_t(1280),maxSize-1,maxSize}) fullUpload(n);
    std::puts("PASS BasebandPackage/Usb: revisions, framing, metadata, MADL and container rejection, 1 KiB to 5 MiB");
}

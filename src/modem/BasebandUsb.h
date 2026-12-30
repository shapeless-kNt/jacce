#pragma once
#include "BasebandPages.h"
#include <cstring>
#include <string>

namespace jacce::modem::package {
// Complete a frame before acting on it. Embedded NUL, CR and oversize
// frames are never allowed to turn into a second command.
class Line {
    char buf_[552];
    size_t n_ = 0;
    bool cr_ = false;
public:
    int push(int c, View& line) {
        if (c == '\n') {
            line = View(buf_, n_);
            n_ = 0;
            cr_ = false;
            return 1;
        }
        if (cr_) return -1;
        if (c == '\r') cr_ = true;
        else if (c < 32 || c > 126 || n_ == sizeof(buf_)) return -1;
        else buf_[n_++] = char(c);
        return 0;
    }
};
inline View word(View& s) {
    auto pos = s.find(' ');
    if (pos == View::npos) return {};
    View first = s.substr(0,pos);
    s.remove_prefix(pos + 1);
    return first;
}
inline size_t decimal(View s) {
    if (s.size() > 7 || !digits(s) || (s.size() > 1 && s.front() == '0')) return SIZE_MAX;
    size_t result = 0;
    for (char c : s) result = result * 10 + unsigned(c - '0');
    return result;
}
inline int nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}
inline bool isMadl(View hash) {
    // Component names that fit inside the staging buffer.
    constexpr View blocked[] = {
        "f566c1b65be1dfd0c1d980bcaeb509e9297bfbdc0edb095b563bf59eed5bdc77", // ReliableData.bin
        "87eb321257d770857b426bdb439995dc315d11798974e60792e41a5056d9c36b", // apn.bin
        "cb5358844469af2b20a93719415ec500e8c90eebbacf0b50ad705c5b8d4a5b21", // bootloader.ubi
        "df3080f32a0708448fc57362294d9b281fa23329fe4978e061056b78b04a5b9e", // btbin.bin
        "d2340b96e6266ddd2357bd073937e54ba90ec4caa261ee4a06abefbf1a43a859", // btlst.bin
        "150b788bcd440da833dcab87d4e324945013374ac588640970237b394ee858d1", // download.json
        "8dbda0428035dc92f36debc068208d99452f3b526cac7c90189a67e4391d583b", // dsp.bin
        "e9e825115f18dfdc3f3813f3d8aa93f3dc27ce7a7717b466017f1b05598a16e2", // flasher.img
        "0c9223f44d19d21c6a341684e3e2887c10aad2b5b459fdf41c709103c23554dc", // flashinfo.bin
        "422f7f85cd20601df732c82a27e694d9260e3600fba3337afe6a80e1c40cec32", // fwcerts.bin
        "760215439386b05e90e71a59abe476be034f59251c769c03fd627eb11536c5fe", // logo.bin
        "cbccd60993f3fec2ddfd8fb33a468ca45f5f6cce280f64c9dd9ec6f0105c0f7b", // nvm.bin
        "28ba09df15a21b01a645d3116f0a83882835c7e7324b5aec7df0577ae9d1d2bf", // partition.bin
        "9c9fdc3fab810d18bb0d4bb9f2ee28bb60f26bccf424bf5f4a67494be2f4bc50", // preboot.img
        "17e3bbe589ba2ecb718b201d78c9f65f71fb3728a65e845809e2af45b4f3e62a", // rf.bin
        "df3eea395e5fdf0c6f1f3e9063a4c1814fbbbe00de31f7046cebd45bfba91f12", // updater.bin
    };
    for (View x : blocked) if (x == hash) return true;
    return false;
}
inline bool container(const uint8_t* d, size_t n) {
    if (!d || n < 1024) return true;
    using namespace std::literals::string_view_literals;
    const View payload(reinterpret_cast<const char*>(d), n);
    constexpr View magic[] = {"Rar!", "PK\x03\x04", "PK\x05\x06", "PK\x07\x08", "7z\xbc\xaf\x27\x1c",
        "\x1f\x8b", "BZh", "\xfd\x37zXZ\x00"sv, "!CRANE!", "BTPA", "UBI#", "FNIF",
        "\x01\x00\x64\xaa\x78\x56\x34\x12"sv, "\xfe\xca\xfe\xca", "\x7f" "ELF", "MZ"};
    for (View x : magic) if (payload.substr(0,x.size()) == x) return true;
    return payload.substr(257,5) == "ustar" ||
           (d[0] == 0xe9 && d[1] >= 1 && d[1] <= 16 && d[12] == 9 && d[13] == 0);
}

struct Upload {
    std::string source, target, sha, approval;
    View action;
    size_t size = 0, used = 0;
    bool begin(View line, View original) {
        if (size || word(line) != "JACCE7") return false;
        const View command = word(line);
        const bool legacy = command == "BEGIN";
        const View ref = legacy ? View{} : word(line);
        // The owner checks the case reference and digest with the vendor.
        // This reference is shown at confirmation and is not a signature.
        if (!legacy && (ref.size()<11 || ref.size()>23 || ref.substr(0,7)!="SIMCOM-" ||
            ref.substr(7).find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")!=View::npos)) return false;
        View src = word(line);
        View dst = word(line);
        size_t count = decimal(word(line));
        const View op = operation(src,dst);
        if (src != original || op.empty() || (legacy ? op!="UPGRADE" : op!=command || op=="UPGRADE") ||
            count < 1024 || count > maxSize ||
            line.size() != 64 || line.find_first_not_of("0123456789abcdef") != View::npos ||
            isMadl(line)) return false;
        action = op;
        if (!legacy) approval.assign(ref.data(),ref.size());
        size = count;
        source.assign(src.data(),src.size());
        target.assign(dst.data(), dst.size());
        sha.assign(line.data(), line.size());
        return true;
    }
private:
    bool appendBlock(View line, uint8_t* buffer) {
        if (!buffer || used >= size || word(line) != "JACCE7" || word(line) != "DATA" ||
            decimal(word(line)) != used) return false;
        size_t n = size - used;
        if (n > 256) n = 256;
        if (line.size() != 2*n) return false;
        for (size_t i = 0; i < n; ++i) {
            const int a = nibble(line[2*i]), b = nibble(line[2*i+1]);
            if (a < 0 || b < 0) return false;
            buffer[i] = uint8_t(16*a + b);
        }
        used += n;
        return true;
    }
public:
    bool append(View line, uint8_t* buffer) {
        return buffer && used<size && appendBlock(line,buffer+used);
    }
    bool append(View line, Pages& data) {
        const size_t n=size-used<256 ? size-used : 256;
        return size==data.size() && appendBlock(line,data.at(used,n));
    }
    bool complete(const uint8_t* buffer, View digest) const {
        return size && size == used && sha == digest && !container(buffer, size);
    }
    bool complete(const Pages& data, View digest) const {
        // All recognized container signatures lie within the first KiB.
        return size==data.size() && size==used && sha==digest && !container(data.at(0,1024),1024);
    }
};
} // namespace jacce::modem::package

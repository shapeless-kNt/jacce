// Standalone host test. Compile both this and BackupSD.cpp with
// -DJACCE_BACKUP_SD_ROOT='"sd"' and link the host mbedcrypto library.
#include "../../src/boards/tdeckmax/app/BackupSD.h"

#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace jacce::fw::backup;
namespace fs = std::filesystem;
static_assert(std::string_view(JACCE_BACKUP_SD_ROOT) == "sd");
#ifdef NDEBUG
#error Run backup tests with assertions enabled
#endif

namespace {
uint8_t id[16] = {0x70, 0x10, 0x13};
uint8_t wrong[16] = {0x71};
uint8_t digest[32]{};
const char* live[] = {"sd/jacce", "sd/Voice", "sd/.jacce051"};
const char* old[] = {"sd/JCBO1", "sd/JCBO2", "sd/JCBO3.ARC"};
const char* stage[] = {"sd/JCBN1", "sd/JCBN2", "sd/JCBN3.ARC"};
constexpr char building[] =
    "sd/.jacce-restore-reserved-directory-space-for-installing-data-keep-card-in-device-until-restart.tmp";
constexpr unsigned count = std::size(live);
const std::string binary = std::string(4097, '\0') + std::string(23000, '\xff') + "END";

struct Stream final : Reader, Writer {
    std::string data;
    size_t pos = 0;
    size_t capacity = SIZE_MAX;
    bool write(const void* src, size_t n) override {
        if (n > capacity - data.size()) return false;
        data.append(reinterpret_cast<const char*>(src), n);
        return true;
    }
    bool read(void* dst, size_t n) override {
        if (n > data.size() - pos) return false;
        std::memcpy(dst, data.data() + pos, n);
        pos += n;
        return true;
    }
    bool restore(bool stage) {
        pos = 0;
        return sd::restore(*this, stage, stage ? id : nullptr, stage ? digest : nullptr)
            && pos == data.size();
    }
};

void put(const fs::path& path, const std::string& data) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out.write(data.data(), data.size());
    out.close();
    assert(out);
}
std::string get(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    assert(in);
    return {std::istreambuf_iterator<char>(in), {}};
}
void clean() {
    fs::remove_all("sd");
    fs::create_directories("sd");
    for (auto file : {"jacce.txt", "jacce.jbk", "jacce.part", "jacce.prev", "Modem/private", "Music/theme"})
        put(fs::path("sd") / file, "untouched");
}
void unrelated() {
    for (auto file : {"jacce.txt", "jacce.jbk", "jacce.part", "jacce.prev", "Modem/private", "Music/theme"})
        assert(get(fs::path("sd") / file) == "untouched");
}

void testRoundTrip() {
    clean();
    for (auto name : {"messages/user/0000000000001_i.json", "config/user.json.bak", "transport/item",
                      ".app-stream-0", "sms/in.v1", "sms/out.old", "sms/read.v1", "sms/inbox.jsonl",
                      "contacts/aa", "identity/id", "irc/client.key", "recordings/calls/a.jcr",
                      "ringtones/ding.wav", "bt-inbox/text", "dcc-inbox/picture", "lockscreen.bmp"})
        put(fs::path("sd/jacce") / name, binary);
    put("sd/Voice/test.au", binary);
    put("sd/Voice/empty", "");
    put("sd/.jacce051/R0000.jrr", binary);
    put("sd/.jacce051/L0000.jlg", binary);
    fs::create_directories("sd/jacce/empty.d");
    Stream stream;
    assert(sd::save(stream));
    assert(stream.data.find("untouched") == std::string::npos);
    clean();
    put("sd/jacce/obsolete", "old");
    put("sd/Voice/obsolete", "old");
    assert(stream.restore(false));
    assert(stream.restore(true));
    assert(!sd::ready(wrong, digest));
    assert(!sd::commit(wrong) && !sd::finish(wrong, digest));
    assert(sd::ready(id, digest));
    digest[9] ^= 0x4;
    assert(!sd::ready(id, digest));
    digest[9] ^= 0x4;
    assert(!sd::finish(id, digest));
    assert(get("sd/jacce/obsolete") == "old");
    assert(get("sd/Voice/obsolete") == "old");
    assert(sd::commit(id) && sd::commit(id));
    assert(sd::ready(id, digest));
    assert(!sd::discard());
    assert(!sd::finish(wrong, digest));
    // If a different card is inserted after commit, the internal journal still
    // requires the installed bytes even when no card marker is present.
    fs::rename("sd", "original");
    fs::create_directory("sd");
    assert(!sd::finish(id, digest) && fs::is_empty("sd"));
    fs::remove("sd");
    fs::rename("original", "sd");
    const char* log = "sd/.jacce051/L0000.jlg";
    const auto timestamp = fs::last_write_time(log);
    auto damaged = binary;
    damaged.back() ^= 1;
    put(log, damaged);
    fs::last_write_time(log, timestamp);
    assert(!sd::finish(id, digest));
    assert(get("sd/JCBO1/obsolete") == "old");
    assert(get("sd/JCBO2/obsolete") == "old");
    assert(fs::exists("sd/JCSNAP.TXN"));
    put(log, binary);
    fs::last_write_time(log, timestamp);
    // Cleanup can resume when one old directory is already gone.
    fs::remove_all(old[0]);
    assert(sd::finish(id, digest) && sd::finish(id, digest));
    Stream restored;
    assert(sd::save(restored));
    assert(restored.data == stream.data);
    assert(get("sd/Voice/test.au") == binary);
    assert(get("sd/.jacce051/R0000.jrr") == binary);
    assert(get("sd/.jacce051/L0000.jlg") == binary);
    assert(get("sd/jacce/sms/out.old") == binary);
    assert(fs::is_empty("sd/jacce/empty.d"));
    assert(!fs::exists("sd/jacce/obsolete"));
    assert(!fs::exists("sd/Voice/obsolete"));
    fs::remove(log);
    assert(!sd::finish(id, digest)); // retry after marker removal still fails closed
    unrelated();
}

void testFirmwarePayload() {
    clean();
    put("sd/jacce/LFOTA-Stage.BIN", "reserved modem delta");
    put("sd/jacce/lfota.txt", "user manifest");
    put("sd/jacce/transport/known_dests.bin", "routing data");
    put("sd/jacce/dcc-inbox/lfota-stage.bin", "user document");
    put("sd/Voice/lfota-stage.bin", "unrelated name");
    Stream saved;
    assert(sd::save(saved) && saved.data.find("reserved modem delta") == std::string::npos);
    assert(get("sd/jacce/LFOTA-Stage.BIN") == "reserved modem delta");
    assert(saved.restore(true) && sd::ready(id, digest));
    assert(sd::commit(id) && sd::finish(id, digest));
    assert(!fs::exists("sd/jacce/LFOTA-Stage.BIN"));
    assert(get("sd/jacce/lfota.txt") == "user manifest");
    assert(get("sd/jacce/transport/known_dests.bin") == "routing data");
    assert(get("sd/jacce/dcc-inbox/lfota-stage.bin") == "user document");
    assert(get("sd/Voice/lfota-stage.bin") == "unrelated name");

    // Use the JBK1/JBK2 SD encoding, in which the staging
    // file was included. The new staged digest excludes the modem payload.
    clean();
    put("sd/jacce/lfota-stage.dat", "legacy");
    Stream legacy;
    assert(sd::save(legacy));
    const auto at = legacy.data.find("lfota-stage.dat");
    assert(at != std::string::npos);
    legacy.data.replace(at, 15, "lfota-stage.bin");
    assert(legacy.restore(false) && legacy.restore(true) && sd::ready(id, digest));
    assert(sd::commit(id) && sd::finish(id, digest));
    assert(!fs::exists("sd/jacce/lfota-stage.bin"));
    unrelated();
}

void testAlarms() {
    auto apply = [](Stream& stream) {
        assert(stream.restore(false) && stream.restore(true) && sd::ready(id, digest));
        assert(sd::commit(id) && sd::finish(id, digest));
        unrelated();
    };
    const char* paths[8] = {"/Music/Light.MP3", "/Missing/file.wav", "/Voice/memo.wav",
        "/.jacce051/blob.wav", "/jacce/ringtones/t.wav", "/Music/theme",
        "/Music/../Modem/private.wav", "/Songs/other.wav"};
    const std::string first =
        "/jacce/.jab0-f80924b7185d6288124d18c07191df77b45001b96e0c0cb6f01afff2b17f9cee.mp3";
    const std::string last =
        "/jacce/.jab7-a900ff3642f2e962adaa76292606a5e6400de2f6e56063c844ed10bc9f8595be.wav";
    clean();
    put("sd/Music/Light.MP3", binary);
    put("sd/Songs/other.wav", "chime");
    put("sd/Modem/private.wav", "private");
    Stream original;
    assert(sd::save(original, paths));
    assert(original.data.find("untouched") == std::string::npos);
    assert(original.data.find("private") == std::string::npos);
    assert(!fs::exists(live[0]));
    unrelated();
    clean();
    apply(original);
    assert(!fs::exists("sd/Music/Light.MP3") && !fs::exists("sd/Songs"));
    assert(sd::alarmPath(0, paths[0]) == first && get("sd" + first) == binary);
    assert(sd::alarmPath(7, paths[7]) == last && get("sd" + last) == "chime");
    assert(sd::alarmPath(1, paths[1]) == paths[1]);
    assert(sd::alarmPath(8, paths[0]) == paths[0]);
    assert(sd::alarmPath(7, paths[0]) == paths[0]);
    assert(sd::alarmPath(0, "/Music/Light.mp3") == "/Music/Light.mp3");
    assert(sd::alarmPath(0, nullptr).empty());
    Stream second, plain;
    assert(sd::save(second, paths) && second.data == original.data);
    assert(sd::save(plain) && plain.data == original.data);

    // Reappearing originals take priority. Managed paths, even similar names,
    // must remain ordinary files and must not also generate virtual copies.
    put("sd/Music/Light.MP3", "replacement");
    put("sd/Voice/memo.wav", "memo");
    put("sd/.jacce051/blob.wav", "blob");
    put("sd/jacce/ringtones/t.wav", "ringtone");
    put("sd/jacce/.jab7-notreserved.wav", "other");
    assert(sd::alarmPath(0, paths[0]) == paths[0]);
    Stream newer;
    assert(sd::save(newer, paths) && newer.data.find(binary) == std::string::npos);
    assert(get("sd" + first) == binary);
    put("sd/Music/Light.MP3", "do not replace");
    apply(newer);
    assert(get("sd/Music/Light.MP3") == "do not replace");
    assert(get("sd" + first) == "replacement" && get("sd" + last) == "chime");
    assert(std::distance(fs::directory_iterator(live[0]), fs::directory_iterator{}) == 4);
    paths[0] = "/New/missing.mp3";
    paths[7] = nullptr;
    Stream changed;
    assert(sd::save(changed, paths));
    apply(changed);
    assert(!fs::exists("sd" + first) && !fs::exists("sd" + last));
    assert(get("sd/Music/Light.MP3") == "do not replace");
    assert(get("sd/Voice/memo.wav") == "memo");
    assert(get("sd/.jacce051/blob.wav") == "blob");
    assert(get("sd/jacce/ringtones/t.wav") == "ringtone");
    assert(get("sd/jacce/.jab7-notreserved.wav") == "other");
}

unsigned testRecovery() {
    unsigned cases = 0;
    // Simulate power loss at every rename in all 64 initial/final layouts.
    for (unsigned after = 0; after < (1u << count); ++after) {
        clean();
        for (unsigned i = 0; i < count; ++i)
            if (after & (1u << i)) put(fs::path(live[i]) / "new", "after");
        Stream stream;
        assert(sd::save(stream));
        for (unsigned before = 0; before < (1u << count); ++before) {
            std::vector<std::pair<std::string,std::string>> moves;
            for (unsigned i = 0; i < count; ++i) {
                if (before & (1u << i)) moves.emplace_back(live[i], old[i]);
                if (after & (1u << i)) moves.emplace_back(stage[i], live[i]);
            }
            for (size_t stop = 0; stop <= moves.size(); ++stop) {
                clean();
                for (unsigned i = 0; i < count; ++i)
                    if (before & (1u << i)) put(fs::path(live[i]) / "old", "before");
                assert(stream.restore(true));
                for (size_t j = 0; j < stop; ++j) fs::rename(moves[j].first, moves[j].second);
                if (stop) assert(!sd::discard());
                assert(sd::ready(id, digest));
                assert(sd::commit(id) && sd::commit(id));
                assert(sd::ready(id, digest));
                assert(sd::finish(id, digest) && sd::finish(id, digest) && sd::discard());
                for (unsigned i = 0; i < count; ++i) {
                    assert(fs::exists(live[i]) == bool(after & (1u << i)));
                    if (after & (1u << i)) assert(get(fs::path(live[i]) / "new") == "after");
                    assert(!fs::exists(stage[i]) && !fs::exists(old[i]));
                }
                unrelated();
                ++cases;
            }
        }
    }
    return cases;
}

void testFailures() {
    clean();
    put("sd/jacce/sms/in.v1", "abc");
    Stream stream;
    assert(sd::save(stream));
    for (size_t n = 0; n < stream.data.size(); ++n) {
        Stream cut;
        cut.data = stream.data.substr(0, n);
        assert(!cut.restore(false) && !cut.restore(true));
        assert(sd::discard() && sd::discard());
        assert(get("sd/jacce/sms/in.v1") == "abc");
        Stream full;
        full.capacity = n;
        assert(!sd::save(full));
    }
    assert(stream.restore(true));
    put("sd/JCBN1/sms/in.v1", "xyz"); // same size, different bytes
    assert(!sd::ready(id, digest));
    assert(sd::discard());
    assert(stream.restore(true));
    fs::remove("sd/JCBN1/sms/in.v1");
    assert(!sd::ready(id, digest));
    assert(sd::discard());
    // Both the old short name and the new space-reserving staging marker
    // support interrupted precommit cleanup. Neither can authorize a commit.
    for (auto name : {"sd/JCSNAP.TMP", building}) {
        clean();
        assert(stream.restore(true));
        fs::rename("sd/JCSNAP.TXN", name);
        assert(!sd::ready(id, digest) && !sd::commit(id) && !sd::finish(id, digest));
        assert(sd::discard() && !fs::exists(name) && !fs::exists(stage[0]));
        unrelated();
    }
    clean();
    assert(stream.restore(true));
    fs::copy_file("sd/JCSNAP.TXN", building);
    assert(!sd::ready(id, digest) && !sd::commit(id) && !sd::discard());
    assert(fs::exists(building) && fs::exists("sd/JCSNAP.TXN") && fs::exists(stage[0]));
    for (auto path : {"sd/JCSNAP.TXN", "sd/JCSNAP.TMP", building, "sd/JCBO1/user", "sd/JCBN2/user"}) {
        clean();
        put(path, "foreign");
        assert(!stream.restore(true) && !sd::discard() && !sd::commit(id) && !sd::finish(id, digest));
        assert(get(path) == "foreign");
    }
    clean();
    fs::create_directory_symlink("Music", "sd/jacce");
    Stream empty;
    assert(!sd::save(empty) && !stream.restore(true));
    unrelated();
}

void testNames() {
    clean();
    const std::string header{"SD\x01\x01", 4};
    for (std::string name : std::vector<std::string>{"", ".", "..", "x/y", "\\evil", "../Voice",
            "x:", "x?y", "*", "x ", "x.", "\t", std::string("ok\0evil", 7)}) {
        Stream bad;
        bad.data = header + '\1' + char(name.size()) + name + '\0' + '\0';
        assert(!bad.restore(false) && !bad.restore(true) && sd::discard());
    }
    Stream duplicate;
    duplicate.data = header + std::string("\1\1a\0\1\1a\0\0", 9);
    assert(!duplicate.restore(true) && sd::discard());
    Stream deep;
    deep.data = header;
    for (unsigned i = 0; i < 17; ++i) deep.data += "\1\1x";
    deep.data.append(18, '\0');
    assert(!deep.restore(false) && !deep.restore(true) && sd::discard());
    Stream longPath;
    longPath.data = header;
    for (unsigned i = 0; i < 4; ++i) longPath.data += "\1\xff" + std::string(255, 'x');
    longPath.data.append(5, '\0');
    assert(!longPath.restore(false) && !longPath.restore(true) && sd::discard());
    unrelated();
}
}

int main() {
    char dir[] = "/tmp/jacce-sd-XXXXXX";
    const auto cwd = fs::current_path();
    assert(mkdtemp(dir) != nullptr);
    fs::current_path(dir);
    testRoundTrip();
    testFirmwarePayload();
    testAlarms();
    const unsigned cases = testRecovery();
    testFailures();
    testNames();
    fs::current_path(cwd);
    fs::remove_all(dir);
    std::cout << "SD backup passed, including " << cases << " interrupted rename states\n";
}

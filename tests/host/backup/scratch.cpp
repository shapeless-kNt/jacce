// Standalone test. Build with -DJACCE_BACKUP_SD_ROOT='"sd"', the app include
// directory and the same host Mbed TLS library as tests/host/backup/run.sh.
#include "BackupScratch.h"

#include <cassert>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <sys/resource.h>
#include <sys/wait.h>

#ifdef NDEBUG
#error Assertions required
#endif
using namespace jacce::fw::backup;
namespace fs = std::filesystem;
static_assert(std::string_view(JACCE_BACKUP_SD_ROOT) == "sd");

namespace {
constexpr char current[] = "sd/JCLFS.TMP";
constexpr char legacy[] = "sd/JCLFSOLD.TMP";
constexpr unsigned sector = 4096, limit = 20 * 1024 * 1024;
constexpr unsigned stamp = 40, record = sector + 16;
unsigned ticks = 0;
void tick(size_t n) { assert(!n); ++ticks; }
Secret key() {
    static uint8_t seed;
    Secret s;
    ++seed;
    for (unsigned i = 0; i < sizeof s.bytes; ++i) s.bytes[i] = uint8_t(seed + i);
    return s;
}
void put(const char* path, const std::string& data) {
    std::ofstream out(path, std::ios::binary);
    out.write(data.data(), data.size());
    out.close();
    assert(out);
}
std::string get(const char* path) {
    std::ifstream in(path, std::ios::binary);
    assert(in);
    return {std::istreambuf_iterator<char>(in), {}};
}

void boundsAndVolumes() {
    Scratch a, b(true), conflict;
    char page[sector]{};
    assert(!a.read(0, page, 1) && !a.write(0, page, 1) && !a.erase(0) && !a.sync());
    for (uint32_t n : {0u, 1u, sector - 1, sector + 1, 0x80000000u, UINT32_MAX})
        assert(!a.begin(n, key(), tick) && !fs::exists(current));
    assert(a.begin(limit, key(), tick) && b.begin(sector, key(), tick));
    assert(!a.begin(2 * sector, key(), tick));
    assert(!conflict.begin(sector, key(), tick));
    assert(a.read(limit, nullptr, 0) && a.write(limit, nullptr, 0));
    assert(!a.read(limit, page, 1) && !a.write(limit - 2, page, 3));
    assert(!a.read(SIZE_MAX, page, 2) && !a.write(1, page, SIZE_MAX));
    assert(!a.erase(limit) && !a.erase(5) && !a.erase(SIZE_MAX));
    assert(!a.write(0, nullptr, 1) && !a.read(0, nullptr, 1));
    assert(a.read(limit - sector, page, sector));
    assert(std::string(page, sector) == std::string(sector, '\xff'));
    assert(a.erase(limit - sector) && a.sync() && fs::file_size(current) == stamp);
    const std::string payload = "private selected configuration";
    assert(a.write(limit - payload.size(), payload.data(), payload.size()));
    assert(b.write(0, payload.data(), payload.size()) && a.sync() && b.sync());
    assert(fs::file_size(current) == stamp + record && fs::file_size(legacy) == stamp + record);
    assert(get(current).find(payload) == std::string::npos);
    assert(get(legacy).find(payload) == std::string::npos);
    assert(b.read(0, page, payload.size()) && !payload.compare(0, payload.size(), page, payload.size()));
    assert(b.close() && b.close() && !fs::exists(legacy) && fs::exists(current));
    assert(a.read(limit - payload.size(), page, payload.size()) &&
           !std::memcmp(page, payload.data(), payload.size()));
    assert(a.close() && !fs::exists(current) && ticks);
    assert(a.begin(sector, key(), nullptr) && a.read(0, page, sector));
    assert(std::string(page, sector) == std::string(sector, '\xff'));
    // Implicit close in the destructor.
}

void randomAccess() {
    assert(!fs::exists(current));
    Scratch a;
    constexpr unsigned size = sector * 32;
    assert(a.begin(size, key(), tick));
    std::string expected(size, '\xff'), actual(size, 0);
    std::mt19937 rng(457);
    for (unsigned i = 0; i < 900; ++i) {
        const unsigned at = rng() % size;
        const unsigned n = std::min(unsigned(rng() % (sector * 3)), size - at);
        switch (rng() % 5) {
        case 0:
            assert(a.erase(at / sector * sector));
            std::memset(expected.data() + at / sector * sector, 0xff, sector);
            break;
        case 1:
        case 2:
            for (unsigned j = 0; j < n; ++j) expected[at + j] = char(rng());
            assert(a.write(at, expected.data() + at, n));
            break;
        case 3:
            assert(a.read(at, actual.data(), n));
            assert(!std::memcmp(actual.data(), expected.data() + at, n));
            break;
        default:
            assert(a.sync());
        }
    }
    assert(a.sync() && a.read(0, actual.data(), size) && actual == expected);
    assert(fs::file_size(current) <= stamp + size / sector * record && a.close());

    // Exercise every physical slot, including slot 4095, in reverse order.
    assert(a.begin(limit, key(), nullptr));
    for (uint32_t at = limit; at; at -= sector)
        assert(a.write(at - sector, &at, sizeof at));
    assert(a.sync() && fs::file_size(current) == stamp + limit / sector * record);
    for (uint32_t at = 0; at < limit; at += sector) {
        uint32_t value = 0;
        assert(a.read(at, &value, sizeof value) && value == at + sector);
    }
    assert(a.close());
}

void integrity() {
    std::string stale;
    for (int mode = 0; mode < 7; ++mode) {
        Scratch a;
        assert(a.begin(2 * sector, key(), tick));
        const std::string page(sector, 'A');
        assert(a.write(0, page.data(), sector) && a.write(sector, page.data(), sector) && a.sync());
        auto data = get(current);
        assert(data.substr(stamp, record) != data.substr(stamp + record));
        switch (mode) {
        case 0: // Save for a cross-session replay of the same logical sector and revision.
            stale = data.substr(stamp, record);
            data[stamp] ^= 1;
            break;
        case 1: data[stamp + sector + 15] ^= 1; break;
        case 2: data.replace(stamp, record, stale); break;
        case 3: data.replace(stamp, record, data.substr(stamp + record)); break;
        case 4: // Replay the old version even though plaintext stayed identical.
            assert(a.write(0, page.data(), sector) && a.sync());
            assert(get(current) != data);
            break;
        case 5: data.pop_back(); break;
        case 6: // Erasing an already written block cannot reset its revision.
            assert(a.erase(0) && a.sync() && a.write(0, page.data(), sector) && a.sync());
            assert(get(current) != data);
            break;
        }
        put(current, data);
        char output = '!';
        assert(!a.read(0, &output, 1) && output == '!');
        assert(!a.read(sector, &output, 1) && !a.write(0, "x", 1) && !a.sync());
        assert(!a.close() && !fs::exists(current));
    }
}

void ownership() {
    assert(Scratch::discard());
    Scratch a, b(true);
    assert(a.begin(sector, key(), tick) && b.begin(sector, key(), tick));
    assert(a.write(0, "test", 4) && a.sync());
    const auto now = get(current), old = get(legacy);
    assert(a.close() && b.close());
    put(current, now.substr(0, stamp + 9)); // Interrupted record
    put(legacy, old);                       // Interrupted before first record
    assert(Scratch::discard() && !fs::exists(current) && !fs::exists(legacy));
    assert(Scratch::discard());
    for (auto data : {std::string{}, std::string("somebody else's file"),
                      old, now.substr(0, stamp - 1), now + 'x'}) {
        put(current, data);
        put(legacy, old);
        assert(!a.begin(sector, key(), nullptr) && !Scratch::discard());
        assert(get(current) == data && !fs::exists(legacy));
        fs::remove(current);
    }
    fs::create_directory(current);
    assert(!Scratch::discard() && fs::is_directory(current));
    fs::remove(current);
    put("sd/private", now);
    fs::create_symlink("private", current);
    assert(!a.begin(sector, key(), tick) && !Scratch::discard() && fs::is_symlink(current));
    fs::remove(current);
    assert(get("sd/private") == now);
    assert(a.begin(sector, key(), nullptr));
    put(current, now); // Different session at the reserved path
    assert(!a.sync() && !a.close() && get(current) == now);
    assert(Scratch::discard());
}

void shortWrites() {
    // Process-local file size limits exercise short writes without filling
    // real storage or changing the runner's resource limits.
    for (const unsigned cap : {stamp - 1, stamp + 93}) {
        const pid_t child = fork();
        assert(child >= 0);
        if (!child) {
            std::signal(SIGXFSZ, SIG_IGN);
            const struct rlimit bound{cap, cap};
            assert(!setrlimit(RLIMIT_FSIZE, &bound));
            Scratch a;
            if (cap < stamp) {
                assert(!a.begin(sector, key(), tick) && errno == ENOSPC);
            } else {
                assert(a.begin(sector, key(), tick) && a.write(0, "x", 1));
                assert(!a.sync() && errno == ENOSPC && !a.close());
            }
            assert(!fs::exists(current));
            _exit(0);
        }
        int rc = 0;
        assert(waitpid(child, &rc, 0) == child && WIFEXITED(rc) && !WEXITSTATUS(rc));
    }
}
}

int main() {
    char dir[] = "/tmp/jacce-scratch-XXXXXX";
    const auto cwd = fs::current_path();
    assert(mkdtemp(dir));
    fs::current_path(dir);
    fs::create_directory("sd");
    boundsAndVolumes();
    randomAccess();
    integrity();
    ownership();
    shortWrites();
    fs::current_path(cwd);
    fs::remove_all(dir);
    std::cout << "Encrypted scratch passed for both volumes, 4096 slots, replay and short writes\n";
}

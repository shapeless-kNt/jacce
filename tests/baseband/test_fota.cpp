// Standalone host test. c++ -std=c++17 -Isrc tests/baseband/test_fota.cpp -o /tmp/test_fota
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "modem/LocalFota.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

using jacce::modem::fota::supports;
using jacce::modem::fota::transfer;

namespace {

constexpr char target[] = "A011B13A7682M7_240522";
const std::string info = "Manufacturer: SIMCOM INCORPORATED\r\nModel: A7682E\r\nRevision: " +
    std::string(target) + "\r\nA7682M7_V1.11.1\r\nIMEI: 000000000000000\r\nOK\r\n";

struct Fake {
    uint32_t clock = UINT32_MAX - 100, resetAt = 0, lastBlock = 0;
    uint32_t bootDelay = 263000;
    std::string test = "+LFOTA: <0-1>,<File Size>\r\nOK\r\n";
    std::string check = "+LFOTA: -1\r\nOK\r\n", init = "OK\r\n", prompt = "\r\n> ";
    std::string ack = "\r\nOK\r\n", valid = "OK\r\n+LFOTA: 1\r\n";
    std::string boot = "\r\n*ATREADY: 1\r\n+CFOTA: UPDATE SUCCESS.\r\n";
    std::string response = info, firstResponse, interrupt;
    std::string fail, cutPowerAfter;
    std::vector<uint8_t> data;
    std::deque<char> rx;
    std::vector<size_t> progressLog;
    std::vector<std::string> commands;
    bool power = true, binary = false, didReset = false, didBoot = false;
    bool slow = false, failStream = false, cutStream = false;
    size_t sent = 0, queries = 0, probes = 0, blocks = 0;
    unsigned reads = 0;

    explicit Fake(size_t size = 513) : data(size) {
        for (size_t i = 0; i < size; ++i) data[i] = uint8_t(i);
    }

    uint32_t now() const { return clock; }
    void queue(const std::string& str) { rx.insert(rx.end(), str.begin(), str.end()); }
    bool resetting = false;
    void rebooting(bool active) { resetting = active; }
    void pause(uint32_t ms) {
        clock += ms;
        if (didReset && !didBoot && uint32_t(clock - resetAt) >= bootDelay) {
            assert(resetting);
            didBoot = true;
            queue(boot);
        }
    }
    int read() {
        if (rx.empty() || (slow && ++reads % 3 == 0)) return -1;
        const auto c = static_cast<unsigned char>(rx.front());
        rx.pop_front();
        return c;
    }
    bool ok() const { return power; }
    void progress(size_t bytes) {
        assert(bytes == sent && (bytes % 32768 == 0 || bytes == data.size()));
        progressLog.push_back(bytes);
    }
    bool write(const uint8_t* src, size_t n) {
        assert(power);
        if (binary) {
            // Any accidental AT/CRLF/escape during a partial upload fails here.
            assert(n > 0 && n == std::min<size_t>(256, data.size() - sent));
            assert(std::equal(src, src + n, data.begin() + sent));
            if (blocks++) assert(uint32_t(clock - lastBlock) >= 60);
            if (failStream && sent != 0) return false;
            sent += n;
            clock += 23; // UART flush is additional to the 60 ms gap
            lastBlock = clock;
            if (cutStream) power = false;
            if (sent == data.size()) {
                binary = false;
                queue(ack);
            } else queue(interrupt);
            return true;
        }
        const std::string cmd(reinterpret_cast<const char*>(src), n);
        commands.push_back(cmd);
        if (cmd == fail) return false;
        if (cmd == cutPowerAfter) power = false;
        const std::string suffix = "," + std::to_string(data.size()) + "\r";
        if (cmd == "AT+LFOTA=?\r") queue(test);
        else if (cmd == "AT+LFOTA?\r") {
            queue(queries++ ? valid : check);
            if (cutPowerAfter == "verification" && queries == 2) power = false;
        } else if (cmd == "AT+LFOTA=0" + suffix) queue(init);
        else if (cmd == "AT+LFOTA=1" + suffix) {
            queue(prompt);
            binary = true;
        } else if (cmd == "AT+CRESET\r") {
            assert(!didReset && sent == data.size() && queries == 2);
            didReset = true;
            resetAt = now();
            queue("OK\r\n");
        } else if (cmd == "AT+SIMCOMATI\r") {
            assert(didBoot && !resetting && uint32_t(clock - resetAt) >= bootDelay + 10000);
            queue(!probes++ && !firstResponse.empty() ? firstResponse : response);
        } else assert(false);
        return true;
    }
    const char* run() { return transfer(*this, data.data(), data.size(), target); }
    void expect(const char* token) {
        const auto* result = run();
        assert(result && std::strcmp(result, token) == 0);
    }
};

void supportTests() {
    Fake f;
    assert(supports(f));
    f.test = "AT+LFOTA=?\r\nOK\r\n+LFOTA=<0-1>,<File Size>\r\n";
    assert(supports(f));
    f.test = "+LFOTA: (0-1),<file size>\r\nOK\r\n";
    assert(supports(f));
    for (const char* response : {"", "ERROR\r\n", "OK\r\n", "+LFOTA: 1\r\nOK\r\n",
            "+LFOTA: <0-1>,<File Size>\r\n", "+LFOTA: <0-1>,<File Size>\r\nERROR\r\n",
            "+LFOTA: <0-1>,<File Size>\r\nOK\r\nERROR\r\n", "+LFOTA: <0-1>,<File Size>X\r\nOK\r\n"}) {
        Fake bad;
        bad.test = response;
        assert(!supports(bad) && bad.commands.size() == 1);
    }
    for (const char* urc : {"RING", "+CRING: VOICE", "+CLCC: 1,1,4,0,0", "+CLIP: 1", "*ATREADY:1", "+CMT: 1"}) {
        Fake active;
        active.queue(std::string(urc) + "\r\n");
        assert(!supports(active) && active.commands.empty());
    }
    Fake stale;
    stale.queue(stale.test);
    assert(!supports(stale) && stale.commands.empty());
}

void successTests() {
    for (size_t size : {1, 255, 256, 257, 512, 513, 32768, 65537, 5358979}) {
        Fake f(size);
        f.check = "AT+LFOTA?\r\nOK\r\n+LFOTA: -1\r\n";
        f.interrupt = "+CEREG: 1\r\n";
        assert(supports(f) && !f.run());
        assert(f.didReset && f.sent == size && f.blocks == (size + 255) / 256);
        assert(f.progressLog.size() == (size + 32767) / 32768 && f.progressLog.back() == size);
        assert(f.queries == 2 && f.probes == 1 && f.commands.size() == 7);
    }
    for (const char* banner : {"RDY", "SYSSTART", "^SYSSTART", "*ATREADY:1", "*ATREADY: 1"}) {
        Fake f;
        f.valid = "+LFOTA: 1\r\nOK\r\n";
        f.boot = std::string(banner) + "\r\n";
        f.bootDelay = 870000;
        f.response = "Model: \"A7682E\"\r\nRevision: \"" + std::string(target) + "\"\r\nOK\r\n";
        assert(!f.run() && f.probes == 1);
    }
    Fake restart;
    restart.firstResponse = "Model: A7682E\r\nRevision: A011B10A7682M7\r\nOK\r\nRDY\r\n";
    assert(!restart.run() && restart.probes == 2);
    Fake slow;
    slow.slow = true;
    slow.prompt = ">";
    assert(!slow.run());
    Fake fragmented;
    fragmented.slow = true;
    fragmented.interrupt = "+CEREG: 1\r\n";
    assert(!fragmented.run());
}

void rejectionTests() {
    Fake args;
    assert(transfer(args, nullptr, 1, target));
    assert(transfer(args, args.data.data(), 0, target));
    assert(transfer(args, args.data.data(), 1, nullptr));
    assert(transfer(args, args.data.data(), 1, ""));
    assert(transfer(args, args.data.data(), 1, "bad\r"));
    assert(transfer(args, args.data.data(), 1, std::string(65, 'A').c_str()));
    if (sizeof(size_t) > 4) assert(transfer(args, args.data.data(), size_t(UINT32_MAX) + 1, target));
    assert(args.commands.empty());
    for (const char* r : {"+LFOTA: 1\r\nOK\r\n", "+LFOTA: 0\r\nOK\r\n", "OK\r\n",
             "+LFOTA: -10\r\nOK\r\n", "+LFOTA: -1\r\n+CME ERROR: 3\r\n",
             "RDY\r\n+LFOTA: -1\r\nOK\r\n", "+LFOTA: -1\r\n+LFOTA: -1\r\nOK\r\n"}) {
        Fake f;
        f.check = r;
        f.expect("preflight");
        assert(f.commands.size() == 1);
    }
    Fake overflow;
    overflow.check = std::string(220, 'x') + "\r\n+LFOTA: -1\r\nOK\r\n";
    overflow.expect("preflight");
    Fake noPower;
    noPower.power = false;
    noPower.expect("preflight");
    assert(noPower.commands.empty());
    Fake badInit;
    badInit.init = "ERROR\r\n";
    badInit.expect("init");
    for (const char* r : {"", "OK\r\n", "ERROR\r\n", "prefix>\r\n", "RDY\r\n>"}) {
        Fake f;
        f.prompt = r;
        f.expect("prompt");
        assert(f.sent == 0 && f.commands.size() == 3);
    }
    for (const char* r : {"ERROR\r\n", "OK\r\n", "RDY\r\n", "*ATREADY: 1\r\n",
             "+CMS ERROR: 332\r\n", "POWER DOWN\r\n", ">", "ERR"}) {
        Fake f;
        f.interrupt = r;
        f.expect("stream");
        assert(f.sent == 256 && f.commands.size() == 3);
    }
    Fake cut;
    cut.cutStream = true;
    cut.expect("stream");
    assert(cut.sent == 256 && cut.commands.size() == 3);
    Fake fault;
    fault.failStream = true;
    fault.expect("stream");
    assert(fault.sent == 256 && fault.commands.size() == 3);
    for (const char* r : {"", "ERROR\r\n", "+CME ERROR: 3\r\n", "RDY\r\nOK\r\n"}) {
        Fake f;
        f.ack = r;
        f.expect("receipt");
        assert(f.sent == f.data.size() && f.commands.size() == 3);
    }
    for (const char* r : {"+LFOTA: 0\r\nOK\r\n", "+LFOTA: -1\r\nOK\r\n",
             "OK\r\n", "+LFOTA: 1\r\n", "+LFOTA: 10\r\nOK\r\n",
             "+LFOTA: 1\r\nERROR\r\n", "+LFOTA: 1\r\nOK\r\nERROR\r\n"}) {
        Fake f;
        f.valid = r;
        assert(f.run() && !f.didReset && f.commands.size() == 4);
    }
    Fake low;
    low.cutPowerAfter = "verification";
    low.expect("reset");
    assert(!low.didReset && low.commands.size() == 4);
    Fake failed;
    failed.fail = "AT+CRESET\r";
    failed.expect("reset");
    assert(!failed.didReset && failed.commands.size() == 5);
}

void confirmationTests() {
    Fake noBoot;
    noBoot.boot = "SMS Ready\r\n*ATREADY: 0\r\nRDY?\r\n" + info;
    noBoot.expect("boot");
    assert(!noBoot.probes && uint32_t(noBoot.now() - noBoot.resetAt) == 900000u);
    Fake wrong;
    wrong.response = "Model: A7682S\r\nRevision: " + std::string(target) + "\r\nOK\r\n";
    wrong.expect("model");
    for (std::string r : {std::string{}, std::string("ERROR\r\n"),
            "Model: A7682E\r\nRevision: " + std::string(target) + "0\r\nOK\r\n",
            "Revision: " + std::string(target) + "\r\nOK\r\n",
            "Model: A7682E\r\nRevision: " + std::string(target) + "\r\n",
            "Model: A7682E\r\nRevision: " + std::string(target) + "\r\nERROR\r\n",
            "Model: A7682E\r\nRevision: " + std::string(target) + "\r\nRDY\r\nOK\r\n"}) {
        Fake f;
        f.response = r;
        f.expect("revision");
        assert(f.didReset && f.probes && uint32_t(f.now() - f.resetAt) >= 900000u);
    }
}

} // namespace

int main() {
    supportTests();
    successTests();
    rejectionTests();
    confirmationTests();
    std::puts("PASS LocalFota: capability, UART upload, interruption, validation, delayed reboot and exact revision");
}

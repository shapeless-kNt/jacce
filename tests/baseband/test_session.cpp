// Standalone: c++ -std=c++17 -Isrc tests/baseband/test_session.cpp -o /tmp/test_session
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "modem/BasebandSession.h"
#include "boards/tdeckmax/app/BasebandPlan.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>
#include <vector>

namespace {
using jacce::modem::maintenance::session;
using jacce::modem::package::Upload;
using jacce::modem::package::Pages;

const std::string source = "A011B17V02A7682M7_A7682E_V102210927";
const std::string target = "A011B18V03A7682M7_A7682E_V102210927";
const std::string splitSource = "A011B15V01A7682M7_A7682E_V102210927";
const std::string info = "INFO A7682E " + source + " 1";
// SHA-256 of the fixed 1025-byte synthetic delta below, calculated independently.
const std::string digest = "722436abc88004bfafe294e3f2ad22f7a2c118cf7917ddf4fc312391b1cf486b";
const std::string begin = "JACCE7 BEGIN " + source + " " + target + " 1025 " + digest + "\n";
constexpr char hex[] = "0123456789abcdef";

enum class Fault {
    None, Model, RevisionMissing, ShortOnly, Unsupported, NoPower, NoMemory, Cancel, AfterConfirmPower,
    ChangedSource, Call, Ring, ChangedCapability, BadRam, Lock, Preflight, Stream, Verify,
    NoBoot, WrongTarget, WrongModel, Unlock
};

// The source fields omit subscriber and hardware identifiers.
// The target response uses public build metadata.
struct Split {
    std::string rev, build, sub;
    std::string rf = "*READVER: \r\nRelease_Version: CRANE_CAT1_CP_SDK_1.011.042X\r\n"
                     "(RF: CraneM_SIMCOM_A7682E_RFAPI_v4.51_FEM_v7.39_V102210927_RFVersion NULL)\r\n"
                     "(HW: ASR1601_EVB_V1.0 by ASR)\r\n\r\nOK\r\n";
};
const Split b15{"A011B15A7682M7", "A7682M7_B15V01_241119", "+CSUB: B15V01\r\nOK\r\n"};
const Split b18{"A011B18A7682M7", "A7682M7_B18V03_260630", "+CSUB: B18V03\r\nOK\r\n"};

struct Device {
    Fault fault;
    uint32_t clock = UINT32_MAX - 100, resetAt = 0;
    size_t cursor = 0, sent = 0;
    size_t detachAt = SIZE_MAX;
    bool split = false;
    std::string origin=source, destination=target, cardPlan;
    Split initial = b15, fresh = b15, updated = b18;
    unsigned confirmations = 0, hashes = 0, cleanups = 0, locks = 0, unlocks = 0;
    bool locked = false, binary = false, reset = false, boot = false, callsChecked = false;
    std::string input;
    std::deque<char> uart;
    std::vector<std::string> replies, commands;
    std::vector<uint8_t> delta, stage;
    Pages pages;

    explicit Device(Fault f = Fault::None,size_t bytes=1025) : fault(f), delta(bytes) {
        for (size_t i = 0; i < delta.size(); ++i) delta[i] = uint8_t(i * 73 + 19 + i/Pages::width);
        input = "JACCE7 INFO\r\n" + begin;
        input.replace(input.find("1025 "),4,std::to_string(bytes));
        for (size_t offset = 0; offset < delta.size(); offset += 256) input += frame(offset);
        input += "JACCE7 APPLY\n";
    }
    void useSplit() {
        split = true;
        origin = splitSource;
        input.replace(input.find(source),source.size(),splitSource);
    }

    std::string frame(size_t offset) const {
        std::string out = "JACCE7 DATA " + std::to_string(offset) + " ";
        for (size_t i = offset; i < std::min(offset + 256, delta.size()); ++i) {
            out += hex[delta[i] >> 4];
            out += hex[delta[i] & 15];
        }
        return out + "\n";
    }
    int hostRead() {
        assert(!locked);
        return cursor < input.size() ? static_cast<unsigned char>(input[cursor++]) : -1;
    }
    void reply(const std::string& msg) {
        assert(msg.find("IMEI") == std::string::npos && msg.find("123456789012345") == std::string::npos);
        if (msg.find("DONE") == 0) assert(!locked && unlocks == 1 && boot);
        replies.push_back(msg);
    }
    uint32_t now() const { return clock; }
    bool resetting = false;
    void rebooting(bool active) { resetting = active; }
    void pause(uint32_t ms) {
        clock += ms;
        if (reset && !boot && fault != Fault::NoBoot && uint32_t(clock - resetAt) > 4000) {
            assert(resetting);
            boot = true;
            queue(std::string(1, char(0)) + "RDY\r\n");
        }
    }
    bool ok() const { return cursor < detachAt; }
    bool power() const { return fault != Fault::NoPower && !(confirmations && fault == Fault::AfterConfirmPower); }
    bool clean() {
        assert(confirmations == 1 && !locked && uart.empty());
        ++cleanups;
        return true;
    }
    Pages* allocate(size_t n) {
        assert(n == delta.size() && stage.empty() && power());
        if (fault == Fault::NoMemory) return nullptr;
        return pages.reserve(n,std::malloc,std::free) ? &pages : nullptr;
    }
    std::string hash(const Pages& data) {
        assert(&data==&pages && data.size()==delta.size() && !locked);
        stage.clear();
        assert(data.visit([&](const uint8_t* src,size_t n) {
            stage.insert(stage.end(),src,src+n);
            return true;
        }));
        ++hashes;
        return stage == delta ? digest : std::string(64, '0');
    }
    bool confirm(const Upload& u) {
        assert(!locked && hashes == 1 && !confirmations && stage == delta);
        assert(u.source == origin && u.target == destination && u.sha == digest && u.used == delta.size());
        assert(u.action==jacce::modem::package::operation(origin,destination));
        assert(u.approval==(u.action=="UPGRADE" ? "" : "SIMCOM-CASE123") && replies.back()=="CONFIRM");
        ++confirmations;
        if (fault == Fault::BadRam) *pages.at(delta.size()-1,1) ^= 1;
        return fault != Fault::Cancel;
    }
    bool lock() {
        assert(!locked && hashes == 2 && confirmations && callsChecked && cleanups && power());
        ++locks;
        locked = fault != Fault::Lock;
        return locked;
    }
    bool unlock() {
        assert(locked && boot && sent == delta.size());
        assert(commands.back() == (split ? "AT*READVER\r" : "AT+SIMCOMATI\r"));
        ++unlocks;
        if (fault == Fault::Unlock) return false;
        locked = false;
        return true;
    }
    void progress(size_t n) {
        assert(locked && (n==delta.size() || n%32768==0) && n==sent);
        reply("PROGRESS " + std::to_string(n));
    }
    void queue(const std::string& s) { uart.insert(uart.end(), s.begin(), s.end()); }
    int read() {
        if (uart.empty()) return -1;
        auto c = static_cast<unsigned char>(uart.front());
        uart.pop_front();
        return c;
    }
    bool write(const uint8_t* ptr, size_t n) {
        if (binary) {
            assert(locked && !reset && n == std::min<size_t>(256, delta.size() - sent));
            assert(std::equal(ptr, ptr + n, delta.begin() + sent));
            if (fault == Fault::Stream && sent == 256) return false;
            sent += n;
            if (sent == delta.size()) {
                binary = false;
                queue("\r\nOK\r\n");
            }
            return true;
        }
        const std::string cmd(reinterpret_cast<const char*>(ptr), n);
        commands.push_back(cmd);
        const Split& response = reset ? updated : confirmations ? fresh : initial;
        if (cmd == "ATE0\r") queue("ATE0\r\nOK\r\n");
        else if (cmd == "AT+CGMM\r")
            queue(fault == Fault::Model ? "A7682S\r\nOK\r\n" : "+CGMM: \"A7682E\"\r\nOK\r\n");
        else if (cmd == "AT+SIMCOMATI\r") {
            if (fault == Fault::ShortOnly || fault == Fault::RevisionMissing) {
                queue("ERROR\r\n");
                return true;
            }
            std::string reported = origin, model = "A7682E";
            if (reset) {
                assert(boot && !resetting && locked && uint32_t(clock - resetAt) >= 14000);
                if (fault != Fault::WrongTarget) reported = destination;
                if (fault == Fault::WrongModel) model = "A7682S";
            } else if (confirmations && fault == Fault::ChangedSource) reported = destination;
            if (split) reported = response.rev + "\r\n" + response.build;
            queue("Manufacturer: SIMCOM\r\nModel: " + model + "\r\nRevision: " + reported +
                  "\r\nIMEI: 123456789012345\r\nOK\r\n");
        } else if (cmd == "AT+CSUB\r") {
            assert(split);
            queue(response.sub);
        } else if (cmd == "AT*READVER\r") {
            assert(split);
            queue(response.rf);
        } else if (cmd == "AT+CGMR\r") {
            queue(fault == Fault::ShortOnly ? "+CGMR: " + source + "\r\nOK\r\n" : "ERROR\r\n");
        } else if (cmd == "AT+CLCC\r") {
            assert(!locked && confirmations && !callsChecked);
            callsChecked = true;
            if (fault == Fault::Call) queue("+CLCC: 1,1,4,0,0\r\n");
            if (fault == Fault::Ring) queue("RING\r\n");
            queue("OK\r\n");
        } else if (cmd == "AT+LFOTA=?\r") {
            assert(!locked);
            queue(fault == Fault::Unsupported || (fault == Fault::ChangedCapability && confirmations)
                  ? "ERROR\r\n" : "+LFOTA: <0-1>,<File Size>\r\nOK\r\n");
        } else if (cmd == "AT+LFOTA?\r") {
            assert(locked);
            if (!sent) queue(fault == Fault::Preflight ? "+LFOTA: 1\r\nOK\r\n" : "+LFOTA: -1\r\nOK\r\n");
            else queue(fault == Fault::Verify ? "+LFOTA: 0\r\nOK\r\n" : "+LFOTA: 1\r\nOK\r\n");
        } else if (cmd == "AT+LFOTA=0,"+std::to_string(delta.size())+"\r") {
            assert(locked && !sent);
            queue("OK\r\n");
        } else if (cmd == "AT+LFOTA=1,"+std::to_string(delta.size())+"\r") {
            assert(locked && !sent);
            queue("\r\n> ");
            binary = true;
        } else if (cmd == "AT+CRESET\r") {
            assert(locked && !reset && sent == delta.size() && fault != Fault::Verify);
            reset = true;
            resetAt = clock;
            queue("OK\r\n");
        } else assert(false);
        return true;
    }
    void error(const std::string& expected) {
        const auto* result = session(*this);
        assert(result && result == expected);
        for (const auto& reply : replies) assert(reply.find("DONE") == std::string::npos);
        if (!locked) assert(!sent && !reset && !unlocks);
    }
};

void success() {
    Device d;
    assert(!session(d));
    assert(d.cursor == d.input.size() && d.stage == d.delta && d.sent == 1025);
    assert(d.locks == 1 && !d.locked && d.unlocks == 1 && d.hashes == 2);
    const std::vector<std::string> host{info, "READY", "ACK 256", "ACK 512", "ACK 768",
        "ACK 1024", "ACK 1025", "CONFIRM", "PROGRESS 1025", "DONE " + target};
    const std::vector<std::string> modem{"ATE0\r", "AT+CGMM\r", "AT+SIMCOMATI\r", "AT+LFOTA=?\r",
        "AT+CGMM\r", "AT+SIMCOMATI\r", "AT+CLCC\r", "AT+LFOTA=?\r", "AT+LFOTA?\r",
        "AT+LFOTA=0,1025\r", "AT+LFOTA=1,1025\r", "AT+LFOTA?\r", "AT+CRESET\r", "AT+SIMCOMATI\r"};
    assert(d.replies == host && d.commands == modem);
}

void inspection() {
    Device d;
    d.input = "JACCE7 INFO\nJACCE7 INFO\r\nJACCE7 EXIT\n";
    assert(!session(d) && d.replies == std::vector<std::string>({info, info}));
    assert(d.commands.size() == 4 && !d.confirmations && !d.locks && d.stage.empty());
    Device unavailable(Fault::Unsupported);
    unavailable.input = "JACCE7 INFO\nJACCE7 EXIT\n";
    assert(!session(unavailable) && unavailable.replies.back() == "INFO A7682E " + source + " 0");
    Device unknown(Fault::RevisionMissing);
    unknown.input = unavailable.input;
    assert(!session(unknown) && unknown.replies.back() == "INFO A7682E ? 1");
    Device partial;
    partial.input = "JACCE7 INFO\n" + begin + partial.frame(0) + "JACCE7 EXIT\n";
    assert(!session(partial) && !partial.locks && !partial.confirmations && partial.replies.back() == "ACK 256");
}

void hostFailures() {
    const std::string intro = "JACCE7 INFO\n";
    Device d;
    auto reject = [](const std::string& input, const char* reason) {
        Device bad;
        bad.input = input;
        bad.error(reason);
        assert(!bad.locks && !bad.confirmations && bad.commands.size() == 4);
    };
    reject("", "timeout");
    reject(begin, "unsupported");
    reject(intro + "JACCE7 BEGIN unknown\n", "package");
    reject(intro + std::string(553, 'X'), "frame");
    reject(intro + begin + d.frame(256), "block");
    reject(intro + begin + d.frame(0) + d.frame(0), "block");
    reject(intro + begin + "JACCE7 DATA 0 ff\n", "block");
    reject(intro + begin + d.frame(0) + "JACCE7 APPLY\n", "digest");
    for (auto pos : {intro.size(), d.input.find("DATA 256"), d.input.find("APPLY")}) {
        Device lost;
        lost.detachAt = pos;
        lost.error("link");
        assert(!lost.locks && !lost.confirmations && !lost.sent && lost.cursor == pos);
    }
    auto corrupted = d.input;
    corrupted[corrupted.find("DATA 0 ") + 7] = 'f';
    reject(corrupted, "digest");
}

void splitIdentity() {
    for (bool suffix : {false,true}) {
        Device d;
        d.useSplit();
        if (suffix) {
            d.initial.rev = d.fresh.rev = "A011B15V01A7682M7";
            d.updated.rev = "A011B18V03A7682M7";
        }
        assert(!session(d));
        assert(d.replies.front() == "INFO A7682E " + splitSource + " 1");
        assert(d.replies.back() == "DONE " + target && !d.locked);
        assert(std::count(d.commands.begin(),d.commands.end(),"AT+CSUB\r") == 3);
        assert(std::count(d.commands.begin(),d.commands.end(),"AT*READVER\r") == 3);
    }
    auto reject = [](auto damage) {
        Device a;
        a.useSplit();
        damage(a.initial);
        a.error("unsupported");
        assert(a.stage.empty() && !a.confirmations && !a.locks);
        Device b;
        b.useSplit();
        damage(b.fresh);
        b.error("recheck");
        assert(b.confirmations && !b.locks && !b.sent);
        Device c;
        c.useSplit();
        damage(c.updated);
        c.error("revision");
        assert(c.reset && c.locked && !c.unlocks && c.sent == c.delta.size());
    };
    reject([](Split& r){r.rev[3]='2';});
    reject([](Split& r){r.rev.insert(7,"V02");});
    reject([](Split& r){r.build.clear();});
    reject([](Split& r){r.build.back()='1';});
    reject([](Split& r){r.build += "\r\n" + r.build;});
    reject([](Split& r){r.sub = "+CSUB: B17V02\r\nOK\r\n";});
    reject([](Split& r){r.sub = "ERROR\r\n";});
    reject([](Split& r){r.sub.insert(0,r.sub.substr(0,14));});
    reject([](Split& r){r.rf.erase(0,r.rf.find("Release"));});
    reject([](Split& r){r.rf.insert(r.rf.find("(RF:"),"(RF: unknown)\r\n");});
    reject([](Split& r){r.rf.replace(r.rf.find("V102210927"),10,"V102210928");});
    reject([](Split& r){r.rf.replace(r.rf.find("A7682E"),6,"A7682S");});
    reject([](Split& r){r.rf.insert(r.rf.find("OK"),"RING\r\n");});
    reject([](Split& r){r.rf.insert(r.rf.find("OK"),"RDY\r\n");});
    reject([](Split& r){r.rf.erase(r.rf.find("OK"));});
    Device wrong;
    wrong.split = true;
    wrong.error("package");
    assert(!wrong.locks && !wrong.confirmations && wrong.stage.empty());
}

void interlocks() {
    auto before = [](Fault fault, const char* reason) {
        Device d(fault);
        d.error(reason);
        assert(!d.locked && !d.locks && !d.sent);
    };
    before(Fault::Model, "identity");
    before(Fault::ShortOnly, "unsupported");
    before(Fault::Unsupported, "unsupported");
    before(Fault::NoPower, "power");
    before(Fault::NoMemory, "memory");
    before(Fault::Cancel, "cancelled");
    before(Fault::AfterConfirmPower, "power");
    before(Fault::ChangedSource, "recheck");
    before(Fault::ChangedCapability, "recheck");
    before(Fault::Call, "recheck");
    before(Fault::Ring, "recheck");
    before(Fault::BadRam, "digest");
    Device refused(Fault::Lock);
    refused.error("interlock");
    assert(refused.locks == 1 && !refused.locked && !refused.sent);
}

void lockedFailures() {
    auto after = [](Fault fault, const char* reason, size_t count, bool rebooted) {
        Device d(fault);
        d.error(reason);
        assert(d.locks == 1 && d.locked && d.sent == count && d.reset == rebooted);
        assert(d.resetting == (fault == Fault::NoBoot));
        assert(d.unlocks == (fault == Fault::Unlock ? 1u : 0u));
        if (fault == Fault::Stream) assert(d.binary && d.commands.back() == "AT+LFOTA=1,1025\r");
    };
    after(Fault::Preflight, "preflight", 0, false);
    after(Fault::Stream, "stream", 256, false);
    after(Fault::Verify, "verify", 1025, false);
    after(Fault::NoBoot, "boot", 1025, true);
    after(Fault::WrongTarget, "revision", 1025, true);
    after(Fault::WrongModel, "model", 1025, true);
    after(Fault::Unlock, "lock", 1025, true);
}

namespace ota = jacce::fw::baseband::ota;
const std::string planLine = "LFOTA1 " + source + " " + target + " 1025 " + digest;
const std::string endpoint = "https://updates.example.invalid/firmware/test.bin";
const std::string plan = planLine + "\r\n" + endpoint + "\r\n";

void checkManifest() {
    auto valid = [](const std::string& text) {
        Upload upload;
        std::string url;
        const bool ok = ota::manifest(text,source,upload,url);
        if (ok) assert(upload.target==target && upload.sha==digest && upload.size==1025 && url==endpoint);
        return ok;
    };
    assert(valid(plan) && valid(planLine + "\n" + endpoint));
    {
        Upload local;
        std::string path;
        assert(ota::manifest(planLine+"\r\nLOCAL\r\n",source,local,path) && path==ota::localSource);
        for (const std::string where : {"local","LOCAL ","LOCAL\nEXTRA","/lfota.bin","file:///lfota.bin",
                                       "../lfota.bin","LOCAL\r\n\r\n",""})
        {
            Upload bad;
            assert(!ota::manifest(planLine+"\n"+where,source,bad,path));
        }
        Upload nul;
        assert(!ota::manifest(planLine+"\nLOCAL"+'\0',source,nul,path));
        Upload wrong;
        assert(!ota::manifest("LFOTA2 BEGIN "+planLine.substr(7)+"\nLOCAL",source,wrong,path));
    }
    for (const char* bad : {"http://updates.example/delta", "ftp://updates.example/delta",
                            "https://internal", "https://foo..test/delta", "https://foo.test:443/x",
                            "https://name:secret@foo.test/delta", "https://foo.test//path",
                            "https://foo.test/hi#frag", "https://foo.test/hi\nX: injected",
                            "https://foo.test/hi\\path", "https://foo.test/a b"})
        assert(!valid(planLine + "\n" + bad));
    assert(!valid(plan + "extra"));
    assert(!valid(plan + '\0'));
    assert(!valid("JACCE7 " + plan));
    assert(!valid(planLine + "\nhttps://foo.test/" + std::string(512,'a')));
    auto altered = plan;
    altered[altered.find("B17") + 2] = '6';
    assert(!valid(altered));
    altered = plan;
    altered[altered.find("B18") + 2] = '7';
    assert(!valid(altered));
    altered = plan;
    altered.replace(altered.find("1025 "),4,"1023");
    assert(!valid(altered));
    ota::Headers h;
    assert(!h.accept(200,1025,1025));
    h.add("content-length","1025");
    assert(h.accept(200,1025,1025) && !h.accept(302,1025,1025) && !h.accept(206,1025,1025));
    assert(!h.accept(200,1024,1025) && !h.accept(200,1025,1024));
    for (const char* key : {"Content-Length","Content-Encoding","Content-Range","Transfer-Encoding"}) {
        auto bad = h;
        bad.add(key,"1025");
        assert(!bad.accept(200,1025,1025));
    }
}

struct FakeStage {
    Device& d;
    bool same = true, available = true, intact = true;
    bool prepare(const std::string& revision,Upload& upload) {
        std::string url;
        if (!d.cardPlan.empty())
            return ota::manifest(d.cardPlan,revision,upload,url) && url=="LOCAL";
        std::string manifest = plan;
        if (d.split) manifest.replace(manifest.find(source),source.size(),splitSource);
        return same && ota::manifest(manifest,revision,upload,url);
    }
    bool read(Pages& data) {
        assert(data.size()==d.delta.size() && &data==&d.pages && !d.confirmations);
        for (size_t offset=0; offset<data.size(); offset+=4096) {
            const auto count=std::min<size_t>(4096,data.size()-offset);
            std::copy_n(d.delta.data()+offset,count,data.at(offset,count));
        }
        if (!intact) *data.at(0,1)^=1;
        return available;
    }
};

void fragmentedSession() {
    for (size_t bytes : {Pages::width-1,Pages::width,Pages::width+1,3*Pages::width+513,
                         jacce::modem::package::maxSize}) {
        for (bool local : {false,true}) {
            Device d(Fault::None,bytes);
            d.cardPlan="LFOTA1 "+source+" "+target+" "+std::to_string(bytes)+" "+digest+"\nLOCAL\n";
            FakeStage card{d};
            assert(!(local ? jacce::modem::maintenance::stagedSession(d,card) : session(d)));
            assert(d.stage==d.delta && d.confirmations==1 && d.hashes==2 && d.sent==bytes && d.unlocks==1);
        }
    }
    Device changed(Fault::BadRam,2*Pages::width+1);
    changed.error("digest");
    assert(changed.hashes==2 && !changed.locks && !changed.sent);
}

void liveAndLocal() {
    using jacce::modem::maintenance::stagedSession;
    for (const auto& to : {target, splitSource, std::string("A124B17V04A7682M7_A7682E_V102210927"),
                           std::string("A011B17V04A7682M7_A7682E_V102210927")}) {
        const std::string op = to==target ? "BEGIN" : to==splitSource ? "DOWNGRADE SIMCOM-CASE123" :
                               "CROSSGRADE SIMCOM-CASE123";
        for (bool local : {true,false}) for (Fault f : {Fault::None,Fault::Cancel,Fault::Verify}) {
            Device d(f);
            d.destination=to;
            if (to==splitSource) {
                d.split=true;
                d.origin=target;
                d.initial=d.fresh=b18;
                d.updated=b15;
            }
            const auto fields=d.origin+" "+to+" 1025 "+digest;
            d.cardPlan=(op=="BEGIN" ? "LFOTA1 " : "LFOTA2 "+op+" ")+fields+"\nLOCAL\n";
            d.input.replace(d.input.find(begin),begin.size(),"JACCE7 "+op+" "+fields+"\n");
            FakeStage card{d};
            const char* error=local ? stagedSession(d,card) : session(d);
            assert((d.cursor==0)==local && d.confirmations==1);
            if (f==Fault::None) {
                assert(!error && d.replies.back()=="DONE "+to && !d.locked && d.unlocks==1);
            } else if (f==Fault::Cancel) {
                assert(error && std::string(error)=="cancelled" && !d.sent && !d.locks);
            } else {
                assert(error && std::string(error)=="verify" && d.locked && !d.reset);
            }
        }
    }
}

void stagedInstall() {
    using jacce::modem::maintenance::stagedSession;
    Device d;
    FakeStage sd{d};
    assert(!stagedSession(d,sd));
    assert(!d.cursor && d.sent==1025 && d.hashes==2 && d.confirmations==1);
    assert(!d.locked && d.locks==1 && d.unlocks==1 && d.replies.back()=="DONE "+target);
    {
        Device split;
        split.useSplit();
        FakeStage card{split};
        assert(!stagedSession(split,card));
        assert(!split.cursor && !split.locked && split.confirmations==1 && split.unlocks==1);
        Device mismatch;
        mismatch.useSplit();
        mismatch.initial.rf.clear();
        FakeStage wrong{mismatch};
        assert(stagedSession(mismatch,wrong));
        assert(!mismatch.cursor && !mismatch.confirmations && !mismatch.locks && mismatch.stage.empty());
    }
    for (int i=0;i<3;++i) {
        Device bad;
        FakeStage damaged{bad,i!=0,i!=1,i!=2};
        assert(stagedSession(bad,damaged));
        assert(!bad.locks && !bad.confirmations && !bad.sent && !bad.cursor);
    }
    for (auto fault : {Fault::Model,Fault::ShortOnly,Fault::NoPower,Fault::Unsupported,
                       Fault::NoMemory,Fault::Cancel,Fault::AfterConfirmPower,Fault::ChangedSource,
                       Fault::Call,Fault::Ring,Fault::ChangedCapability,Fault::BadRam,Fault::Lock}) {
        Device bad(fault);
        FakeStage failed{bad};
        assert(stagedSession(bad,failed));
        assert(!bad.locked && !bad.sent && !bad.reset && !bad.cursor);
    }
    for (auto fault : {Fault::Preflight,Fault::Stream,Fault::Verify,Fault::NoBoot,
                       Fault::WrongTarget,Fault::WrongModel,Fault::Unlock}) {
        Device bad(fault);
        FakeStage failed{bad};
        assert(stagedSession(bad,failed));
        assert(bad.locked && !bad.cursor);
    }
}
} // namespace

int main() {
    success();
    inspection();
    hostFailures();
    splitIdentity();
    interlocks();
    lockedFailures();
    checkManifest();
    stagedInstall();
    liveAndLocal();
    fragmentedSession();
    std::puts("PASS BasebandSession: USB, disconnect, HTTPS plan, SD, SIMCOMATI, CSUB, RF, CLCC, consent, binary LFOTA, persistent lock, reboot verification");
}

// Host storage fixture. Exercise the production journal, the real codec
// and real JSON parsing. Only the board I/O is simulated.
#include "app/PhoneJournal.cpp"
#include <cstdio>
#include <set>

using namespace jacce::fw::phonejournal;

static void restart() {
    assert(!busHeld);
    for (auto& head : table) head = nullptr;
    activeBlock = nullptr;
    for (auto* ptr : allocations) std::free(ptr);
    allocations.clear();
}

static bool save(uint64_t id, Locator& where, bool unread=true, size_t length=512) {
    char key[17];
    std::snprintf(key,sizeof key,"%016llx",static_cast<unsigned long long>(id));
    JsonDocument doc;
    doc["k"] = key;
    doc["from"] = "Example";
    doc["text"] = std::string(length,'z');
    if (unread) doc["unread"] = true;
    bool internal = false;
    bool ok = append(Kind::Inbox,doc,key,&internal,&where);
    if (ok) assert(internal == (where.source == kFlashFile));
    return ok;
}

static std::set<uint64_t> scanAll(bool damage=false) {
    ScanCursor cursor;
    unsigned steps = 0;
    std::set<uint64_t> seen;
    auto visit = [&](const JsonDocument& doc, Locator loc) {
        assert(!busHeld);
        uint64_t id;
        assert(messageKey(doc,id));
        assert(loc.valid() && bool(loc.flags & 1) == (doc["unread"] | false));
        Locator indexed;
        assert(lookup(Kind::Inbox,id,indexed));
        (void)isRead(id);
        seen.insert(id);
    };
    for (;;) {
        assert(++steps < 1000);
        const auto start = bytesRead;
        const bool done = scanStep(Kind::Inbox,cursor,visit);
        assert(bytesRead-start <= kScanBytes && !busHeld);
        if (done) break;
    }
    assert(cursor.failed == damage);
    return seen;
}

int main() {
    constexpr auto inbox = SD_PATH_SMS "/in.v1";
    constexpr auto previous = SD_PATH_SMS "/in.old";
    constexpr auto readlog = SD_PATH_SMS "/read.v1";
    Locator loc;
    assert(save(1,loc,false));
    assert(SD.rename(inbox,previous));
    const auto oldBytes = SD.files.at(previous);
    restart();
    assert(scanAll().size()==1);
    assert(lookup(Kind::Inbox,1,loc) && loc.source==kOldFile && !(loc.flags & 1));
    assert(save(1,loc) && loc.source==kOldFile && !SD.exists(inbox));
    for (uint64_t id=2;id<=170;++id) {
        const auto start = bytesRead;
        assert(save(id,loc));
        assert(bytesRead-start <= size_t(loc.length)+3); // No full scan on insert.
    }
    assert(SD.files.at(inbox).size() > 128*1024 && SD.files.at(previous)==oldBytes);
    assert(SD.files.at(inbox).find("Example")==std::string::npos);
    assert(save(171,loc,true,6500) && loc.length>kScanBytes*5);
    const auto original = SD.files.at(inbox).size();
    assert(save(171,loc) && SD.files.at(inbox).size()==original);

    const uint64_t keys[] = {2,3,UINT64_C(0xfedcba9876543210)};
    assert(save(keys[2],loc));
    failWrite = true;
    assert(!markRead(keys,3) && !isRead(2));
    assert(!save(172,loc));
    failWrite = false;
    restart();
    assert(scanAll().size()==172 && !isRead(2) && !isRead(keys[2]));
    assert(!lookup(Kind::Inbox,172,loc));
    assert(markRead(keys,3) && isRead(2) && isRead(keys[2]) && !isRead(4));
    assert(SD.files.at(readlog).find("fedcba9876543210")==std::string::npos);
    const auto ackBytes = SD.files.at(readlog).size();
    assert(markRead(keys,3) && SD.files.at(readlog).size()==ackBytes);
    assert(save(172,loc));
    assert(save(999,loc));
    SD.files[inbox].pop_back(); // A complete authenticated line without its commit delimiter.
    assert(save(173,loc));
    restart();
    assert(scanAll().size()==174 && isRead(2) && isRead(keys[2]));
    assert(!lookup(Kind::Inbox,999,loc));
    JsonDocument restored;
    assert(lookup(Kind::Inbox,171,loc) && !(loc.flags & 2));
    assert(readAt(Kind::Inbox,loc,restored));
    assert(restored["text"].as<std::string>()==std::string(6500,'z'));
    assert(!readAt(Kind::Outbox,loc,restored));
    Locator broken = loc;
    ++broken.offset;
    assert(!readAt(Kind::Inbox,broken,restored));
    const auto start = bytesRead;
    assert(save(171,loc));
    assert(bytesRead-start == size_t(loc.length)+1);

    SD.mounted=false;
    for (uint64_t id=200;id<240;++id) assert(save(id,loc) && loc.source==kFlashFile);
    assert(LittleFS.files.at("/.phone-in.v1").size()>32*1024);
    const uint64_t local[] = {201,202};
    assert(markRead(local,2));
    handheld::storage::flash::freeBytes=256*1024;
    assert(!save(240,loc));
    assert(save(201,loc)); // Existing local messages do not need new space.
    restart();
    assert(scanAll().size()==40 && isRead(201) && !isRead(200));
    SD.mounted=true;
    restart();
    assert(scanAll().size()==214 && isRead(201) && isRead(2));
    JsonDocument outgoing;
    outgoing["text"]="Example";
    assert(append(Kind::Outbox,outgoing,nullptr,nullptr,&loc));
    assert(readAt(Kind::Outbox,loc,restored) && restored["text"]=="Example");
    assert(lookup(Kind::Inbox,3,loc));
    auto& byte=SD.files[inbox][loc.offset+40];
    byte=byte=='1'?'2':'1';
    restart();
    assert(scanAll(true).size()==213 && !lookup(Kind::Inbox,3,loc));
    assert(lookup(Kind::Inbox,4,loc));
    restart();
    std::puts("PASS journal paging, retained SD records, restart, read receipts, torn writes and flash reserve");
}

#pragma once

#include "FlashStore.h"
#include "SDStore.h"
#include "WriteQueue.h"
#include "MessageRecord.h"
#include "StorageLease.h"
#include "ConversationView.h"
#include <cerrno>
#include <vector>
#include <string>
#include <utility>

namespace handheld::storage {

class MessageTransactions final : public WriteQueue::Executor {
public:
    bool begin(FlashStore* flash, SDStore* sd, bool external, bool deferred);
    bool expireTemporaryMemos();
    void execute(const Request&, uint8_t*, size_t length, size_t capacity, Result&) override;
    void setExternal(bool enabled) { _external = enabled; clearSummaries(); }
    bool external() const { return _external; }

    struct Cursor {
        File directory;
        uint8_t peer[16] = {};
        uint32_t cutoff = 0;
        uint8_t medium = 0;
        bool opened = false, includeDeleted = false, audioOnly = false, flashOnly = false;
        Error error = Error::None;

        std::vector<char> listing; size_t listingAt = 0; bool listed = false, listingRefused = false;
    };

    void beginRecords(Cursor&, const uint8_t peer[16], MessageDocument* scratch = nullptr);
    bool nextRecord(Cursor&, RecordKey&);
    bool nextPeer(Cursor&, char peerHex[33]);
    bool nextPeer(const char* afterHex, char peerHex[33], Error&);
    Error load(const RecordKey&, MessageDocument&, StoredRecordHeader&, uint8_t* selectedMedium = nullptr);
    uint32_t deletedThrough(const uint8_t peer[16]);
    uint32_t nextCounter() const { return _nextCounter; }
    uint64_t mutationEpoch() const { return _mutationEpoch; }
    using RecentIds = std::vector<std::pair<uint32_t, std::string>>;

    Error summarize(const uint8_t peer[16], ConversationView&, ConversationSelector&,
        RecentIds* recent = nullptr, size_t recentCapacity = 0, uint32_t* latestRevision = nullptr);

private:
    struct Summary {
        ConversationView row;
        uint32_t counter = 0, revision = 0, used = 0;
        bool incoming = false;
    };
    static_assert(sizeof(Summary) == Budget::ConversationSummaryBytes, "Review summary retention budget");
    static constexpr size_t SummaryCapacity = Budget::conversationSummaryCapacity(WriteQueue::CompactProfile);
    void clearSummaries();
    void invalidateSummary(const uint8_t peer[16]);
    Summary* findSummary(const uint8_t peer[16]);
    void rememberSummary(const ConversationView&, const ConversationSelector&, uint32_t revision);
    void checkSummaryMedia();

    struct NameCache {
        bool valid = false, present = false;
        uint32_t generation = 0;
        char dir[96] = {};
        std::vector<char> names;
        int lookup(FlashStore& flash, const char* path);
    };

    struct SmallFile {
        bool valid = false;
        uint32_t generation = 0;
        int state = 0;
        size_t length = 0;
        char path[200] = {};
        uint8_t bytes[512] = {};
    };
    struct Medium {
        FlashStore* flash = nullptr;
        SDStore* sd = nullptr;
        NameCache* names = nullptr;
        bool isReady() const { return flash ? flash->isReady() : sd && sd->isReady(); }
        bool exists(const char* path) {
            if (flash && names && names->lookup(*flash, path) == 0) return false;
            return flash ? flash->exists(path) : sd && sd->exists(path);
        }
        bool remove(const char* path) { return flash ? flash->remove(path) : sd && sd->remove(path); }
        bool rename(const char* from, const char* to) { return flash ? flash->rename(from, to) : sd && sd->rename(from, to); }
        bool ensureDir(const char* path) { return flash ? flash->ensureDir(path) : sd && sd->ensureDir(path); }
        File open(const char* path, const char* mode = "r") {
            if (flash && names && mode[0] == 'r' && !mode[1] && names->lookup(*flash, path) == 0) { errno = ENOENT; return File(); }
            return flash ? flash->openFile(path, mode) : sd ? sd->openFile(path, mode) : File();
        }

        int listNames(const char* dir, std::vector<char>& out) { return flash ? flash->listNames(dir, out, NameListingLimit) : -1; }

        int readSmall(const char* path, uint8_t* out, size_t capacity, size_t& length);
        Error write(const char* path, const AtomicSource& source) { return flash ? flash->writeAtomic(path, source) : sd ? sd->writeAtomic(path, source) : Error::Unavailable; }
    };
    Medium medium(unsigned index) const {
        return index == 0 ? Medium{_flash, nullptr, _namesEnabled ? &_names : nullptr} : Medium{nullptr, _external ? _sd : nullptr, nullptr};
    }

public:

    struct ReadScope {
        ReadScope() : _previous(_namesEnabled) { _namesEnabled = true; }
        ~ReadScope() { _namesEnabled = _previous; }
        ReadScope(const ReadScope&) = delete;
        ReadScope& operator=(const ReadScope&) = delete;
    private:
        bool _previous;
    };
private:
    static NameCache _names;
    static SmallFile _small;
    static bool _namesEnabled;
    static constexpr size_t NameListingLimit = 64 * 1024;
    void path(const RecordKey&, unsigned medium, char output[128], const char* suffix = "") const;
    void directory(const uint8_t peer[16], unsigned medium, char output[96]) const;
    Error openDirectory(unsigned medium, const char* path, bool required, File&);
    static bool filename(const char*, uint32_t&, bool&);
    Error inspect(const RecordKey&, unsigned medium, const char* suffix, MessageDocument&, StoredRecordHeader&,
                  bool* parsed = nullptr);
    Error commit(const RecordKey&, MessageDocument&, bool creating, Result&, const uint8_t* audio = nullptr,
                 uint8_t referenceOnlyMedium = UINT8_MAX, bool requireFlash = false, bool existingOnly = false);
    File openAudio(const RecordKey&, unsigned medium, const StoredRecordHeader&,
                   uint8_t* output = nullptr, size_t offset = 0, size_t length = 0);
    Error ensureAudio(const RecordKey&, unsigned medium, const StoredRecordHeader&, const uint8_t* bytes);
    bool removeAudio(const RecordKey&, unsigned medium);
    void readAudio(const Request&, uint8_t*, size_t, Result&);
    void create(const Request&, uint8_t*, Result&, uint32_t reservedCounter = 0);
    void update(const Request&, Result&);
    void markRead(const Request&, Result&);
    void erase(const Request&, Result&);
    void eraseRecord(const Request&, Result&);
    Error recordDeletion(const RecordKey&, bool&, StoredRecordHeader* = nullptr);
    void read(const Request&, uint8_t*, size_t, Result&);
    void history(const Request&, uint8_t*, size_t, Result&);
    void pending(const Request&, uint8_t*, size_t, Result&);
    void prepared(const Request&, uint8_t*, size_t length, size_t capacity, Result&);
    void purgeJournal(const Request&, uint8_t*, size_t length, size_t capacity, Result&);
    void rrcTransaction(const Request&, uint8_t*, size_t length, size_t capacity, Result&);
    void memoTransaction(const Request&, uint8_t*, size_t length, size_t capacity, Result&);
    bool memoRetains(const RecordKey&, const StoredRecordHeader&, uint32_t revision);
    void conversationPage(const Request&, uint8_t*, size_t, Result&);
    void conversation(const Request&, uint8_t*, size_t, Result&);
    void trim(const Request&, Result&);
    void retainAudio(const Request&, Result&);
    void reclaim(const Request&, Result&);
    bool removable(const RecordKey&, const StoredRecordHeader&, MessageDocument&);
    bool mirrorVerified(const RecordKey&, MessageDocument&, const StoredRecordHeader&, Result&);
    bool evictInternal(const RecordKey&, MessageDocument&, const StoredRecordHeader&, bool cached, Result&);
    bool reserveCounter(uint32_t&);
    bool reserveRrcCounter(uint32_t& counter, uint32_t minimum);
    bool retainedCopy(const RecordKey&, unsigned medium, MessageDocument&);
    bool initializeCounter();
    uint32_t deletedThrough(const uint8_t peer[16], MessageDocument&, uint8_t* markerState = nullptr,
                            Error* markerError = nullptr);
    FlashStore* _flash = nullptr;
    SDStore* _sd = nullptr;
    bool _external = false, _deferred = false;
    uint8_t _blockedMedia = 0, _preferBackup = 0;
    uint32_t _nextCounter = 1, _reservedThrough = 0;
    uint32_t _rrcNextCounter = 1, _rrcReservedThrough = 0;
    uint64_t _mutationEpoch = 1;
    uint32_t _summaryClock = 0;
    uint8_t _summaryMedia = 0;
    Summary _summaries[SummaryCapacity];
};

}

#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include "AlignedStorageMemory.h"
#include "reticulum/LXMFStatus.h"

namespace handheld::storage {

struct Ticket {
    uint64_t sequence = 0;
    uint8_t slot = UINT8_MAX;
    constexpr bool valid() const { return sequence != 0 && slot != UINT8_MAX; }
};
constexpr bool operator==(Ticket a, Ticket b) {
    return a.sequence == b.sequence && a.slot == b.slot;
}
constexpr bool operator!=(Ticket a, Ticket b) { return !(a == b); }

enum class Operation : uint8_t {
    CreateIncoming, CreateOutgoing, UpdateStatus, MarkRead, DeleteConversation,
    ReadRecord, ReadHistoryPage, ReadPending, ReadConversationPage, ReadConversation, Trim,
    LoadPrepared, WritePrepared, LoadPurge, WritePurge, ClearPurge,
    RrcRead, RrcAppend, RrcWrite, RrcStatus, RrcPage, RrcMarkRead, RrcClear, RrcSavedRooms, RrcPrivateInbox, RrcObserve,
    ReadAudio,
    MemoRead, MemoBegin, MemoAppend, MemoSeal, MemoClear, MemoPromote, MemoCancel,
    RetryOutgoing, MemoExpire, DeleteRecord, RetainAudio, Reclaim
};
enum class Rejection : uint8_t {
    None, Busy, Invalid, TooLarge, NoMemory, Unavailable, Fenced, Exhausted
};
enum class Outcome : uint8_t { Committed, Failed, Cancelled };
enum class Error : uint8_t {
    None, Unavailable, Allocation, InvalidRecord, CounterExhausted,
    RevisionExhausted, Read, Write, Verify, Rename, Stale, Cancelled, Internal
};
enum class State : uint8_t { Free, Queued, CancelQueued, Running, Ready, Retired };
enum class HistoryDirection : uint8_t { Before, After };
enum class ConversationOrder : uint8_t { Recent, Peer };
enum class ConversationDirection : uint8_t { Before, After };

enum class HistoryMode : uint8_t { Card, CardNotLoaded, Rolling };

struct Submission {
    Ticket ticket;
    Rejection rejection = Rejection::Unavailable;
    constexpr bool accepted() const { return rejection == Rejection::None && ticket.valid(); }

};

struct RecordKey {
    uint8_t peer[16] = {};
    uint32_t counter = 0;
    bool incoming = false;
};

struct AudioMetadata {
    uint32_t checksum = 0;
    uint16_t length = 0;
    uint8_t mode = 0, state = 0;
};
static_assert(sizeof(AudioMetadata) == 8, "Audio metadata budget changed");

struct Request {

    RecordKey key;
    uint32_t identityGeneration = 0;
    uint32_t peerGeneration = 0;
    uint32_t offset = 0;
    uint8_t source[16] = {};
    uint8_t destination[16] = {};
    uint8_t messageId[32] = {};
    double timestamp = 0;
    uint16_t titleLength = 0;
    uint16_t contentLength = 0;
    uint16_t readCapacity = 0;
    AudioMetadata audio;
    Operation operation = Operation::CreateIncoming;
    uint8_t status = 0;
    messaging::DeliveryPolicy deliveryPolicy = messaging::DeliveryPolicy::DirectOnly;
    bool read = false;
    bool existingOnly = false;
    bool hasMessageId = false;
    HistoryDirection historyDirection = HistoryDirection::Before;

    ConversationOrder conversationOrder = ConversationOrder::Recent;
    ConversationDirection conversationDirection = ConversationDirection::After;
    bool hasConversationCursor = false;
};

struct MediumResult {
    bool attempted = false;
    bool committed = false;
    Error error = Error::None;
};

struct Result {

    RecordKey key;
    uint32_t revision = 0;
    uint32_t nextOffset = 0;
    uint32_t total = 0;
    int32_t unreadDelta = 0;
    int32_t countDelta = 0;
    int8_t conversationDelta = 0;
    uint16_t length = 0;
    uint8_t oldStatus = 0;
    uint8_t newStatus = 0;
    Outcome outcome = Outcome::Failed;
    Error error = Error::None;
    MediumResult flash;
    MediumResult sd;
    bool duplicate = false;
    bool enriched = false;
    bool more = false;
    bool audioBecameRetainable = false;
};

struct HistoryEntry {
    uint32_t counter = 0;
    bool incoming = false;
};
static_assert(sizeof(HistoryEntry) == 8, "History page entry budget changed");

struct StoredRecordHeader {
    uint8_t source[16] = {}, destination[16] = {}, messageId[32] = {};
    double timestamp = 0;
    uint32_t counter = 0, revision = 0, titleLength = 0, contentLength = 0;
    AudioMetadata audio;
    uint8_t status = 0;
    messaging::DeliveryPolicy deliveryPolicy = messaging::DeliveryPolicy::DirectOnly;
    bool incoming = false, read = false, hasMessageId = false;
    bool prepared = false;
};
static_assert(sizeof(StoredRecordHeader) <= 104, "Stored record response metadata grew");

struct Slot {
    Request request;
    Result result;
    uint64_t sequence = 0;
    std::atomic<State> state{State::Free};
};

struct Budget {
    static constexpr size_t NormalSlots = 4;
    static constexpr size_t ReservedSlots = 2;
    static constexpr size_t SlotCount = NormalSlots + ReservedSlots;
    static constexpr size_t SmallPayload = 512;
    static constexpr size_t LargePayload = 4096;
    static constexpr size_t LimitMessageBody = 3659;
    static constexpr size_t LimitJsonFile = 32768;
    static constexpr size_t LegacyMetadataAllowance = 256;
    static constexpr size_t LimitStoredFile = LimitJsonFile + LegacyMetadataAllowance;
    static constexpr size_t LimitNewJson = 6 * LimitMessageBody + 512;
    static constexpr size_t CardPayloadBytes = 3 * SmallPayload + LargePayload;
    static constexpr size_t LargeBoardPayloadBytes = NormalSlots * LargePayload;
    static constexpr size_t SlotBytes = SlotCount * sizeof(Slot);
    static constexpr size_t SlotCeiling = 1536;

    static constexpr size_t JsonAllocator = 7168;
    static constexpr size_t IoScratch = 1024;

    static constexpr size_t WorkerStack = 12288;
    static constexpr size_t RtosBookkeeping = 640;

    static constexpr size_t StoreBookkeeping = 512;

    static constexpr size_t ConversationSummaryBytes = 88;
    static constexpr size_t conversationSummaryCapacity(bool compact) { return compact ? 4 : 16; }
    static constexpr size_t conversationSummaryBytes(bool compact) {
        return ConversationSummaryBytes * conversationSummaryCapacity(compact);
    }
    static constexpr size_t IncomingRows = 4 * 80;
    static constexpr size_t ProofContexts = 12 * 160;
    static constexpr size_t CardHeapFloor = 12288;
    static constexpr size_t CardLargestBlockFloor = 8192;

    static constexpr size_t LegacyScratch = 56 * 1024;
    static constexpr size_t LegacyAllocation = LegacyScratch + AlignedStorageOverhead;

    static constexpr size_t ReducedLegacyScratch = JsonAllocator + 2048;

    static constexpr size_t payloadCapacity(bool cardputer, uint8_t slot) {
        return slot >= NormalSlots ? 0 :
            (cardputer && slot < NormalSlots - 1 ? SmallPayload : LargePayload);
    }
    static constexpr bool validBody(size_t title, size_t content) {
        return title <= LimitMessageBody && content <= LimitMessageBody - title;
    }

    static constexpr size_t storageWorkingSet(bool cardputer) {
        return (cardputer ? CardPayloadBytes : LargeBoardPayloadBytes) + SlotCeiling +
               JsonAllocator + IoScratch + StoreBookkeeping + WorkerStack + RtosBookkeeping +
               IncomingRows + ProofContexts + conversationSummaryBytes(cardputer);
    }
    static constexpr bool canReserveLegacy(size_t freeBytes, size_t largestBlock) {
        return freeBytes >= LegacyAllocation + CardHeapFloor && largestBlock >= LegacyAllocation;
    }
};

static_assert(sizeof(Slot) <= 256, "Storage slot descriptor/result exceeds its byte budget");
static_assert(Budget::SlotBytes <= Budget::SlotCeiling, "Storage slots exceed their pool budget");

static_assert(Budget::storageWorkingSet(true) == 31392, "Review Cardputer storage budget changes");
static_assert(Budget::storageWorkingSet(false) == 43200, "Review Deck/Pager storage budget changes");
static_assert(Budget::LimitNewJson <= Budget::LimitJsonFile, "New records must fit the retained schema");
static_assert(Budget::ReducedLegacyScratch < Budget::LegacyScratch, "Reduction must return reserve bytes");
static_assert(std::is_trivially_copyable<Request>::value && std::is_trivially_copyable<Result>::value,
              "Storage requests/results cannot retain heap or callback ownership");

}

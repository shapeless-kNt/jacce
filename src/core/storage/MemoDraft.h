#pragma once

#include "StorageContract.h"

namespace handheld::storage::memo {

constexpr uint8_t Mode = 0x03;
constexpr size_t FrameBytes = 4, FrameMs = 40;
constexpr size_t RecordBytes = 1500, PlaybackBytes = 3000, ChunkBytes = 256;

enum class State : uint8_t { Empty, Recording, Ready, Promoting, Sent };

struct Snapshot {
    uint32_t revision = 0, workingRevision = 0, outboxCounter = 0;
    uint16_t length = 0, workingLength = 0;
    State state = State::Empty;
    messaging::DeliveryPolicy policy = messaging::DeliveryPolicy::DirectOnly;
    bool interrupted = false;
};
static_assert(sizeof(Snapshot) <= 20, "Memo result metadata budget changed");

inline bool operation(Operation op) {
    return (op >= Operation::MemoRead && op <= Operation::MemoCancel) || op == Operation::MemoExpire;
}

struct Command {
    uint8_t local[16] = {}, peer[16] = {};
    uint32_t revision = 0, offset = 0;
    double timestamp = 0;
    messaging::DeliveryPolicy policy = messaging::DeliveryPolicy::DirectOnly;
};

}

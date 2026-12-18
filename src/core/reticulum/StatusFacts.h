#pragma once

#include "LXMFMessage.h"

namespace handheld {

struct StatusFacts {
    uint32_t revision;
    uint8_t desired, durable;
    bool pending, suppressed;
};

inline StatusFacts retainKnownStatus(StatusFacts current, StatusFacts known) {
    if (known.revision >= current.revision) {
        current.desired = known.desired;
        current.durable = known.durable;
        current.pending = known.pending;
        current.suppressed = known.suppressed;
    } else if (known.desired == uint8_t(LXMFStatus::DELIVERED) &&
               current.desired != uint8_t(LXMFStatus::DELIVERED)) {
        current.desired = uint8_t(LXMFStatus::DELIVERED);
        current.pending = true;
        current.suppressed |= known.suppressed;
    }
    return current;
}

}

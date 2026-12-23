#pragma once

#include <cstdint>

namespace handheld::rrc {

// An explicit jump acknowledges the entire prefix, even across pages.
template<class Lines>
uint32_t latestThrough(const Lines& lines, uint32_t firstUnread, bool hasNewer) {
    if (hasNewer || !firstUnread || lines.empty()) return 0;
    const auto last = lines.back().id;
    return last >= firstUnread ? last : 0;
}

// A durable room cursor acknowledges a prefix of the conversation. A tap
// on a newer page must not jump over a missing page or a failed read.
template<class Lines>
uint32_t readableThrough(const Lines& lines, uint32_t firstUnread, uint32_t displayed) {
    if (!firstUnread || displayed < firstUnread) return 0;
    uint32_t through = 0;
    for (const auto& line : lines) {
        if (line.id < firstUnread || line.outgoing || line.system) continue;
        if ((!through && line.id != firstUnread) || line.id > displayed) return 0;
        if (line.unavailable || line.truncated || line.text.empty()) return through;
        through = line.id;
        if (through == displayed) return through;
    }
    return 0;
}

}

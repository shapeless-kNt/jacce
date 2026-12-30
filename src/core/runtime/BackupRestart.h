#pragma once

#include "ServiceMailbox.h"

namespace handheld {

// Only the checkpointed backup restart uses this envelope. ServiceClient
// already carries the device generation, a uint32_t argument and binary
// payload. The reply cursor belongs to one RRC generation, independently
// of the device generation. An exact match handles the entire unsigned range.
template<class Backend, class Queue>
bool currentBackupRestart(const ServiceMailbox& box, uint8_t slot, ServiceState state,
                          const Backend& backend, const Queue& storage) {
    const auto& request = box.request(slot);
    if (request.operation != Operation::Restart ||
        std::memcmp(request.peer, "backup", sizeof "backup")) return true;
    uint32_t generation;
    // stopAdmissions() can cancel an initial LXMF write still in the queue.
    // Ordinary reads and network waits for already durable messages are safe.
    return state == ServiceState::Running && !storage.pendingMessageCreate() &&
           box.length(slot) == sizeof generation &&
           box.read(slot, &generation, sizeof generation) &&
           generation == backend.rrcStatus().generation &&
           request.argument == backend.rrcReplyRevision();
}

} // namespace handheld

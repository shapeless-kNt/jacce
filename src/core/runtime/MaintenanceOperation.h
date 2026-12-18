#pragma once

#include "MaintenanceBarrier.h"
#include "ServiceMessages.h"

class ProtocolBackend;
class UserConfig;
class IdentityManager;
class FlashStore;
class SDStore;
class AnnounceManager;

namespace handheld {
struct MaintenanceResult {
    bool ok = false;
    const char* detail = "Maintenance not ready";
};

MaintenanceResult performMaintenance(MaintenanceBarrier& barrier, const Request& request,
    ProtocolBackend& backend, UserConfig& config, IdentityManager& identities,
    FlashStore& flash, SDStore& sd, AnnounceManager* nodes);
}

#pragma once

#include <Arduino.h>
#include "config/BoardConfig.h"

#define WIFI_AP_PORT        4242
#define WIFI_AP_PASSWORD    "ratspeak"

#define PATH_IDENTITY       "/identity/identity.key"
#define PATH_IDENTITY_BAK   "/identity/identity.key.bak"
#define PATH_USER_CONFIG    "/config/user.json"

#define PATH_CONTACTS       "/contacts"
#define PATH_MESSAGES       "/messages"

inline constexpr char RATSPEAK_HUB_HOST[] = "rns.ratspeak.org";
#define MAX_TCP_CONNECTIONS         4
#define TCP_DEFAULT_PORT            4242
#define TCP_CONNECT_TIMEOUT_MS      10000

#define RSDECK_LIMIT_NODES             100
#define FLASH_MSG_CACHE_LIMIT         20
#define RSDECK_LIMIT_OUTQUEUE          20
#define RSDECK_RNODE_SINGLE_FRAME_RAW_MAX 254

#ifndef RSDECK_LIMIT_MESSAGES_PER_CONV
#define RSDECK_LIMIT_MESSAGES_PER_CONV 100
#endif
#ifndef ANNOUNCE_MAX_NODES
#define ANNOUNCE_MAX_NODES           RSDECK_LIMIT_NODES
#endif
#ifndef ANNOUNCE_MAX_NAME_CACHE
#define ANNOUNCE_MAX_NAME_CACHE      300
#endif
#ifndef ANNOUNCE_MAX_GLOBAL_PER_SEC
#define ANNOUNCE_MAX_GLOBAL_PER_SEC  10
#endif
#ifndef STORAGE_ASYNC_WRITES
#define STORAGE_ASYNC_WRITES         0
#endif
#ifndef STORAGE_DEFERRED_IO

#define STORAGE_DEFERRED_IO          STORAGE_ASYNC_WRITES
#endif
#ifndef USERCONFIG_NVS_LEGACY_READ
#define USERCONFIG_NVS_LEGACY_READ   0
#endif
#ifndef BOARD_DEFAULT_SD_STORAGE
#define BOARD_DEFAULT_SD_STORAGE     0
#endif
#ifndef BOARD_DEFAULT_WIFI_MODE
#define BOARD_DEFAULT_WIFI_MODE      RAT_WIFI_STA
#endif
#ifndef BOARD_DEFAULT_AUTOIFACE_MAX_PEERS
#define BOARD_DEFAULT_AUTOIFACE_MAX_PEERS 8
#endif
#ifndef HAS_CONTACT_RENAME
#define HAS_CONTACT_RENAME           true
#endif
#ifndef LEGACY_GPS_LOC_MIGRATION
#define LEGACY_GPS_LOC_MIGRATION     0
#endif
#ifndef LEGACY_READ_CTR_MIGRATION
#define LEGACY_READ_CTR_MIGRATION    0
#endif
#ifndef LEGACY_MSG_FILENAME_MIGRATION
#define LEGACY_MSG_FILENAME_MIGRATION 0
#endif

#define SCREEN_DIM_TIMEOUT_MS   30000
#define SCREEN_OFF_TIMEOUT_MS   60000
#define SCREEN_DIM_BRIGHTNESS   64

enum RadioRegion : uint8_t {
    REGION_AMERICAS  = 0,
    REGION_EUROPE    = 1,
    REGION_AUSTRALIA = 2,
    REGION_ASIA      = 3,
    REGION_COUNT     = 4
};

static constexpr uint32_t REGION_FREQ[REGION_COUNT] = {
    915000000, 868000000, 915000000, 923000000
};

static const char* const REGION_LABELS[REGION_COUNT] = {
    "Americas (915)", "Europe (868)", "Australia (915)", "Asia (923)"
};

#define SERIAL_BAUD  115200

#include "util/AnnounceData.h"

#include "check.h"
#include "storage/FlashVolume.h"
#include <cstring>
#include <initializer_list>

namespace flash = handheld::storage::flash;
static const char* mounted = nullptr;
static unsigned walks = 0;
static bool fail = false;
static size_t occupied = 1024;

bool esp_littlefs_mounted(const char* label) {
    return mounted && std::strcmp(mounted, label) == 0;
}

int esp_littlefs_info(const char* label, size_t* total, size_t* used) {
    if (!esp_littlefs_mounted(label) || fail) return -1;
    *total = 4096;
    if (used) {
        ++walks;
        *used = occupied;
    }
    return ESP_OK;
}

TEST(sim_sweep_and_capacity_queries_do_not_walk_the_flash) {
    for (const char* label : {"littlefs", "spiffs"}) {
        mounted = label;
        walks = 0;
        size_t total = 0, used = 0;
        for (int i = 0; i < 64; ++i) {
            CHECK(flash::mountedLabel());
            CHECK(flash::space(total));
            CHECK_EQ(total, 4096u);
        }
        CHECK_EQ(walks, 0u);
        CHECK(flash::space(total, &used));
        CHECK_EQ(walks, 1u);
        CHECK_EQ(used, 1024u);
    }
}

TEST(unavailable_volume_does_not_authorise_writes) {
    mounted = nullptr;
    size_t total = 0, used = 0;
    CHECK(!flash::mountedLabel());
    CHECK(!flash::space(total, &used));
    mounted = "littlefs";
    fail = true;
    CHECK(!flash::space(total, &used));
    fail = false;
}

TEST(flash_reserve_uses_one_consistent_walk) {
    for(const char* label : {"littlefs", "spiffs"}) {
        mounted=label;
        walks=0;
        occupied=1024;
        CHECK(flash::aboveReserve(3071));
        CHECK(!flash::aboveReserve(3072));
        CHECK(!flash::aboveReserve(3073));
        CHECK_EQ(walks,3u);
        occupied=size_t(-1);
        CHECK(!flash::aboveReserve(42));
        CHECK_EQ(walks,4u);
        occupied=1024;
        fail=true;
        CHECK(!flash::aboveReserve(0));
        fail=false;
    }
    mounted=nullptr;
    CHECK(!flash::aboveReserve(0));
}

int main() { return jacce_test::runAll(); }

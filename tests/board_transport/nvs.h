#pragma once
#include "../host/backup/nvs.h"
inline int nvs_erase_key(nvs_handle_t h,const char* key) {
    if (test::failWrite) { test::failWrite=false; return Fault; }
    return h->erase(key) ? ESP_OK : ESP_ERR_NVS_NOT_FOUND;
}

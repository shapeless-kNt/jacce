#pragma once

#include "modem/ModemPlatform.h"
#include <nvs.h>
#include <cstring>

namespace jacce::fw::phone {
// A local recovery receipt, excluded from portable configuration archives.
// One atomic key prevents concurrent GSM and DCS receipts. A bare digest
// denotes a GSM request. DCS prepends a type tag, never a PLMN or an
// AT parameter. Readers reject unsupported record sizes.
class TrialReceipt {
    using State=modem::GsmTrial;
    using Digest=modem::SimDigest;
    static constexpr char key[]="gsm_trial";
    static constexpr uint8_t dcsTag=0xd1;
    nvs_handle_t handle{};
public:
    ~TrialReceipt() { if (handle) nvs_close(handle); }

    State read(const Digest& owner) {
        if (!handle) {
            const auto rc=nvs_open("jacce_bb",NVS_READONLY,&handle);
            if (rc==ESP_ERR_NVS_NOT_FOUND) return State::None;
            if (rc!=ESP_OK) return State::Error;
        }
        uint8_t stored[1+sizeof owner.bytes];
        size_t n=sizeof stored;
        const auto rc=nvs_get_blob(handle,key,stored,&n);
        if (rc==ESP_ERR_NVS_NOT_FOUND) return State::None;
        if (rc!=ESP_OK) return State::Error;
        const bool dcs=n==sizeof stored && stored[0]==dcsTag;
        if (!dcs && n!=sizeof owner.bytes) return State::Error;
        if (std::memcmp(stored+(dcs ? 1 : 0),owner.bytes,sizeof owner.bytes)) return State::Other;
        return dcs ? State::DcsOwned : State::Owned;
    }

    bool change(const Digest& owner,bool arm,State kind=State::Owned) {
        if (kind!=State::Owned && kind!=State::DcsOwned) return false;
        if (handle) { nvs_close(handle); handle={}; }
        if (nvs_open("jacce_bb",NVS_READWRITE,&handle)!=ESP_OK ||
            read(owner)!=(arm ? State::None : kind)) return false;
        esp_err_t rc;
        if (!arm) rc=nvs_erase_key(handle,key);
        else if (kind==State::Owned) rc=nvs_set_blob(handle,key,owner.bytes,sizeof owner.bytes);
        else {
            uint8_t stored[1+sizeof owner.bytes]={dcsTag};
            std::memcpy(stored+1,owner.bytes,sizeof owner.bytes);
            rc=nvs_set_blob(handle,key,stored,sizeof stored);
        }
        return rc==ESP_OK && nvs_commit(handle)==ESP_OK &&
               read(owner)==(arm ? kind : State::None);
    }
};
}

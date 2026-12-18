#pragma once

#include <Arduino.h>
#include <vector>
#include <string>
#include "storage/FlashStore.h"
#include "storage/SDStore.h"

struct IdentitySlot {
    std::string hash;
    String displayName;
    String keyPath;
    bool nameComplete = false;
    bool active;
};

class IdentityManager {
public:
    bool begin(FlashStore* flash, SDStore* sd = nullptr);

    const std::vector<IdentitySlot>& identities() const { return _slots; }
    int count() const { return (int)_slots.size(); }

    int activeIndex() const { return _activeIdx; }

    int importIdentity(const String& displayName = "");

    int createIdentity(const String& displayName = "");

    bool deleteIdentity(int index);

    bool switchTo(int index);

    bool flushPending();
    bool setDisplayName(int index, const String& name, bool complete = true);

    bool validateSlot(int index) const;

    String getDisplayName(int index) const;

    bool syncNameFromActive(String& outName) const;

    void refresh();

    bool readActiveIdentityKey(uint8_t out[64]) const;

    bool readNvsIdentityKey(uint8_t out[64]) const;
    bool hasIdentityData() const;
    bool mirrorActiveIdentityToNvs();
    bool mirrorIdentityToNvs(const uint8_t key[64]) const;

    int createIdentityFromRaw(const uint8_t key[64], const char* hashHex);

private:
    void loadSlotMeta();
    bool saveSlotMeta(int nameIndex = -1, const String* name = nullptr, bool complete = false);
    bool _metadataDirty = false;
    bool _metadataReadable = true;
    mutable bool _nvsMirrorPending = false;
    String slotKeyPath(int slotNum) const;
    int nextFreeSlotNum() const;
    String importIdentityPath() const;
    bool adoptPathIdentityWhenNoActive();

    FlashStore* _flash = nullptr;
    SDStore* _sd = nullptr;
    std::vector<IdentitySlot> _slots;
    int _activeIdx = -1;

    static constexpr int MAX_IDENTITIES = 8;
    static constexpr const char* META_PATH = "/identity/slots.json";
    static constexpr const char* ID_DIR = "/identity";
};

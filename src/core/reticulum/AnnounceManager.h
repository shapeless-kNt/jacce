#pragma once

#include "config/Config.h"
#include "util/Bytes.h"
#include "storage/MirrorWriteState.h"
#include <dirent.h>
#include <functional>
#include <vector>
#include <string>
#include <string_view>
#include <map>

class SDStore;
class FlashStore;
class LoRaInterface;

struct DiscoveredNode {
    rs::Bytes hash;
    std::string name;
    std::string identityHex;
    int rssi = 0;
    float snr = 0;
    uint8_t hops = 0;
    unsigned long lastSeen = 0;
    bool saved = false;
    bool contactDirty = false; // Local persistence only, excluded from the UI fingerprint.
};

class AnnounceManager {
public:
    AnnounceManager(const char* aspectFilter = nullptr);
    virtual ~AnnounceManager();

    void receivedAnnounceEvent(const uint8_t destHash[16], const uint8_t identityHash[16],
                               const uint8_t* appData, size_t payloadLength, int rssi, float snr,
                               uint8_t hops);

    void setStorage(SDStore* sd, FlashStore* flash);
    void setLoRaInterface(LoRaInterface* li) { _loraIf = li; }
    void setLocalDestHash(const rs::Bytes& hash) { _localDestHash = hash; }
    bool saveContacts();
    bool flushPending();
    void loadContacts();
    bool deleteContact(int nodeIdx);

    bool deleteContactByHex(const std::string& hexHash);
    bool setContactName(const std::string& hexHash, const std::string& name);
    void loop();

    std::string lookupName(const std::string& hexHash) const;
    bool saveNameCache();
    void loadNameCache();

    const std::vector<DiscoveredNode>& nodes() const { return _nodes; }
    // Called only on the service owner, like all changes to _nodes.
    uint32_t nodeFingerprint();
    int nodeCount() const { return _nodes.size(); }
    int nodesOnlineSince(unsigned long maxAgeMs) const;
    const DiscoveredNode* findNode(const rs::Bytes& hash) const;
    const DiscoveredNode* findNodeByHex(const std::string& hexHash) const;
    bool addManualContact(const std::string& hexHash, const std::string& name);

    bool saveNode(const std::string& hexHash);
    void unsaveNode(const std::string& hexHash);
    void evictStale(unsigned long maxAgeMs = 3600000);
    void clearTransientNodes();
    void clearAll();

private:
    bool saveContact(DiscoveredNode& node);
    bool persistContacts(bool all);
    bool removeContact(const std::string& hexHash);
    bool commitContact(const std::string& hexHash, const String& json);
    void flushContactMirrors();
    void closeContactMirrorDirectory();
    bool mirrorContact(const char* filename);
    bool cacheName(std::string_view hash, std::string_view name);
    int findNodeIndex(const uint8_t* hash, size_t length) const;
    int findNodeIndexHex(const std::string& hash) const;

    // Invalidate after every mutation, including partial updates before
    // an early return. The published revision still depends on content.
    bool _nodesChanged = true;
    uint32_t _fingerprint = 0;
    std::vector<DiscoveredNode> _nodes;
    SDStore* _sd = nullptr;
    FlashStore* _flash = nullptr;
    LoRaInterface* _loraIf = nullptr;
    rs::Bytes _localDestHash;
    bool _contactsDirty = false;

    DIR* _contactMirrorDirectory = nullptr;
    bool _contactMirrorsPending = false;
    bool _contactMirrorRetry = false;
    bool _contactMirrorWaiting = false;
    unsigned long _lastContactMirrorAttempt = 0;
    MirrorWriteState _nameCacheWrites;
    bool _nameCachePersistenceBlocked = false;
    unsigned long _lastContactSave = 0;
    unsigned long _lastNameCacheSave = 0;

    std::map<std::string, std::string, std::less<>> _nameCache;
    unsigned long _globalAnnounceWindowStart = 0;
    unsigned int _globalAnnounceCount = 0;
    static constexpr unsigned int MAX_GLOBAL_ANNOUNCES_PER_SEC = ANNOUNCE_MAX_GLOBAL_PER_SEC;
    static constexpr int MAX_NODES = ANNOUNCE_MAX_NODES;
    static constexpr int MAX_NAME_CACHE = ANNOUNCE_MAX_NAME_CACHE;
    static constexpr unsigned long CONTACT_SAVE_INTERVAL_MS = 30000;
    static constexpr unsigned long ANNOUNCE_MIN_INTERVAL_MS = 200;

};

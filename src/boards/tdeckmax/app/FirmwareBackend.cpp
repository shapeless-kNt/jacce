#include "BluetoothChat.h"
#include "power/StandbyMeter.h"
#include "power/WakeStats.h"
#include "app/StandbyContext.h"
#include "audio/MasterVolume.h"
#include "ui/MasterVolume.h"
#include "EspNowChat.h"
#include "UtilityWorker.h"
#include "CallRecorder.h"
#include "SshWorker.h"
#include "IrcWorker.h"
#include "ui/BtFileCodec.h"
#include "ui/WavFormat.h"
#include "ui/I18n.h"
#include "ui/Cellular.h"
#include "modem/EmergencyNumbers.h"
#include "app/FirmwareBackend.h"
#include "app/FieldCheck.h"
#include "ui/TaskMemory.h"
#include <driver/gpio.h>
#include "app/PhoneJournal.h"
#include "app/Archive.h"
#include "app/BackupService.h"
#include "app/ModemBackup.h"
#include "app/BackupState.h"
#include <mbedtls/sha256.h>
#include "app/BasebandOta.h"
#include "usbnet/UsbNetwork.h"
#include "usbnet/UsbStorage.h"
#include "usbnet/SerialSession.h"
#include "usbnet/HealthProbe.h"

#include <Arduino.h>
#include <Preferences.h>
#include <nvs.h>
#include <esp_netif.h>
#include <driver/usb_serial_jtag.h>
#include <esp_timer.h>
#include <sys/time.h>
#include <ctime>
#include "ClockSettings.h"
#include "PasscodePolicy.h"
#include "app/PasscodeKdfEsp.h"
#include "entropy/Entropy.h"
#include <mbedtls/pkcs5.h>
#include <mbedtls/platform_util.h>
#include <freertos/semphr.h>
#include <cstring>
#include "ModemText.h"
#include "util/JsonInput.h"
#include <SD.h>
#include <LittleFS.h>
#include "storage/FlashVolume.h"
#include <miniz.h>
#include <esp_rom_crc.h>
#include <new>
#include <memory>
#include "hal/SharedSPIBus.h"
#include "config/Timezones.h"

#include <atomic>
#include "ui/FavoriteRecord.h"
#include "storage/CaptureQuiet.h"
#include <unistd.h>
#include <cstdio>
#include <cstdlib>

#include "Shell.h"
#include "Text.h"
#include "app/DataLink.h"
#include "app/LinkDns.h"
#include "app/WifiLink.h"
#include "app/Mesh.h"
#include "app/PowerLog.h"
#include "app/PowerManager.h"
#include "app/Lights.h"
#include "app/Telephony.h"
#include "config/AnnounceInterval.h"
#include "config/BoardConfig.h"
#include "hal/ClockConfidence.h"
#include "hal/NetworkTime.h"
#include "hal/FuelGauge.h"
#include "hal/Haptics.h"
#include "hal/Motion.h"
#include "reticulum/LXMFStatus.h"
#include "runtime/ServiceClient.h"
#include "storage/Hex.h"
#include "voice/AudioCoordinator.h"
#include "voice/VoiceWorker.h"

void jacceHaptic(uint8_t effect);
void jacceLoraAntenna(bool external);

static std::atomic<bool> memoForeground{false};
bool jacceMemoForeground() { return memoForeground.load(); }
void jacceShutdown(bool off, bool ready);
int jacceUsbStatus(bool diag);
void jacceSerialAccess(bool enable);
bool jacceRequestService(bool staged);
bool jacceRequestStorage();
bool jacceBackupAllowed();
void jacceRestartForBackup();
uint16_t jacceRails();
bool jacceBenchSleep();

#ifndef JACCE_CELLULAR
#define JACCE_CELLULAR 1
#endif

#ifndef JACCE_EMERGENCY_CALL
#define JACCE_EMERGENCY_CALL 1
#endif

bool jacceKeyHeld(char);
void jacceGameMusic(uint8_t);
void jacceGameTone(uint8_t);
bool jacceAlertAudio(const jacce::notify::Profile&);
bool jacceAlertAudioPlaying();
void jacceStopAlertAudio();
void jacceAlertVibration(bool);
void jacceVibrationEnabled(bool enabled);
void jacceMotionEnabled(bool enabled);
void jacceTouchStandby(bool enabled);
namespace jacce::fw {

namespace field {
RTC_NOINIT_ATTR volatile Request invitation;
static Sequence run;
static Lines lines;
static unsigned startupError,trialError;
static uint32_t trialAt;
struct Result { int code=0;size_t bytes=0;unsigned items=0,summaries=0,stack=0; };
static Result results[3];
void boot(bool resuming){
    if(invitation.take(resuming))run.begin(millis(),true);
}
}

namespace utilityworker {
bool reserveFeed(std::string& data, size_t n) noexcept {
    if(n>data.max_size())return false;
    try { data.reserve(n); return true; }
    catch(const std::bad_alloc&) { return false; }
}
}
size_t FirmwareBackend::feedBytes(){return utilityworker::feedBytes();}
bool FirmwareBackend::releaseFeed(){return utilityworker::releaseFeed();}
ui::tasks::Work FirmwareBackend::taskWork(const char* id,unsigned job){
    if(job<utility::jobCount) return {utilityworker::taskBytes(job),utilityStatus(job)==1};
    if(!strcmp(id,"ssh")) {
        const bool active=sshworker::active();
        return {sshworker::cacheBytes()+(active ? sshworker::stackBytes : 0u),active||ssh_waiting_};
    }
    if(!strcmp(id,"bitchx")) {
        unsigned count=0;
        for(unsigned n=0;n<irc::networks;n++) count+=ircworker::active(n);
        return {count*ircworker::stackBytes,count!=0||irc_waiting_};
    }
    return {};
}

// Keep construction of Change (including the room string) in one place.
// Message IDs and the incoming flag are only needed by message events.
static void emitChange(std::vector<ui::Change>& out, ui::Change::What what) {
    out.push_back({what});
}

static void emitChange(std::vector<ui::Change>& out, ui::Change::What what,
                       uint32_t conv, uint32_t msg, bool incoming) {
    out.push_back({what, conv, msg, incoming});
}

namespace {

Lights lights;
constexpr uint32_t kEmergencyCallbackMs = 30u * 60u * 1000u;

bool emergencyAllowed(const model::Model& m,const std::string& number) {
    const auto& st=m.status;
    return m.features.emergency_call && modem::emergency::allowed(number,
        st.modem==model::ModemState::NoSim,st.onNetwork() ? st.plmn : std::string{});
}

void stub(const char* tag, const char* what) {
    static const char* seen[32];
    static size_t n = 0;
    for (size_t i = 0; i < n; ++i)
        if (seen[i] == what) return;
    if (n < sizeof seen / sizeof seen[0]) seen[n++] = what;
    Serial.printf("[%s] %s: not wired yet (A4 stub)\n", tag, what);
}

std::string peerHex(const uint8_t peer[16]) {
    static const char* d = "0123456789abcdef";
    std::string h(32, '0');
    for (int i = 0; i < 16; ++i) {
        h[2 * i] = d[peer[i] >> 4];
        h[2 * i + 1] = d[peer[i] & 15];
    }
    return h;
}

model::Delivery delivery(uint8_t status) {
    using handheld::messaging::failedStatus;
    switch (LXMFStatus(status)) {
        case LXMFStatus::DRAFT:
        case LXMFStatus::QUEUED:
        case LXMFStatus::PROP_QUEUED: return model::Delivery::Queued;
        case LXMFStatus::SENDING:
        case LXMFStatus::PROP_SENDING: return model::Delivery::Sending;
        case LXMFStatus::DELIVERED: return model::Delivery::Delivered;
        default: break;
    }
    return failedStatus(status) ? model::Delivery::Failed : model::Delivery::Sent;
}

}

std::string FirmwareBackend::nameFor(const std::string& hex) {
    auto& c = mesh::client();
    std::string n = c.nodes.lookupName(hex);
    if (!n.empty()) {
        n = text::sanitizeUntrusted(n, 40 * 4);
        peer_names_[hex] = n;
        return n;
    }
    const auto known = peer_names_.find(hex);
    if (known != peer_names_.end()) return known->second;
    if (hex.size() == 32 && names_asked_.insert(hex).second) {
        const uint32_t id = c.requestPeerName(hex, [this, hex](const handheld::Result& r, const char* text) {
            if (r.outcome != handheld::Outcome::Ok) {
                names_asked_.erase(hex);
                return;
            }
            if (!text || !r.length) return;
            peer_names_[hex] = text::sanitizeUntrusted(std::string(text, r.length), 40 * 4);
            names_changed_ = true;
        });
        if (!id) names_asked_.erase(hex);
    }
    return text::shortHash(hex);
}

model::Conversation* FirmwareBackend::find(uint32_t conv) { return model_ ? model_->conversation(conv) : nullptr; }

model::Conversation& FirmwareBackend::lxmfConversation(const std::string& hex, const std::string& title) {
    for (auto& c : model_->conversations)
        if (c.kind == model::Kind::Lxmf && c.address == hex) return c;
    model::Conversation c;
    c.id = next_conv_id_++;
    c.kind = model::Kind::Lxmf;
    c.address = hex;
    c.title = title.empty() ? text::shortHash(hex) : title;
    model_->conversations.push_back(std::move(c));
    return model_->conversations.back();
}

void FirmwareBackend::pollMesh(model::Model& m, std::vector<ui::Change>& out) {
    auto& c = mesh::client();
    const auto& st = c.status();
    if (st.lora != lora_ || st.sd != sd_) {
        lora_ = m.status.lora_ok = st.lora;
        sd_ = m.status.storage_ok = st.sd;
        emitChange(out, ui::Change::Status);
    }
    bool mesh_changed = false;
    if (m.mesh.identity_hash.empty() && st.ready) {
        m.mesh.identity_hash = c.protocol.destinationHashHex().c_str();
        mesh_changed = true;
    }
    if (st.paths != paths_) {
        paths_ = m.mesh.paths = st.paths;
        mesh_changed = true;
    }

    if (uint8_t(st.propagation.status) != sync_status_) {
        using handheld::propagation::SyncStatus;
        sync_status_ = uint8_t(st.propagation.status);
        std::string label = handheld::propagation::syncLabel(st.propagation.status);
        for (auto& ch : label) ch = char(tolower(uint8_t(ch)));

        if (st.propagation.status == SyncStatus::Unsupported) label = "a waiting message is too large for jacceOS";
        m.mesh.sync_state = st.propagation.status == SyncStatus::Off ? "" : label;
        if (st.propagation.status == SyncStatus::Complete) m.mesh.last_sync = now();
        bool any = false;
        for (uint8_t b : st.propagation.node) any |= b != 0;
        if (any) m.mesh.propagation_node = nameFor(peerHex(st.propagation.node));
        mesh_changed = true;
    }
    if (c.nodes.revision() != node_revision_) {
        node_revision_ = c.nodes.revision();
        m.mesh.announces.clear();
        const unsigned long now = millis();
        const int64_t wall = this->now();
        for (const auto& n : c.nodes.nodes()) {
            model::Announce a;
            a.hash = n.hash.toHex().c_str();
            a.name = n.name.empty() ? text::shortHash(a.hash) : text::sanitizeUntrusted(n.name, 40 * 4);
            a.hops = n.hops;
            a.rssi = int16_t(n.rssi);
            a.snr = n.snr;
            a.heard = wall ? wall - int64_t((now - n.lastSeen) / 1000) : 0;
            m.mesh.announces.push_back(std::move(a));
        }
        mesh_changed = true;

        bool contacts_changed = false;
        for (const auto& n : c.nodes.nodes()) {
            if (!n.saved) continue;
            const std::string hex = n.hash.toHex().c_str();
            const std::string name = n.name.empty() ? text::shortHash(hex) : text::sanitizeUntrusted(n.name, 40 * 4);
            model::Contact* found = nullptr;
            for (auto& k : m.contacts)
                if (k.lxmf == hex) found = &k;
            if (!found) {
                model::Contact k;
                for (const auto& entry : m.contacts) next_contact_id_ = std::max(next_contact_id_, entry.id + 1);
                k.id = next_contact_id_++;
                k.name = name;
                k.lxmf = hex;
                m.contacts.push_back(std::move(k));
                contacts_changed = true;
            } else if (found->phone.empty() && found->name == hex.substr(0,12) && found->name != name) {
                // Fill an unnamed node only. A stale snapshot must never
                // overwrite the local alias while its save is in flight.
                found->name = name;
                contacts_changed = true;
            }
        }
        if (contacts_changed) emitChange(out, ui::Change::Settings);
        names_changed_ = true;
    }

    if (names_changed_) {
        names_changed_ = false;
        for (auto& conv : m.conversations) {
            if (conv.kind != model::Kind::Lxmf) continue;
            const std::string name = nameFor(conv.address);
            if (name != text::shortHash(conv.address)) conv.title = name;
        }
        emitChange(out, ui::Change::Conversations);
    }
    if (mesh_changed) emitChange(out, ui::Change::Mesh);
}

void FirmwareBackend::pollConversationList(model::Model& m, std::vector<ui::Change>& out) {
    constexpr size_t kRecentPeers = 16;
    using Window = handheld::history::ConversationList;
    auto& c = mesh::client();
    auto& w = c.conversationWindow();
    if (w.state() == Window::State::Closed) {
        list_scan_total_ = 0;
        list_scanning_ = false;
        c.watchConversations();
        return;
    }
    if (!w.visible() || !w.statusReady() || w.revision() == list_revision_) return;
    list_revision_ = w.revision();
    const auto& status = c.status();
    // Visit one published page per poll. Return to the live first page as
    // soon as an arrival supersedes a background scan.
    if (w.canPrevious() && incoming_revision_ != status.incomingRevision) {
        w.acknowledgePublication(list_revision_);
        list_scanning_ = false;
        w.first();
        return;
    }
    const bool recent = (w.pageNumber() - 1) < kRecentPeers / Window::PageSize;
    bool changed = false;
    uint32_t newestIncomingConv=0;
    for (size_t i = 0; i < w.count(); ++i) {
        const auto* row = w.row(i);
        if (!row || (row->flags & handheld::storage::ConversationView::Unavailable)) continue;
        const std::string hex = peerHex(row->peer);
        if (!recent && !row->unreadCount && std::none_of(m.conversations.begin(), m.conversations.end(),
                [&](const model::Conversation& conv) { return conv.kind == model::Kind::Lxmf && conv.address == hex; })) continue;
        auto& conv = lxmfConversation(hex, nameFor(hex));
        changed = true;
        if(!newestIncomingConv && row->unreadCount>conv.unread && (row->flags & handheld::storage::ConversationView::LastIncoming))newestIncomingConv=conv.id;
        conv.unread = uint16_t(std::min<uint32_t>(UINT16_MAX, row->unreadCount));

        if (row->previewLength || w.previewCounter(i)) {
            model::Message msg;
            msg.outgoing = !(row->flags & handheld::storage::ConversationView::LastIncoming);
            // Same peer-local key as pollHistory(). A list publication alone
            // must not change the identity of a pending lock-screen tap.
            const uint32_t counter = w.previewCounter(i);
            msg.id = counter && counter <= UINT32_MAX / 2 ? counter * 2 + !msg.outgoing : 0;
            msg.lxmf_preview = true;
            msg.text = text::sanitizeUntrusted(std::string(row->preview, row->previewLength), 64);
            if (row->flags & handheld::storage::ConversationView::PreviewTruncated) msg.text += "...";
            msg.time = int64_t(row->timestamp);
            msg.state = msg.outgoing ? delivery(row->status) : model::Delivery::Received;
            if (conv.id == open_conv_) latest_preview_ = std::move(msg);
            else conv.messages.assign(1, std::move(msg));
        }
    }
    w.acknowledgePublication(list_revision_);
    if (changed) emitChange(out, ui::Change::Conversations);

    const uint32_t incoming = status.incomingRevision;
    if (newestIncomingConv && incoming_revision_ != UINT32_MAX && incoming != incoming_revision_) {
        auto* conv=m.conversation(newestIncomingConv);
        const auto id = newestIncomingConv == open_conv_ ? latest_preview_.id :
                        conv && !conv->messages.empty() ? conv->messages.back().id : 0;
        emitChange(out, ui::Change::Message, newestIncomingConv, id, true);
    }
    incoming_revision_ = incoming;
    // ConversationList has only two rows. Keep a bounded recent list plus
    // unread peers, and never rescan an unchanged store on returning to page 1.
    const bool missing = status.unread >= 0 && m.unread(model::Kind::Lxmf) != uint32_t(status.unread);
    if (!w.canPrevious() && (list_scan_revision_ != status.storeRevision || list_scan_total_ != w.total())) {
        list_scanning_ = list_scan_total_ != w.total() || missing;
        list_scan_total_ = w.total();
        list_scan_revision_ = status.storeRevision;
    }
    if (list_scanning_ && w.canNext() && (w.pageNumber() * Window::PageSize < kRecentPeers || missing) &&
        w.nextPage()) return;
    list_scanning_ = false;
    if (w.canPrevious()) w.first();
}

void FirmwareBackend::pollHistory(std::vector<ui::Change>& out) {
    if (!open_conv_ || rrc_.roomOpen()) return;
    using Window = handheld::history::HistoryWindow;
    auto& h = mesh::client().historyWindow();
    model::Conversation* conv = find(open_conv_);
    if (!conv) return;
    uint8_t peer[16];
    if (h.state() == Window::State::Closed || !handheld::storage::decodeHex(conv->address.data(), conv->address.size(), peer, 16) ||
        memcmp(h.peer(), peer, 16) || h.state() == Window::State::Retrying || h.state() == Window::State::Exhausted) {
        if (!conv->history_failed) {
            conv->history_failed = true;
            conv->history_loading = false;
            emitChange(out, ui::Change::Message, conv->id, 0, false);
        }
        return;
    }
    // A newer refresh can be queued before this poll consumes a publication.
    // Release the obsolete frame so it cannot block the next read.
    if (h.visible() && h.state() == Window::State::Loading) h.acknowledgePublication(h.revision());
    if (!h.visible() || h.state() != Window::State::Ready ||
        (h.revision() == history_revision_ && h.statusRevision() == history_status_revision_)) return;
    history_revision_ = h.revision();
    history_status_revision_ = h.statusRevision();
    if (seek_unread_ && conv->unread && h.canOlder()) {
        bool found = false;
        for (size_t i = 0; i < h.spanCount(); ++i) {
            const auto* span = h.span(i);
            if (span && span->incoming() && !(span->flags & Window::Span::Read)) { found = true; break; }
        }
        if (!found) {
            h.acknowledgePublication(history_revision_);
            if (h.older()) return;
        }
    }
    seek_unread_ = false;
    conv->history_loading = false;
    conv->history_failed = !h.spanCount() && conv->unread;
    conv->history_older = h.canOlder();
    conv->history_newer = h.canNewer();
    conv->history_full = h.mode() == Window::Mode::Full;
    // Keep the list preview usable during a failed or incomplete read.
    if (!conv->history_failed) conv->messages.clear();
    for (size_t i = 0; i < h.spanCount(); ++i) {
        const auto* sp = h.span(i);
        if (!sp) continue;
        model::Message msg;
        msg.id = sp->counter * 2 + (sp->incoming() ? 1 : 0);
        msg.outgoing = !sp->incoming();
        msg.lxmf_counter = sp->counter;
        msg.lxmf_unread = sp->incoming() && !(sp->flags & Window::Span::Read);
        msg.lxmf_unavailable = sp->unavailable();
        msg.lxmf_more = sp->more();
        const char* t = h.text(i);
        msg.text = sp->unavailable() ? std::string(TR("Message unavailable"))
                   : sp->hasAudio()  ? std::string(sp->audioLabel())
                                     : text::sanitizeUntrusted(t ? std::string(t, sp->textLength) : std::string());
        msg.audio_ms = sp->nativeAudio() ? uint16_t(sp->audioSeconds() * 1000) : 0;
        msg.time = int64_t(sp->timestamp);
        msg.state = msg.outgoing ? delivery(sp->status) : model::Delivery::Received;
        conv->messages.push_back(std::move(msg));
    }
    h.acknowledgePublication(history_revision_);
    if (!conv->history_full && !conv->history_newer && !h.newBelow()) h.setViewportAtNewest(true);
    emitChange(out, ui::Change::Message, conv->id, conv->messages.empty() ? 0 : conv->messages.back().id, false);
}

namespace {

constexpr size_t kPhoneTailBytes = 32768, kPhoneLineBytes = 8192, kPhoneRecords = 80;
constexpr const char* kSmsInbox = SD_PATH_SMS "/inbox.jsonl";
constexpr const char* kSmsOutbox = SD_PATH_SMS "/outbox.jsonl";
constexpr const char* kCallLog = SD_PATH_SMS "/calls.jsonl";

template<class Fn> void readPhoneTail(const char* path, Fn fn) {
    SharedSPILock lock(pdMS_TO_TICKS(100));
    if (!lock.locked() || SD.cardType() == CARD_NONE) return;
    File file = SD.open(path, FILE_READ);
    if (!file) return;
    size_t size = file.size();
    if (size > kPhoneTailBytes) {
        if (!file.seek(size - kPhoneTailBytes)) return;

        while (file.available() && file.read() != '\n') {}
    }
    std::string line;
    bool discard = false;
    while (file.available()) {
        int c = file.read();
        if (c < 0) break;
        if (c == '\n') {
            if (!discard && !line.empty()) {
                JsonDocument doc;
                if (!handheld::readMemoryJson(doc, line) && doc.is<JsonObject>()) fn(doc);
            }
            line.clear(); discard = false;
        } else if (!discard) {
            if (line.size() == kPhoneLineBytes) { line.clear(); discard = true; }
            else line.push_back(static_cast<char>(c));
        }
    }
}
using PhoneIndex = sms::Index<phonejournal::Locator>;
using SmsLocator = phonejournal::Locator;

uint64_t smsKey(const JsonDocument& doc) {
    const char* key = doc["k"] | "";
    if (strlen(key) != 16 || strspn(key, "0123456789abcdefABCDEF") != 16) return 0;
    return strtoull(key, nullptr, 16);
}

// Legacy files remain read-only. Track byte offsets across bounded chunks,
// including records straddling a chunk boundary, without keeping the bus.
bool scanLegacySms(bool outgoing, phonejournal::ScanCursor& cursor, const phonejournal::Visitor& visit) {
    uint8_t bytes[1024];
    size_t count = 0;
    {
        SharedSPILock bus(pdMS_TO_TICKS(8));
        if (!bus.locked()) {
            if (++cursor.retries < 16) return false;
            cursor.failed = true;
            return true;
        }
        cursor.retries = 0;
        const char* path = outgoing ? kSmsOutbox : kSmsInbox;
        if (SD.cardType() == CARD_NONE || !SD.exists(path)) {
            if (cursor.offset) cursor.failed = true;
            return true;
        }
        File file = SD.open(path, FILE_READ);
        if (!file || file.size() > UINT32_MAX) { cursor.failed = true; return true; }
        if (!cursor.limit) cursor.limit = uint32_t(file.size());
        if (cursor.offset >= cursor.limit) return true;
        const auto want = std::min<size_t>(sizeof bytes, cursor.limit - cursor.offset);
        if (!file.seek(cursor.offset) || (count = file.read(bytes, want)) != want) { cursor.failed = true; return true; }
    }
    for (size_t i = 0; i < count; ++i) {
        const char ch = char(bytes[i]);
        ++cursor.offset;
        if (ch != '\n' && !cursor.skip) {
            if (cursor.partial.size() == kPhoneLineBytes) { cursor.skip = cursor.failed = true; cursor.partial.clear(); }
            else cursor.partial.push_back(ch);
        }
        if (ch != '\n' && cursor.offset != cursor.limit) continue;
        if (!cursor.skip && !cursor.partial.empty()) {
            JsonDocument doc;
            if (!handheld::readMemoryJson(doc, cursor.partial) && doc.is<JsonObject>()) {
                const auto n = uint16_t(cursor.partial.size());
                visit(doc, {uint32_t(cursor.offset - n - (ch == '\n')), n,
                            outgoing ? PhoneIndex::LegacyOutbox : PhoneIndex::LegacyInbox, 0});
            } else cursor.failed = true;
        }
        cursor.partial.clear();
        cursor.skip = false;
    }
    return cursor.offset >= cursor.limit;
}

bool readLegacySms(const SmsLocator& loc, JsonDocument& doc) {
    if (!loc.valid() || loc.length > kPhoneLineBytes) return false;
    std::string line(loc.length, '\0');
    {
        SharedSPILock bus(pdMS_TO_TICKS(16));
        if (!bus.locked() || SD.cardType() == CARD_NONE) return false;
        File file = SD.open(loc.source == PhoneIndex::LegacyInbox ? kSmsInbox : kSmsOutbox, FILE_READ);
        if (!file || !file.seek(loc.offset) ||
            file.read(reinterpret_cast<uint8_t*>(&line[0]), loc.length) != loc.length) return false;
    }
    return !handheld::readMemoryJson(doc, line) && doc.is<JsonObject>();
}

model::Message smsFromDocument(const JsonDocument& doc, bool outgoing, uint32_t id, bool unread) {
    model::Message msg;
    msg.id = id;
    msg.outgoing = outgoing;
    msg.direct_read = !unread;
    msg.via = model::Via::Cellular;
    msg.time = doc["t"] | int64_t(0);
    msg.sms_key = outgoing ? 0 : smsKey(doc);
    msg.text = text::sanitizeUntrusted(doc["text"] | "", 4096);
    if (msg.text.empty()) msg.text = "(message could not be decoded)";
    if (doc["incomplete"] | false) msg.text += " [incomplete]";
    msg.state = !outgoing ? model::Delivery::Received :
                (doc["sent"] | false) ? model::Delivery::Sent : model::Delivery::Failed;
    msg.sms_uncertain = outgoing && (doc["uncertain"] | false);
    if (outgoing && msg.state == model::Delivery::Failed)
        msg.sms_error = text::sanitizeUntrusted(doc["reason"] | "", 192);
    return msg;
}

void smsPreview(model::Conversation& conv, const model::Message& msg) {
    if (!conv.messages.empty()) {
        auto& current = conv.messages.back();
        if (current.id != msg.id) {
            const bool oldUnread = !current.outgoing && !current.direct_read;
            const bool newUnread = !msg.outgoing && !msg.direct_read;
            if (oldUnread != newUnread ? oldUnread : current.time > msg.time) return;
        }
    }
    auto preview = msg;
    preview.text = text::sanitizeUntrusted(msg.text, 96);
    conv.messages.assign(1, std::move(preview));
}
}

void FirmwareBackend::loadPhoneHistory() {
    if (!model_ || !model_->features.cellular) return;
    retrySmsHistory();
    auto readCall = [&](const JsonDocument& doc) {
        model::CallLogEntry call;
        call.number = text::sanitizeUntrusted(doc["number"] | "", 64);
        call.time = doc["t"] | int64_t(0);
        call.duration_s = doc["duration"] | uint32_t(0);
        unsigned dir = doc["dir"] | 0u;
        if (dir > unsigned(model::CallDir::Missed)) return;
        call.dir = model::CallDir(dir);
        call.seen = true;
        for (const auto& c : model_->contacts) if (!c.phone.empty() && c.phone == call.number) call.name = c.name;
        model_->call_log.insert(model_->call_log.begin(), std::move(call));
        if (model_->call_log.size() > kPhoneRecords) model_->call_log.pop_back();
    };
    readPhoneTail(kCallLog,readCall);
    phonejournal::read(phonejournal::Kind::Calls,readCall);
}

void FirmwareBackend::retrySmsHistory() {
    if (!model_ || model_->status.sms_indexing) return;
    sms_scan_ = {};
    sms_source_ = 0;
    sms_dirty_ = true;
    model_->status.sms_indexing = true;
    model_->status.sms_index_partial = false;
}

bool FirmwareBackend::smsUnreadTarget(uint32_t conv, uint32_t id, int64_t time) const {
    const auto* row = sms_index_.byId(id);
    return row && row->conv == conv && row->time == time && row->unread();
}

void FirmwareBackend::indexSms(const JsonDocument& doc, SmsLocator loc, bool outgoing) {
    const uint64_t key = outgoing ? 0 : smsKey(doc);
    if (!key && sms_index_.atLocation(loc, outgoing)) return;
    if (key) {
        if (auto* stored = sms_index_.byKey(key)) {
            // A retry can supply the durable copy of a message still on the SIM.
            // Never promote historical records of unknown age to unread.
            if (!stored->location.valid()) {
                const bool unread = (loc.flags & 1) && !phonejournal::isRead(key);
                stored->location = loc;
                if (unread) stored->location.flags |= SmsIndex::Unread;
                else if (auto* conv = find(stored->conv); conv && conv->unread) --conv->unread;
                const auto id = stored->id;
                if (auto* conv = find(stored->conv)) {
                    for (auto& msg : conv->messages) if (msg.id == id) {
                        msg = smsFromDocument(doc, false, id, unread);
                        msg.time = stored->time;
                    }
                }
                sms_volatile_.erase(std::remove_if(sms_volatile_.begin(), sms_volatile_.end(),
                    [id](const model::Message& msg) { return msg.id == id; }), sms_volatile_.end());
            } else if (stored->unread() && phonejournal::isRead(key)) {
                // A receipt on a temporarily absent volume can become visible on retry.
                stored->location.flags &= ~SmsIndex::Unread;
                if (auto* conv = find(stored->conv)) {
                    if (conv->unread) --conv->unread;
                    for (auto& msg : conv->messages) if (msg.id == stored->id) msg.direct_read = true;
                }
            }
            return;
        }
    }
    const auto address = text::sanitizeUntrusted(doc[outgoing ? "to" : "from"] | "", 64);
    if (address.empty() && !doc["text"].is<const char*>()) return;
    auto& conv = smsConversation(address.empty() ? "(unknown)" : address, !outgoing && (doc["alnum"] | false));
    const bool unread = key && (loc.flags & 1) && !phonejournal::isRead(key);
    const auto id = 0x80000000u | next_msg_id_++;
    const int64_t time = doc["t"] | int64_t(0);
    if (!sms_index_.insert({key, time, conv.id, id, loc}, outgoing, unread)) {
        model_->status.sms_index_partial = true;
        return;
    }
    if (unread && conv.unread < UINT16_MAX) ++conv.unread;
    if (sms_view_.conv != conv.id || sms_view_.pending)
        smsPreview(conv, smsFromDocument(doc, outgoing, id, unread));
}

bool FirmwareBackend::readSms(const SmsIndex::Record& row, model::Message& msg) {
    const auto loc = row.source();
    if (!loc.valid()) {
        for (const auto& live : sms_volatile_) if (live.id == row.id) { msg = live; return true; }
        return false;
    }
    JsonDocument doc;
    const auto kind = row.outgoing() ? phonejournal::Kind::Outbox : phonejournal::Kind::Inbox;
    if (!(loc.source >= SmsIndex::LegacyInbox ? readLegacySms(loc, doc) : phonejournal::readAt(kind, loc, doc)))
        return false;
    if (row.key && smsKey(doc) != row.key) return false;
    const auto* conv = find(row.conv);
    auto address = text::sanitizeUntrusted(doc[row.outgoing() ? "to" : "from"] | "", 64);
    if (address.empty()) address = "(unknown)";
    const auto normalized = (doc["alnum"] | false) ? std::string{} : text::mobileNumber(address, true);
    if (!conv || conv->address != (normalized.empty() ? address : normalized)) return false;
    const int64_t when = doc["t"] | int64_t(0);
    if (when && row.time != when) return false;
    msg = smsFromDocument(doc, row.outgoing(), row.id, row.unread());
    msg.time = row.time;
    return true;
}

void FirmwareBackend::queueSmsPage(model::Conversation& conv, SmsIndex::Position position, uint32_t anchor) {
    sms_view_ = {};
    sms_view_.conv = conv.id;
    sms_view_.position = position;
    sms_view_.anchor = anchor;
    sms_view_.pending = true;
    conv.history_loading = true;
    conv.history_failed = false;
}

bool FirmwareBackend::smsHistory(model::Conversation& conv, HistoryAction action, uint32_t target) {
    using Position = SmsIndex::Position;
    if (action == HistoryAction::Close) {
        if (sms_view_.conv != conv.id) return false;
        sms_view_ = {};
        conv.history_older = conv.history_newer = conv.history_loading = conv.history_failed = false;
        const auto* row = sms_index_.preview(conv.id);
        model::Message preview;
        if (row) {
            for (const auto& msg : conv.messages) if (msg.id == row->id) { preview = msg; break; }
            if (!preview.id && !readSms(*row, preview)) {
                preview.id = row->id;
                preview.time = row->time;
                preview.outgoing = row->outgoing();
                preview.direct_read = !row->unread();
                preview.text = TR("Message unavailable");
            }
        }
        std::vector<model::Message>().swap(conv.messages);
        if (row) smsPreview(conv, preview);
        return true;
    }
    if (action == HistoryAction::Open) {
        if (sms_view_.conv == conv.id && (!target || target == sms_view_.anchor)) return true;
        if (auto* old = find(sms_view_.conv); old && old != &conv) smsHistory(*old, HistoryAction::Close, 0);
        queueSmsPage(conv, Position::Open, target);
        return true;
    }
    if (sms_view_.conv != conv.id || sms_view_.pending) return false;
    if (action == HistoryAction::Retry && (conv.history_failed ||
        std::any_of(conv.messages.begin(), conv.messages.end(), [](const auto& msg) { return msg.sms_unavailable; }))) {
        queueSmsPage(conv, sms_view_.position, sms_view_.anchor);
        return true;
    }
    if (conv.messages.empty()) return false;
    if (action == HistoryAction::Older && conv.history_older)
        queueSmsPage(conv, Position::Older, conv.messages.front().id);
    else if (action == HistoryAction::Newer && conv.history_newer)
        queueSmsPage(conv, Position::Newer, conv.messages.back().id);
    else if (action == HistoryAction::Latest) queueSmsPage(conv, Position::Latest);
    else return false;
    return true;
}

void FirmwareBackend::pollSmsHistory(std::vector<ui::Change>& out) {
    auto& status = model_->status;
    if (sms_sd_ != status.storage_ok && !status.sms_indexing) {
        sms_sd_ = status.storage_ok;
        if (sms_sd_) retrySmsHistory();
    }
    if (sms_dirty_) {
        sms_dirty_ = false;
        emitChange(out, ui::Change::Conversations);
    }
    if (status.sms_indexing) {
        // Legacy copies predate persistent unread markers. Index them first so
        // a repeated SIM download cannot make old messages appear new.
        const bool outgoing = sms_source_ >= 2;
        auto visit = [this, outgoing](const JsonDocument& doc, SmsLocator loc) { indexSms(doc, loc, outgoing); };
        const auto kind = outgoing ? phonejournal::Kind::Outbox : phonejournal::Kind::Inbox;
        const bool done = (sms_source_ & 1) ? phonejournal::scanStep(kind, sms_scan_, visit)
                                           : scanLegacySms(outgoing, sms_scan_, visit);
        if (done) {
            status.sms_index_partial |= sms_scan_.failed;
            sms_scan_ = {};
            status.sms_indexing = ++sms_source_ < 4;
            if (!status.sms_indexing) sms_sd_ = status.storage_ok;
            emitChange(out, ui::Change::Conversations);
        }
        return;
    }
    if (!sms_arrivals_.empty()) {
        // A replay can precede the scan of the original journal. Resolve it
        // against the final index after both inbox sources have been visited.
        const auto key = sms_arrivals_.back();
        sms_arrivals_.pop_back();
        SmsLocator loc;
        if (phonejournal::lookup(phonejournal::Kind::Inbox, key, loc)) {
            const auto* known = sms_index_.byKey(key);
            if (!known || !known->location.valid()) {
                JsonDocument doc;
                if (phonejournal::readAt(phonejournal::Kind::Inbox, loc, doc) && smsKey(doc) == key)
                    indexSms(doc, loc, false);
                else status.sms_index_partial = true;
                emitChange(out, ui::Change::Conversations);
            }
            if (const auto* row = sms_index_.byKey(key); row && row->unread() && (loc.flags & 2))
                emitChange(out, ui::Change::Message, row->conv, row->id, model_->settings.voiceOn());
        }
    }
    if (!sms_view_.pending || !sms_arrivals_.empty()) return;
    auto* conv = find(sms_view_.conv);
    if (!conv) { sms_view_ = {}; return; }
    auto& view = sms_view_;
    if (!view.page.count) {
        view.page = sms_index_.page(conv->id, view.position, view.anchor);
        view.rows.reserve(view.page.count);
    }
    // Never hold the display bus while decoding a whole conversation.
    if (view.rows.size() < view.page.count) {
        const auto* row = sms_index_.byId(view.page.ids[view.rows.size()]);
        model::Message msg;
        if (!row || row->conv != conv->id) {
            view.pending = false;
            conv->history_failed = true;
            conv->history_loading = false;
            emitChange(out, ui::Change::Message, conv->id, 0, false);
            return;
        }
        if (!readSms(*row, msg)) {
            // Removing a card must not hide another, still readable record
            // on this page or turn an I/O failure into a read receipt.
            msg.id = row->id;
            msg.time = row->time;
            msg.via = model::Via::Cellular;
            msg.outgoing = row->outgoing();
            msg.direct_read = !row->unread();
            msg.sms_unavailable = true;
            msg.text = TR("Message unavailable");
            status.sms_index_partial = true;
        }
        view.rows.push_back(std::move(msg));
        if (view.rows.size() < view.page.count) return;
    }
    conv->messages = std::move(view.rows);
    conv->history_older = view.page.older;
    conv->history_newer = view.page.newer;
    conv->history_loading = view.pending = false;
    emitChange(out, ui::Change::Message, conv->id, 0, false);
}

void FirmwareBackend::trackSms(model::Conversation& conv, model::Message msg, SmsLocator loc) {
    const bool unread = !msg.outgoing && !msg.direct_read;
    if (!sms_index_.insert({msg.sms_key, msg.time, conv.id, msg.id, loc}, msg.outgoing, unread)) {
        model_->status.sms_index_partial = true;
        ui::shell::toast(TR("Some SMS could not be loaded."), TR("Try again"));
    }
    if (!loc.valid()) sms_volatile_.push_back(msg);
    if (unread && conv.unread < UINT16_MAX) ++conv.unread;
    if (sms_view_.conv != conv.id) smsPreview(conv, msg);
    else if (msg.outgoing) queueSmsPage(conv, SmsIndex::Position::Latest);
    else if (!conv.history_newer && !sms_view_.pending && conv.unread <= 1)
        queueSmsPage(conv, SmsIndex::Position::Open, msg.id);
    else {
        // Preserve the reader's page and expose a route to new arrivals.
        if (!conv.messages.empty() && msg.time < conv.messages.front().time)
            conv.history_older = sms_view_.page.older = true;
        else if (!conv.messages.empty() && !sms_view_.pending && msg.time < conv.messages.back().time)
            queueSmsPage(conv, SmsIndex::Position::Anchor, conv.messages.front().id);
        else
            conv.history_newer = sms_view_.page.newer = true;
    }
}

void FirmwareBackend::receiveSms(const modem::ModemEvent& e, std::vector<ui::Change>& out) {
    const auto key = e.sms_dedup_key;
    SmsLocator loc;
    if (e.sms_durable && key && phonejournal::lookup(phonejournal::Kind::Inbox, key, loc) &&
        model_->status.sms_indexing) {
        if (const auto* row = sms_index_.byKey(key); row && row->location.valid() && !(loc.flags & 2)) return;
        if (std::find(sms_arrivals_.begin(), sms_arrivals_.end(), key) == sms_arrivals_.end())
            sms_arrivals_.push_back(key);
        return;
    }
    if (auto* row = sms_index_.byKey(key)) {
        if (!loc.valid() || row->location.valid()) return;
        row->location = loc;
        if (auto* conv = find(row->conv)) {
            if ((loc.flags & 1) && !phonejournal::isRead(key)) row->location.flags |= SmsIndex::Unread;
            else if (conv->unread) --conv->unread;
            model::Message updated;
            if (readSms(*row, updated)) {
                for (auto& msg : conv->messages) if (msg.id == row->id) msg = updated;
                emitChange(out, ui::Change::Message, conv->id, row->id, false);
            }
        }
        const auto id = row->id;
        sms_volatile_.erase(std::remove_if(sms_volatile_.begin(), sms_volatile_.end(),
            [id](const model::Message& m) { return m.id == id; }), sms_volatile_.end());
        return;
    }
    auto& conv = smsConversation(e.number.empty() ? "(unknown)" : e.number, e.sender_alnum);
    model::Message msg;
    msg.id = 0x80000000u | next_msg_id_++;
    msg.text = e.text.empty() ? std::string("(message could not be decoded)") : e.text;
    if (e.flag) msg.text += " [incomplete]";
    msg.sms_key = key;
    msg.sms_durable = loc.valid();
    if (!msg.sms_durable) msg.text += " [on SIM; not saved]";
    msg.direct_read = loc.valid() && (!(loc.flags & 1) || phonejournal::isRead(key));
    msg.time = e.utc ? e.utc : now();
    msg.via = model::Via::Cellular;
    const uint32_t id = msg.id;
    const bool alert = !msg.direct_read && (!loc.valid() || (loc.flags & 2)) && model_->settings.voiceOn();
    trackSms(conv, std::move(msg), loc);
    emitChange(out, ui::Change::Conversations);
    emitChange(out, ui::Change::Message, conv.id, id, alert);
}

void FirmwareBackend::persistSms(model::Conversation& conv, model::Message& msg) {
    JsonDocument doc; doc["to"] = conv.address; doc["text"] = msg.text; doc["t"] = msg.time;
    doc["sent"] = msg.state == model::Delivery::Sent;
    if (msg.sms_uncertain) doc["uncertain"] = true;
    if (!msg.sms_error.empty()) doc["reason"] = msg.sms_error;
    SmsLocator loc;
    if (!phonejournal::append(phonejournal::Kind::Outbox, doc, nullptr, nullptr, &loc)) {
        ui::shell::toast(TR("SMS history not saved"), TR("Private journal unavailable; check storage."));
        return;
    }
    if (auto* row = sms_index_.byId(msg.id)) {
        row->location = loc;
        row->location.flags |= SmsIndex::Outgoing;
    }
}
void FirmwareBackend::persistCall(const model::CallLogEntry& entry) {
    JsonDocument doc; doc["number"] = entry.number; doc["t"] = entry.time;
    doc["duration"] = entry.duration_s; doc["dir"] = uint8_t(entry.dir);
    if (!phonejournal::append(phonejournal::Kind::Calls,doc)) ui::shell::toast(TR("Call history not saved"), TR("Private journal unavailable; check storage."));
}

void FirmwareBackend::loadPhoneContacts() {
    Preferences p;
    if (!p.begin("jacce_phone", true)) return;
    String record = p.getString("contacts", "[]"); p.end();
    if (record.length() > 16384) return;
    JsonDocument doc;
    if (handheld::readMemoryJson(doc, record)) return;
    for (JsonObjectConst row : doc.as<JsonArrayConst>()) {
        if (model_->contacts.size() >= 64) break;
        model::Contact c;
        // Both contact editors allow 40 UTF-8 characters, up to 160 bytes.
        c.name = text::sanitizeUntrusted(row["name"] | "", 40 * 4);
        c.phone = text::mobileNumber(row["phone"] | "", false);
        c.lxmf = row["lxmf"] | "";
        if (c.lxmf.size() != 32 || c.lxmf.find_first_not_of("0123456789abcdef") != std::string::npos) c.lxmf.clear();
        if (c.name.empty() || (c.phone.empty() && c.lxmf.empty())) continue;
        c.id = backupstate::contactId(row,model_->contacts.size()+1);
        if (!c.id || model_->contact(c.id)) continue;
        next_contact_id_=std::max(next_contact_id_,c.id+1);
        model_->contacts.push_back(std::move(c));
    }
}

model::Conversation& FirmwareBackend::smsConversation(const std::string& number, bool sender_id) {
    const auto normalized = sender_id ? std::string{} : text::mobileNumber(number, true);
    const auto& address = normalized.empty() ? number : normalized;
    sender_id = normalized.empty();
    for (auto& c : model_->conversations)
        if (c.kind == model::Kind::Sms && c.address == address && c.sms_sender_id == sender_id) return c;
    model::Conversation c;
    c.id = next_conv_id_++;
    c.kind = model::Kind::Sms;
    c.sms_sender_id = sender_id;
    c.address = address;
    c.title = address;
    for (const auto& k : model_->contacts)
        if (!sender_id && !k.phone.empty() && k.phone == address) c.title = k.name;
    model_->conversations.push_back(std::move(c));
    return model_->conversations.back();
}

namespace {
void wipeTool(std::string& value) {
    if (!value.empty()) mbedtls_platform_zeroize(value.data(),value.size());
    value.clear();
}

void clearSelection(model::Status& st) {
    st.operator_known=st.operator_manual=false;
    st.operator_plmn.clear();
    st.operator_act=st.radio_selection=-1;
}

void observedOperator(model::Status& st,int mode,const std::string& plmn,int act) {
    if (mode!=0 && mode!=1 && mode!=4) return; // Temporary detachment carries no selection.
    st.operator_known=true;
    st.operator_manual=mode!=0;
    if (!st.operator_manual) st.operator_plmn.clear();
    else if (modem::simDigits(plmn,5,6)) st.operator_plmn=plmn;
    st.operator_act=act==0 || act==3 || act==7 ? act : -1;
}
}

void FirmwareBackend::pollPhone(model::Model& m, std::vector<ui::Change>& out) {
    std::vector<modem::ModemEvent> evs;
    phone::drain(evs);
    uint8_t restoreVolume = CallVolume::unset;
    using T = modem::ModemEvent::Type;
    for (auto& e : evs) {
        switch (e.type) {
            case T::State:
                if(field::run.running() && e.state==modem::ModemState::Error){
                    auto& code=field::run.trial ? field::trialError : field::startupError;
                    if(!code)code=unsigned(e.error);
                }
                ui::cellular::state(m.status, e);
                if (e.state==modem::ModemState::Off || e.state==modem::ModemState::NoSim ||
                    e.state==modem::ModemState::Error || (e.state==modem::ModemState::Booting && !e.flag)) {
                    clearSelection(m.status);
                    // A recovery request spans a boot. Its terminal result
                    // comes from the modem, including SIM loss or shutdown.
                    if (m.status.tool_busy && active_tool_!=modem::SimAction::RecoverNetwork)
                        finishTool(m.status,false,"LOCAL / modem unavailable");
                }
                if (e.state == modem::ModemState::Booting) data_.afterTelephony();
                emitChange(out, ui::Change::Status);
                break;
            case T::Diagnostics:
                ui::cellular::diagnostics(m.status, e);
                if(e.id==14 && field::run.isolate())field::run.fresh=true;
                if (e.id==4) {
                    m.status.radio_selection=-1;
                    m.status.radio_selection=ui::cellular::technology(m.status);
                }
                emitChange(out, e.id == 14 || e.id == 18 ? ui::Change::CellSignal : ui::Change::Status);
                break;
            case T::ModemInfo:
                // The expected board profile and the actual modem model
                // are independent. Never show a free-form identity string.
                m.status.modem_model = e.text.find("A7682E") != std::string::npos ? "A7682E" :
                                       e.text.find("A7670G") != std::string::npos ? "A7670G" : "?";
                emitChange(out, ui::Change::Status);
                break;
            case T::VoiceService:
                m.status.ims_switch = e.value;
                m.status.ims_registered = e.value2;
                m.status.ims_voice = e.id ? int(((e.id - 1) & 1) != 0) : -1;
                m.status.ims_sms = e.id ? int(((e.id - 1) & 4) != 0) : -1;
                if (!e.text.empty()) m.status.baseband = text::sanitizeUntrusted(e.text, 80);
                emitChange(out, ui::Change::Status);
                break;
            case T::SimService:
                if(e.id==11 && field::run.isolate() && !tool_posted_)
                    field::run.ack=e.flag?e.value:-1;
                if (e.id>=11 && e.id<=14) {
                    if (tool_posted_ && e.id==phone::toolId(active_tool_)) {
                        if (e.flag && e.id==11) m.status.radio_selection=e.value;
                        if (e.flag && e.id==13) observedOperator(m.status,e.value,e.text,e.value2);
                        if (e.flag && (e.id==11 || e.id==13)) e.text.clear();
                        finishTool(m.status,e.flag,std::move(e.text));
                        if (e.id==12) m.status.scan_rejoin_failed=m.status.tool_ok && e.value==1;
                    } else if (e.id==14) wipeTool(e.text);
                }
                else if(e.id==0){m.status.sim_busy=false;m.status.sim_pin_left=e.flag?e.value:-1;m.status.sim_puk_left=e.flag?e.value2:-1;m.status.sim_result=e.flag?1:3;}
                else if(e.id==1){m.status.sim_provider=e.text;}
                else if(e.id==2){
                    // OK from CPIN only acknowledges the request. Wait for the
                    // following SIM state instead of claiming the card is ready.
                    m.status.sim_busy=e.flag && m.status.sim_lock!=0;
                    m.status.sim_result=e.flag?0:2;
                    m.status.sim_pin_left=m.status.sim_puk_left=-1;
                }
                else if(e.id==3){if(!e.flag){m.status.ussd_busy=false;m.status.ussd_mode=4;m.status.ussd_text.clear();}}
                else if(e.id==4){m.status.ussd_busy=false;m.status.ussd_mode=e.value;m.status.ussd_text=e.text;}
                else if(e.id==5){m.status.ussd_busy=false;m.status.ussd_mode=e.flag?2:4;}
                else if(e.id==6){m.status.smsc=e.value;}
                else if(e.id==7){
                    m.status.sim_pin_left=e.flag?e.value:-1;
                    m.status.sim_puk_left=e.flag?e.value2:-1;
                }
                else if (e.id == 9) {
                    m.status.sim_busy = false;
                    m.status.ims_request = e.flag ? model::Status::ImsRequest::Confirmed : model::Status::ImsRequest::Unconfirmed;
                }
                else if (e.id == 10) {
                    if (m.status.apn_request == model::Status::ApnRequest::Requested) m.status.sim_busy = false;
                    const bool confirmed = e.value == 1;
                    if (confirmed) data_.afterTelephony();
                    m.status.apn_request = confirmed ? model::Status::ApnRequest::Confirmed : model::Status::ApnRequest::Failed;
                    m.status.apn_error = confirmed ? std::string{} : text::modemDetail(e.text);
                }
                else if (e.id == 8) {
                    m.status.sim_busy = false;
                    m.status.auto_network = e.flag ? model::Status::AutoNetwork::Accepted : model::Status::AutoNetwork::Failed;
                    if (e.flag) m.status.radio_mode.clear(); // Wait for the modem's readback.
                    else m.status.auto_network_error = text::modemDetail(e.text);
                }
                emitChange(out, ui::Change::Status);break;
            case T::Operator:
                m.status.operator_name = e.text;
                observedOperator(m.status,e.value2,e.number,e.value);
                emitChange(out, ui::Change::Status);
                break;
            case T::Registration:
                ui::cellular::registration(m.status, e);
                emitChange(out, ui::Change::Status);
                break;
            case T::Signal:
                m.status.signal_bars = ui::cellular::bars(e.value);
                m.status.csq = e.value >= 0 && e.value <= 31 ? e.value : -1;
                emitChange(out, ui::Change::CellSignal);
                break;
            case T::NetworkTime:
                if (e.utc > 0) {
                    clock_offset_s_ = e.utc - esp_timer_get_time() / 1000000;
                    clock_set_ = true;
                    if(handheld::ClockConfidence::canSeedApproximate() && e.utc>=1700000000 && e.utc<=2145916799){timeval tv{};tv.tv_sec=static_cast<time_t>(e.utc);settimeofday(&tv,nullptr);}
                }
                break;
            case T::SmsStoreFailed:

                break;
            case T::SmsReceived:
                if (m.features.cellular) receiveSms(e, out);
                break;
            case T::SmsSent:
            case T::SmsSendFailed:
                if (e.type == T::SmsSendFailed) {
                    m.status.sms_error = ui::cellular::smsFailure(e);
                    m.status.last_error = m.status.sms_error;
                    emitChange(out, ui::Change::Status);
                }
                if(fall_sms_client_&&e.id==fall_sms_client_){
                    fall_sms_client_=0;
                    m.motion.result=e.type==T::SmsSent?"SOS SMS sent to network":"SOS SMS failed";
                    emitChange(out, ui::Change::Motion);
                }
                for (size_t i = 0; i < pending_sms_.size(); ++i) {
                    if (pending_sms_[i].client_id != e.id) continue;
                    if (auto* c = find(pending_sms_[i].conv)) {
                        auto live = std::find_if(sms_volatile_.begin(), sms_volatile_.end(),
                            [id = pending_sms_[i].msg](const model::Message& msg) { return msg.id == id; });
                        if (live != sms_volatile_.end()) {
                            live->state = e.type == T::SmsSent ? model::Delivery::Sent : model::Delivery::Failed;
                            live->sms_uncertain = e.type == T::SmsSendFailed && e.flag;
                            if (e.type == T::SmsSendFailed) live->sms_error = m.status.sms_error;
                            persistSms(*c, *live);
                            for (auto& msg : c->messages) if (msg.id == live->id) msg = *live;
                            for (auto& msg : sms_view_.rows) if (msg.id == live->id) msg = *live;
                            emitChange(out, ui::Change::Message, c->id, live->id, false);
                            const auto* row = sms_index_.byId(live->id);
                            if (row && row->location.valid()) sms_volatile_.erase(live);
                        }
                    }
                    pending_sms_.erase(pending_sms_.begin() + i);
                    break;
                }
                break;
            case T::Call: {
                if (e.call_phase == modem::CallPhase::Ended) call_volume_.endCall();
                if (e.call_phase != modem::CallPhase::Active) restoreVolume = CallVolume::unset;
                if (!m.features.cellular && e.call_phase == modem::CallPhase::Incoming &&
                    !emergency_window_) {
                    phone::hangUp();
                    rejecting_ = true;
                    break;
                }
                if (rejecting_) {
                    if (e.call_phase == modem::CallPhase::Ended) rejecting_ = false;
                    break;
                }
                // Data-only is a local service choice. Never reject a network call
                // or deregister IMS just to mute alerts. Keep emergency callbacks.
                auto& call = m.call;
                if (e.call_phase == modem::CallPhase::Incoming && !m.settings.voiceOn() &&
                    !emergency_window_ && !emergency_pending_ && !emergency_queued_ &&
                    call.state == model::CallState::Idle && !call.preparing) {
                    if (!quiet_incoming_) ++m.status.incoming_calls;
                    quiet_incoming_ = true;
                    quiet_number_ = e.number;
                    break;
                }
                if (quiet_incoming_) {
                    quiet_incoming_ = false;
                    if (e.call_phase == modem::CallPhase::Ended) {
                        data_.afterTelephony();
                        model::CallLogEntry entry;
                        entry.number = quiet_number_;
                        entry.time = now();
                        entry.dir = model::CallDir::Missed;
                        entry.seen = false;
                        for (const auto& k : m.contacts)
                            if (!k.phone.empty() && k.phone == entry.number) entry.name = k.name;
                        quiet_number_.clear();
                        persistCall(entry);
                        m.call_log.insert(m.call_log.begin(), entry);
                        if (m.call_log.size() > kPhoneRecords) m.call_log.pop_back();
                        emitChange(out, ui::Change::CallLog);
                        break;
                    }
                    quiet_number_.clear();
                }
                if (e.call_phase == modem::CallPhase::Dialing ||
                    (e.call_phase == modem::CallPhase::Incoming && !call_incoming_)) {
                    m.status.call_volte = -1;
                    m.status.last_call_csfb = false;
                }
                if (e.call_phase == modem::CallPhase::Dialing && e.number == emergency_number_ && emergency_queued_) {
                    emergency_queued_ = false;
                    emergency_window_ = true;
                    emergency_at_ = millis();
                }
                if (e.call_phase == modem::CallPhase::Incoming && emergency_pending_) {
                    emergency_pending_ = false;
                    call = model::Call{};
                    ui::shell::toast(TR("Emergency request interrupted"), TR("Use another working phone if available."));
                }
                call.preparing = false;
                if (e.call_phase == modem::CallPhase::Incoming || !e.number.empty()) {
                    // A subsequent CLCC/CLIP can withdraw an earlier identity.
                    call.number = e.number;
                    call.name.clear();
                    for (const auto& k : m.contacts)
                        if (!k.phone.empty() && k.phone == e.number) call.name = k.name;
                }
                call_held_=e.call_phase==modem::CallPhase::Held;
                if(call_note_&&e.call_phase!=modem::CallPhase::Active){
                    utilityStop(2);call_note_=false;
                }
                switch (e.call_phase) {
                    case modem::CallPhase::Incoming:
                        if (!call_incoming_) ++m.status.incoming_calls;
                        call.state = model::CallState::Incoming;
                        call_incoming_ = true;
                        break;
                    case modem::CallPhase::Dialing: call.state = model::CallState::Dialing; break;
                    case modem::CallPhase::Alerting: call.state = model::CallState::Alerting; break;
                    case modem::CallPhase::Active:
                    case modem::CallPhase::Held:
                        if (call.state != model::CallState::Active) call.started = now();
                        call.state = model::CallState::Active;
                        break;
                    case modem::CallPhase::Ended: {
                        data_.afterTelephony();
                        model::CallLogEntry entry;
                        entry.number = call.number;
                        entry.name = call.name;
                        entry.time = call.started ? call.started : now();
                        entry.duration_s = uint32_t(e.value);
                        entry.dir = e.end_reason == modem::CallEndReason::Missed ? model::CallDir::Missed
                                    : call_incoming_                                  ? model::CallDir::Incoming
                                                                                      : model::CallDir::Outgoing;
                        entry.seen = entry.dir != model::CallDir::Missed;
                        call_incoming_ = false;
                        if (!entry.number.empty() || call.state != model::CallState::Idle) {
                            persistCall(entry);
                            m.call_log.insert(m.call_log.begin(), entry);
                            if (m.call_log.size() > kPhoneRecords) m.call_log.pop_back();
                        }
                        if (emergency_window_) emergency_at_ = millis();
                        if (e.end_reason == modem::CallEndReason::Failed || e.end_reason == modem::CallEndReason::Busy ||
                            e.end_reason == modem::CallEndReason::NoAnswer) {
                            const bool emergency = modem::emergency::known(call.number);
                            ui::shell::defer([emergency, reason = e.end_reason, stage = m.status.call_stage] {
                                ui::shell::toast(TR("Call not connected"),
                                    emergency ? TR("Use another working phone if available.") :
                                    reason == modem::CallEndReason::Busy ? TR("Line busy") :
                                    reason == modem::CallEndReason::NoAnswer ? TR("No answer") :
                                    stage.empty() ? TR("SIM > Modem diagnostics") : stage);
                            });
                        }
                        emergency_pending_ = emergency_queued_ = false;
                        call = model::Call{};
                        emitChange(out, ui::Change::CallLog);
                        break;
                    }
                }
                emitChange(out, ui::Change::Call);
                break;
            }
            case T::CellBroadcast:
                if (e.cb_public_warning) {
                    model::PublicWarning w;
                    w.id = 0x80000000u | next_msg_id_++;
                    w.message_id = e.cb_message_id;
                    w.text = e.text;
                    w.time = now();
                    m.warnings.insert(m.warnings.begin(), std::move(w));
                    if (m.warnings.size() > 32) m.warnings.pop_back();
                    emitChange(out, ui::Change::Warning);
                }
                break;
            case T::SimChecked:
                if (e.sim_changed) {
                    clearSelection(m.status);
                    if (m.status.tool_busy && active_tool_!=modem::SimAction::RecoverNetwork)
                        finishTool(m.status,false,"LOCAL / SIM changed");
                }
                if (e.sim_changed) Serial.println("[modem] SIM changed since last boot");
                break;
            case T::Warning:
                if (e.warning == modem::Warning::CallError) {
                    if (m.call.state == model::CallState::Incoming && e.text.empty())
                        ui::shell::toast(TR("Cannot answer"), TR("Modem queue busy. Try again."));
                    if (e.text.empty()) {
                        m.status.call_error = e.value >= 0 ? "CME " + std::to_string(e.value) :
                            m.status.call_stage.empty() ? TR("Call not connected") : m.status.call_stage;
                    } else {
                        const auto detail = text::modemDetail(e.text);
                        if (!detail.empty() && m.status.call_error.size() < 96) {
                            if (!m.status.call_error.empty()) m.status.call_error += " · ";
                            m.status.call_error += "CEER " + detail;
                        }
                    }
                    m.status.last_error = m.status.call_error;
                    emitChange(out, ui::Change::Status);
                } else if (e.warning == modem::Warning::VolumeReadUnavailable) {
                    if (normalCallVolume())
                        restoreVolume = call_volume_.unreported(m.call.state == model::CallState::Active);
                } else if (e.warning == modem::Warning::MuteApplied || e.warning == modem::Warning::VolumeApplied) {
                    if (m.call.state == model::CallState::Idle) break;
                    if (e.warning == modem::Warning::MuteApplied) m.call.muted = e.value != 0;
                    else if (e.value >= 0 && e.value <= 5) {
                        m.call.volume = uint8_t(e.value);
                        if (normalCallVolume()) {
                            restoreVolume = call_volume_.reported(m.call.volume, m.call.state == model::CallState::Active);
                            if (call_volume_.dirty() && !syncCallVolume())
                                Serial.println("[phone] call volume save pending");
                        }
                    }
                    emitChange(out, ui::Change::Call);
                } else if (e.warning == modem::Warning::HangupFailed || e.warning == modem::Warning::MuteFailed ||
                           e.warning == modem::Warning::DtmfFailed || e.warning == modem::Warning::VolumeUnsupported) {
                    if (e.warning == modem::Warning::VolumeUnsupported) call_volume_.rejected(e.value);
                    if (m.call.state == model::CallState::Idle) break;
                    ui::shell::toast(e.warning == modem::Warning::HangupFailed ? TR("Cannot hang up") :
                        e.warning == modem::Warning::MuteFailed ? TR("Microphone unchanged") :
                        e.warning == modem::Warning::DtmfFailed ? TR("Tone not sent") :
                        TR("Volume unchanged"), TR("Check the call."));
                } else if (e.warning == modem::Warning::DialRefused) {
                    if (emergency_queued_ || emergency_pending_) {
                        emergency_pending_ = emergency_queued_ = false;
                        if(m.call.preparing || (m.call.state==model::CallState::Dialing && m.call.number==emergency_number_)) {
                            m.call = model::Call{};
                            emitChange(out, ui::Change::Call);
                        }
                    }
                    m.status.call_error = e.text.empty() ? TR("Modem not ready or busy.") : text::modemDetail(e.text);
                    m.status.last_error = m.status.call_error;
                    emitChange(out, ui::Change::Status);
                    ui::shell::defer([emergency = e.value != 0, reason = m.status.call_error] {
                        ui::shell::toast(emergency ? TR("Call not dialled") : TR("Cannot call"),
                            emergency ? TR("Modem unavailable. Retry or use another phone.") : reason);
                    });
                }
                break;
            default: break;
        }
    }
    // Drain the whole batch first. The same batch may already end or hold
    // the call for which we read the current level.
    if (restoreVolume != CallVolume::unset && normalCallVolume() && m.call.state == model::CallState::Active)
        phone::setVolume(restoreVolume);
}

void FirmwareBackend::load(model::Model& m) {
    model_ = &m;
    m.features.cellular = JACCE_CELLULAR;
    m.features.emergency_call = JACCE_EMERGENCY_CALL;
    m.features.lora_rx_only = true;
    m.status.storage_ok = false;
    m.status.lora_ok = false;
    m.status.modem = model::ModemState::Off;
    m.status.battery_pct = -1;

    char summary[64];
    snprintf(summary, sizeof summary, "%.3f MHz, BW %lu kHz, SF %d, CR 4/%d", LORA_DEFAULT_FREQ / 1e6,
             (unsigned long)(LORA_DEFAULT_BW / 1000), LORA_DEFAULT_SF, LORA_DEFAULT_CR);
    m.mesh.lora_summary = summary;
    if (mesh::running()) mesh::client().watchConversations();
    loadSettings(m);
    jacceVibrationEnabled(m.settings.vibration_on);
    powerlog::enable(m.settings.power_log);
    {Preferences p;if(p.begin("jacce_traffic",true)){utility::DataUsage saved;if(p.getBytesLength("usage")==sizeof(saved)&&p.getBytes("usage",&saved,sizeof saved)==sizeof(saved)&&saved.valid())usage_=saved;}}

    loadNotifications();
    if (m.settings.custom_wallpaper) importLockWallpaper();
    loadPasscode();

    previewAfterUnlock_=m.settings.lock_preview;
    m.settings.lock_preview = model::LockPreview::Hidden;
    loadPhoneContacts();
    loadPhoneHistory();
    rrc_.begin();
    restoreCheckpoint();

    Serial.printf("[ui] backend: mesh %s, phone %s, cellular %s, 112 %s\n",
                  mesh::running() ? "on" : "OFF", phone::running() ? "on" : "OFF", JACCE_CELLULAR ? "on" : "off",
                  JACCE_EMERGENCY_CALL ? "on" : "off");
}

void FirmwareBackend::pollBattery(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out) {

    using model::GaugeView;
    static hal::FuelGauge gauge;
    static bool queried = false;
    const auto view = ui::shell::gaugeView();
    auto& standby = power::standbyMeter;
    if (m.status.locked_minutes && !standby.freshRate(standby.signature & 3u, now_ms))
        m.status.locked_minutes = 0;
    if (now_ms - battery_at_ < (battery_read_ ? 10000u : 2000u) && battery_at_) {
        // Entering Energy between regular samples must not cost a full
        // gauge read. Cache even a failed optional query until the next sample.
        auto& st = m.status;
        if (view == GaugeView::Runtime && !queried && !on_usb_ && st.gauge_mv > 0 && st.battery_ma < 0) {
            queried = true;
            st.battery_minutes = gauge.timeToEmpty();
            emitChange(out, ui::Change::Status);
        }
        return;
    }
    queried = false;
    battery_at_ = now_ms ? now_ms : 1;
    hal::GaugeReading r;
    const bool showMeasurements = view != GaugeView::None;
    // Only the first successful sample logs the design capacity.
    uint16_t runtime = UINT16_MAX;
    if (!gauge.read(r, battery_read_ ? hal::FuelGauge::Mode::Display : hal::FuelGauge::Mode::Fresh,
                    view == GaugeView::Runtime && !on_usb_ ? &runtime : nullptr)) {
        if (showMeasurements && m.status.gauge_mv != -1) emitChange(out, ui::Change::Status);
        m.status.gauge_mv = -1;
        m.status.battery_minutes = UINT16_MAX;
        m.status.locked_minutes = 0;
        power::standbyMeter.invalidate();
        powerlog::sample(nullptr);
        if (battery_failures_++ < 5)
            Serial.printf("[pwr] BQ27220 not answering (cmd 0x%02X, %s, code %d)\n", gauge.failedCmd(),
                          gauge.failedStep(), gauge.failedCode());
        return;
    }
    const bool voltageOk = r.voltage_mv > 0 && r.voltage_mv < 6000;
    if (r.present && voltageOk && !on_usb_) {
        const auto slept = pm::sleptMs();
        auto& meter = power::standbyMeter;
        const auto holds = meter.enabled ? pm::holdTimes() : power::HoldTimes{};
        const bool work = meter.active && meter.userWork(power::wakeWindow.previous.holds, holds);
        meter.sample(now_ms, slept, r.remaining_mah, r.current_ma, r.avg_current_ma, work);
        if (meter.active) power::wakeWindow.sample(meter.start == now_ms, now_ms, slept, r.current_ma,
                                                    power::wakeCounters, holds,
                                                    meter.modem ? phone::dtrTimes() : power::DtrTimes{},
                                                    {uint8_t(meter.signature & 3u), meter.modem, meter.path}, r.sleepFlag);
    } else power::standbyMeter.invalidate();
    const bool discharge = r.present && voltageOk && !on_usb_ && r.current_ma < 0;
    queried = view == GaugeView::Runtime && discharge;
    m.status.battery_minutes = queried ? runtime : UINT16_MAX;
    // Purge all expired entries even when the gauge reads zero mA.
    standby.expire(now_ms);
    m.status.locked_minutes = discharge ?
        standby.profileMinutes(standby.signature & 3u, now_ms, r.remaining_mah) : 0;
    powerlog::sample(&r);
    if (battery_failures_ && !battery_read_)
        Serial.printf("[pwr] BQ27220 answering after %u failed reads\n", unsigned(battery_failures_));
    if (!battery_read_)
        Serial.printf("[pwr] BQ27220: %u%%, %u mV, %d mA, full %u mAh, design %u mAh, present %d\n", r.soc_pct,
                      r.voltage_mv, r.current_ma, r.full_mah, r.design_mah, r.present);
    battery_read_ = true;
    m.status.gauge_mv = !r.present ? 0 : voltageOk ? int16_t(r.voltage_mv) : -1;
    m.status.battery_ma = r.current_ma;
    m.status.battery_avg_ma = r.avg_current_ma;
    m.status.remaining_mah = r.remaining_mah;
    const int8_t pct = r.present ? int8_t(r.soc_pct) : -1;
    const bool charging = r.current_ma > 0 && !r.full;
    if(battery_read_&&charging&&!m.status.charging&&m.status.battery_pct>=0)alert(ui::Alert::Charging);
    if (showMeasurements || pct != m.status.battery_pct || charging != m.status.charging) {
        m.status.battery_pct = pct;
        m.status.charging = charging;
        emitChange(out, ui::Change::Status);
    }
}

power::EnergyPolicy FirmwareBackend::applyEnergyPolicy(model::Model& m, uint32_t now_ms) {
    const bool attached = on_usb_;
    const power::RuntimeState frame{attached, ui::shell::running() && !ui::shell::ownerUnlocked(),
        lighting_awake_, m.call.state != model::CallState::Idle || m.call.preparing,
        alertActive(), ::jacceMemoForeground()};
    const auto policy = frame.policy(m.settings.energy_profile);
    const bool standby = policy.standby;
    const bool conserve = standby || (frame.idle() && frame.conserve(ui::shell::idlePage()));
    pm::hold(pm::Hold::Usb, attached && !jacceBenchSleep());
    const auto phase = btchat::currentPhase();
    const uint32_t key = standbySignature(m, mesh::gnss().powered, espnowchat::state.active,
                                          pm::lightSleep(), phase != bt::Phase::Off);
    auto& meter = power::standbyMeter;
    const auto path = phone::standbyPath();
    const bool changed = meter.signature != key || meter.path != path;
    const bool modemOn = !phone::off();
    const auto actual = standbyEnvironment(m, modemOn, uint8_t(phase), power::loraRest.load(),
                                           hal::motion::rawActive());
    meter.observe(standby, modemOn, key, attached, path, actual);
    if (!meter.rateUa) m.status.locked_minutes = 0;
    else if (changed) {
        const auto& st = m.status;
        m.status.locked_minutes = st.gauge_mv > 0 && st.battery_ma < 0 && !st.charging ?
            meter.minutes(now_ms, st.remaining_mah) : 0;
    }
    if (attached) m.status.battery_minutes = UINT16_MAX;
    jacceTouchStandby(policy.standby);
    phone::setStandby(standby && !m.status.tool_busy && pm::lightSleep(),
                      policy.lteCheckMs(m.settings.lte_watchdog));
    // UART1 uses XTAL, independent of the APB frequency. Keep
    // RX clocked, lower the idle floor only between data sessions.
    const bool mobileIdle = !m.status.tool_busy && m.status.data != model::DataLink::Starting &&
                            m.status.data != model::DataLink::Up &&
                            !phone::dataStarting() && !datalink::closing();
    pm::setStandbyFloor(conserve && mobileIdle);
    mesh::setEnergyPolicy({policy.profile, standby && !utilityworker::networkActive() && !sshworker::active() && !ircworker::active() &&
                     !m.rrc.sending && !m.rrc.directory_pending &&
                     m.rrc.phase != model::RrcPhase::Connecting && m.rrc.phase != model::RrcPhase::Identifying &&
                     m.rrc.phase != model::RrcPhase::Greeting && baseband::ota::state() != baseband::ota::State::Downloading});
    wifi::setEnergyPolicy({policy.profile, standby && !espnowchat::state.active});
    pm::hold(pm::Hold::Audio, frame.audio);
    if (m.settings.power_log) logPower(m, now_ms, attached, standby);
    return policy;
}

void FirmwareBackend::logPower(const model::Model& m, uint32_t now_ms, bool attached, bool standby) {
    power::PowerState s;
    s.profile = uint8_t(m.settings.energy_profile);
    s.usb = attached;
    s.standby = standby;
    s.ri = phone::ringEdges();
    s.ble = btchat::activity().enabled();
    s.lora = m.status.lora_ok;
    s.modem = uint8_t(m.status.modem);
    s.data = uint8_t(m.status.data);
    s.hub = m.status.hub_up;
    s.wifi = uint8_t(m.status.wifi);
    s.gnss = mesh::gnss().powered;
    s.front = lighting_awake_ ? m.settings.frontlight : 0;
    s.kbd_light = lighting_awake_ && m.settings.kbd_backlight;
    s.silence = m.settings.radio_silence;
    s.cpu_mhz = pm::cpuFloorMhz();
    s.modem_sleep = phone::running() && phone::modemMaySleep();
    s.sd = m.status.storage_ok;
    s.rrc = m.rrc.phase != model::RrcPhase::Off;
    s.rails = jacceRails();
    powerlog::tick(now_ms, s);
}

void FirmwareBackend::pollGnss(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out) {
    if (now_ms - gnss_at_ < 10000) return;
    gnss_at_ = now_ms;
    const auto g = mesh::gnss();
    if (g.sats != m.status.gnss_sats || g.fix != m.status.gnss_fix) {
        m.status.gnss_sats = g.sats;
        m.status.gnss_fix = g.fix;
        emitChange(out, ui::Change::Status);
    }
}

bool FirmwareBackend::memoOffers(handheld::memo::Ui::Choice c) const {
    for (unsigned i = 0; i < memo_ui_.count(); ++i)
        if (memo_ui_.choice(i) == c) return true;
    return false;
}

void FirmwareBackend::pollMemo(model::Model& m, std::vector<ui::Change>& out) {
    using handheld::memo::Phase;
    using C = handheld::memo::Ui::Choice;

    handheld::voice::AudioCoordinator::instance().poll([] {}, [] {});
    memo_ui_.update(mesh::client().status().memo, true);
    switch (memo_goal_) {
        case MemoGoal::Record:
            if (memoOffers(C::Record)) {
                memo_ui_.choose(C::Record);
                memo_goal_ = MemoGoal::None;
            }
            break;
        case MemoGoal::Send:
            if (memoOffers(C::Send)) {
                memo_ui_.choose(C::Send);
                memo_goal_ = MemoGoal::None;
            }
            break;
        case MemoGoal::Discard:
            if (memoOffers(C::Discard)) {
                memo_ui_.choose(C::Discard);
                memo_goal_ = MemoGoal::ConfirmDiscard;
            } else if (memoOffers(C::More)) {
                memo_ui_.choose(C::More);
            }
            break;
        case MemoGoal::ConfirmDiscard:
            if (memoOffers(C::ConfirmDiscard)) {
                memo_ui_.choose(C::ConfirmDiscard);
                memo_goal_ = MemoGoal::None;
            }
            break;
        case MemoGoal::None: break;
    }
    const auto& st = memo_ui_.status();

    memoForeground = memo_ui_.visible();
    model::MemoState ms;
    switch (st.phase) {
        case Phase::Starting:
        case Phase::Recording:
        case Phase::Stopping: ms.phase = model::MemoState::Phase::Recording; break;
        case Phase::Saving:

            ms.phase = m.memo.phase;
            break;
        case Phase::Review:
        case Phase::Paused: ms.phase = st.fromMessage ? model::MemoState::Phase::Idle : model::MemoState::Phase::Recorded; break;
        case Phase::Playing:
        case Phase::Pausing: ms.phase = model::MemoState::Phase::Playing; break;
        default: ms.phase = model::MemoState::Phase::Idle; break;
    }
    if (ms.phase != model::MemoState::Phase::Idle) {
        ms.conv = memo_conv_;
        ms.msg = st.fromMessage ? st.counter * 2 + (st.incoming ? 1 : 0) : 0;

        ms.length_ms = uint16_t(std::min<uint32_t>(std::max(memo_ui_.elapsedFrames(), st.frames) * 40u,
                                                   model::kMemoLimitMs));
    }

    if (ms.phase == m.memo.phase && ms.phase == model::MemoState::Phase::Recording) m.memo.length_ms = ms.length_ms;
    if (ms.phase != m.memo.phase || ms.conv != m.memo.conv || ms.msg != m.memo.msg) {
        if (ms.phase != m.memo.phase)
            Serial.printf("[memo] phase %d (0 idle, 1 recording, 2 recorded, 3 playing), %u ms, controller phase %d\n",
                          int(ms.phase), unsigned(ms.length_ms), int(st.phase));
        m.memo = ms;
        emitChange(out, ui::Change::Memo);
    }

    {
        static handheld::memo::Code last = handheld::memo::Code::Ok;
        const auto err = memo_ui_.error();
        if (err != last && err != handheld::memo::Code::Ok) {
            Serial.printf("[memo] %s (frames %lu, max encode %lu us, max decode %lu us, audio error %u)\n",
                          handheld::memo::description(st), (unsigned long)st.frames, (unsigned long)st.encodeUs,
                          (unsigned long)st.decodeUs, unsigned(st.audioError));
            if (err == handheld::memo::Code::NoMemory) {
                const auto r = handheld::voice::VoiceWorker::memoryStatus();
                Serial.printf("[memo] memory stage %u: internal free %lu (needs %lu), largest block %lu (needs %lu)\n",
                              unsigned(r.stage), (unsigned long)r.internalFree, (unsigned long)r.requiredFree,
                              (unsigned long)r.largest, (unsigned long)r.requiredBlock);
                // The voice budget can reject a request before the allocator
                // runs. Use the same recovery UI as a failed allocation.
                ui::shell::memoryPressure();
            } else {
                ui::shell::toast(TR(LV_SYMBOL_AUDIO " Voice note"), TR(handheld::memo::description(st)));
            }
        }
        last = err;
        static Phase lastPhase = Phase::Idle;
        if (st.phase != lastPhase && st.phase == Phase::Sent)
            ui::shell::toast(TR(LV_SYMBOL_AUDIO " Voice note sent"), TR("It goes out like a message: see its ticks"));
        lastPhase = st.phase;
    }
}

namespace {

#if !CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF
void useUplink(esp_netif_t* nif, const uint32_t dns[2]) {
    if (!nif) return;
    if (esp_netif_get_default_netif() != nif) esp_netif_set_default_netif(nif);
    const esp_netif_dns_type_t kind[2] = {ESP_NETIF_DNS_MAIN, ESP_NETIF_DNS_BACKUP};
    for (int i = 0; i < 2; ++i) {
        if (!dns[i]) continue;
        esp_netif_dns_info_t cur = {};
        esp_netif_get_dns_info(nif, kind[i], &cur);
        if (cur.ip.type == ESP_IPADDR_TYPE_V4 && cur.ip.u_addr.ip4.addr == dns[i]) continue;
        esp_netif_dns_info_t d = {};
        d.ip.type = ESP_IPADDR_TYPE_V4;
        d.ip.u_addr.ip4.addr = dns[i];
        esp_netif_set_dns_info(nif, kind[i], &d);
    }
}
#endif
}

void FirmwareBackend::pollData(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out, power::EnergyPolicy policy) {
    const auto& set = m.settings;
    if (set.lte_sync_min != sync_min_) {
        sync_min_ = set.lte_sync_min;
        data_.setInterval(sync_min_, now_ms);
    }

    if (set.wifi_networks.size() != wifi_nets_ || wifi_nets_dirty_) {
        std::vector<wifi::Network> nets;
        for (const auto& n : set.wifi_networks) nets.push_back({n.ssid, n.password,n.ip});
        wifi::setNetworks(nets);
        wifi_nets_ = set.wifi_networks.size();
        wifi_nets_dirty_ = false;
    }
    net::LinkInputs li;
    li.priority = net::Priority(uint8_t(set.uplink_priority));
    li.wifi_enabled = set.wifiOn();
    li.wifi_connected = wifi::state() == wifi::State::Connected;
    const bool ltePermitted = phone::running() && set.lteData() != model::LteData::Off && !emergency_pending_ &&
                              !emergency_queued_ && !emergency_window_;
    li.lte_up = ltePermitted && datalink::state() == datalink::State::Up;
    auto link = net::decide(li);
    wifi::setAllowed(link.wifi_allowed);
    if (set.radio_silence && wifi::cancelScan()) {
        m.wifi_scanning = false;
        m.wifi_scan.clear();
        emitChange(out, ui::Change::Status);
    }
    wifi::poll(now_ms);
    li.wifi_connected=wifi::state()==wifi::State::Connected;
    net::DataInputs in;
    in.hub_set = mesh::running() && mesh::hubConfigured();
    bool rrcDemand = false;
    if (mesh::running()) {
        const auto& st = mesh::client().status();
        in.queued = st.queued > 0 ? uint32_t(st.queued) : 0;
        in.sync_busy = st.propagation.busy;
        rrcDemand = st.rrc.tcpDemand;
    }
    link = hub_failover_.step(li, now_ms, in.hub_set && (rrcDemand || in.queued || in.sync_busy),
                              mesh::hubConnected(), ltePermitted, policy);
    // Temporarily close PPP via its normal policy. Preserve the user's data
    // preference and manual/on-demand holds so the session can resume.
    const bool gsmProbe=field::run.packetDemand() && m.status.creg==1 &&
        m.status.cereg!=1 && m.status.cereg!=5;
    in.mode = !m.status.tool_busy && (!field::run.isolate() || gsmProbe) && link.lte_allowed && ltePermitted ?
        net::DataMode(uint8_t(set.lteData())) : net::DataMode::Off;
    // DataPolicy uses this to gate new sessions only. Never start PPP while
    // the modem is handling voice or a queued SMS/SIM operation.
    in.registered = backup_read_!=BackupRead::Reading && !quiet_incoming_ && m.status.onNetwork() && m.call.state == model::CallState::Idle &&
                    pending_sms_.empty() && !m.status.sim_busy && !m.status.ussd_busy &&
                    m.status.pdp1 != "CHECKING" && m.status.radio_ims != "RESTART";
    in.utility_active = link.active!=net::Uplink::Wifi && (networkPending()||utilityworker::networkActive()||ssh_waiting_||sshworker::active()||irc_waiting_||ircworker::active());
    if(field::run.demand() && (m.status.cereg==1 || gsmProbe))in.utility_active=true;
    // Keep an existing PPP download alive without requesting a new data session.
    if (link.active == net::Uplink::Lte && baseband::ota::state() == baseband::ota::State::Downloading)
        in.utility_active = true;
    if (usbnet::mode()) {
        const bool sharing=link.active==net::Uplink::Lte && in.mode!=net::DataMode::Off;
        if (!sharing || int32_t(now_ms-usb_cable_check_)>=0) {
            usbnet::observe(sharing,sharing && jacceUsbStatus(false)==1);
            usb_cable_check_=now_ms+1000;
        }
        const auto next=usbShareStatus();
        if (next!=usb_previous_) {
            usb_previous_=next;
            emitChange(out, ui::Change::Status);
        }
        if (sharing && (next==UsbShare::Starting || next==UsbShare::Waiting || next==UsbShare::Sharing))
            in.utility_active=true;
    }
    in.link = net::LinkState(uint8_t(datalink::state()));
    if ((in.link == net::LinkState::Down || in.link == net::LinkState::Failed) && phone::dataStarting())
        in.link = net::LinkState::Starting;
    // Keep on-demand PPP while a saved RRC hub needs IP, including a station trial.
    if (link.tcp_lte_demand || (in.hub_set && rrcDemand &&
        (link.active != net::Uplink::Wifi || li.priority == net::Priority::LteFirst)))
        in.utility_active = true;

    if (link.active == net::Uplink::Wifi && mesh::running() && mesh::hubConnected()) in.queued = 0;
    switch (data_.step(in, now_ms)) {
        case net::DataPolicy::Action::Up:
            Serial.println("[lte] data link up (on demand policy)");
            phone::dataUp();
            break;
        case net::DataPolicy::Action::Down:
            Serial.println("[lte] data link down (on demand policy)");
            phone::dataDown();
            break;
        case net::DataPolicy::Action::None: break;
    }
    phone::setDataRecoveryAllowed(backup_read_!=BackupRead::Reading && !quiet_incoming_ && data_.wantUp() && m.call.state == model::CallState::Idle &&
        !m.call.preparing && pending_sms_.empty() && !fall_sms_client_ && fall_sms_number_.empty() &&
        !m.status.ussd_busy && !m.status.sim_busy && !m.status.sim_lock && m.status.gauge_mv > 0);

#if CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF
    if (link.active == net::Uplink::Wifi)
        linkdns::activate(reinterpret_cast<esp_netif_t*>(wifi::netif()));
    else if (link.active == net::Uplink::Lte)
        linkdns::activate(reinterpret_cast<esp_netif_t*>(datalink::pppNetif()));
#else
    uint32_t dns[2] = {0, 0};
    if (link.active == net::Uplink::Wifi) {
        wifi::dns(dns);
        useUplink(reinterpret_cast<esp_netif_t*>(wifi::netif()), dns);
    } else if (link.active == net::Uplink::Lte) {
        datalink::dns(dns);
        useUplink(reinterpret_cast<esp_netif_t*>(datalink::pppNetif()), dns);
    }
#endif
    const auto active = model::Uplink(uint8_t(link.active));
    pollUtilityNetwork(active, now_ms);

    const bool wantNtp=set.ntp_enabled && !set.radio_silence && active!=model::Uplink::None &&
                       net::validNtpServer(set.ntp_server);
    if(ntp_started_ && (!wantNtp || ntp_link_!=active || ntp_server_!=set.ntp_server)) {
        handheld::stopNetworkTime(); ntp_started_=false; ntp_retry_=0;
    }
    if(wantNtp && !ntp_started_ && (!ntp_retry_ || int32_t(now_ms-ntp_retry_)>=0)) {
        ntp_server_=set.ntp_server; ntp_link_=active;
        ntp_started_=handheld::configureNetworkTime(ntp_server_.c_str());
        ntp_retry_=ntp_started_?0:now_ms+30000;
    }
    const bool synced=ntp_started_ && handheld::ntpSynced.load();
    if(m.status.ntp_running!=ntp_started_ || m.status.ntp_synced!=synced) {
        m.status.ntp_running=ntp_started_;m.status.ntp_synced=synced;
        emitChange(out, ui::Change::Status);
    }
    static bool clockLogged = false;
    if (!clockLogged && handheld::ClockConfidence::synchronized()) {
        clockLogged = true;
        Serial.printf("[time] clock set (%s)\n", ntp_started_ ? "SNTP or GNSS" : "GNSS");
    }
    bool changed = false;
    if (active != m.status.uplink) {
        Serial.printf("[net] uplink %s\n", active == model::Uplink::Wifi ? "Wi-Fi" : active == model::Uplink::Lte ? "LTE" : "none");
        m.status.uplink = active;
        if (mesh::running()) mesh::setUplink(link.active);
        changed = true;
    }

    const auto ws = model::WifiState(uint8_t(wifi::state()));
    const auto& ssid = wifi::displaySsid();
    const auto& ip = wifi::address();
    if (ip != m.status.wifi_ip) {
        if (mesh::running() && active == model::Uplink::Wifi && !ip.empty() && !m.status.wifi_ip.empty())
            mesh::setUplink(link.active, true);
        m.status.wifi_ip=ip;
        changed=true;
    }
    const int8_t rssi = wifi::rssi();
    bool signalChanged = false;
    if (ws != m.status.wifi || ssid != m.status.wifi_ssid) {
        wifi_signal_.reset();
        m.status.wifi = ws;
        m.status.wifi_ssid = ssid;
        m.status.wifi_rssi = rssi;
        changed = true;
    } else if (ws == model::WifiState::Connected && wifi_signal_.changed(m.status.wifi_rssi, rssi, now_ms)) {
        m.status.wifi_rssi = rssi;
        signalChanged = true;
    }
    std::vector<wifi::ScanResult> scan;
    if (wifi::scanResult(scan)) {
        m.wifi_scan.clear();
        for (const auto& r : scan) m.wifi_scan.push_back({r.ssid, r.rssi, r.secure});
        m.wifi_scanning = false;
        changed = true;
    }

    pm::hold(pm::Hold::Wifi, espnowchat::state.active || wifi::requiresAwake());
    const auto dl = model::DataLink(uint8_t(datalink::state()));
    const bool hub = mesh::running() && mesh::hubConnected();
    if (dl != m.status.data || hub != m.status.hub_up) {
        if (hub && !m.status.hub_up && data_.takeSyncOnConnect() && mesh::running() && set.propagation)
            mesh::client().action(handheld::Operation::PropagationSync);
        m.status.data = dl;
        m.status.hub_up = hub;
        changed = true;
    }
    if (changed) emitChange(out, ui::Change::Status);
    else if (signalChanged) emitChange(out, ui::Change::WifiSignal);
}

bool FirmwareBackend::espNowStart(const std::string& key){return model_&&model_->settings.wifiOn()&&espnowchat::start(key,model_->settings.nameFor(model_->settings.espnow_name));}
void FirmwareBackend::espNowStop(){if(espnowchat::state.active)espnowchat::stop();}
espchat::Snapshot FirmwareBackend::espNowSnapshot()const{return espnowchat::state;}
bool FirmwareBackend::espNowSend(const std::string& text){return model_&&model_->settings.wifiOn()&&espnowchat::send(text);}
bool FirmwareBackend::serialReady() const {
    return model_ && model_->status.usb_mode==model::UsbMode::SerialPort &&
        model_->status.usb_session && ui::shell::ownerUnlocked() &&
        !model_->status.usb_storage && !usbnet::mode();
}
void FirmwareBackend::closeSerial() {
    usbserial::session.stop(usbserial::retained);
    usb_unlock_.begin(0);
    usbConfigStop();
    if (model_ && model_->status.usb_mode==model::UsbMode::SerialPort) {
        jacceSerialAccess(false);
        model_->status.usb_mode=model::UsbMode::ChargeOnly;
    }
}
bool FirmwareBackend::usbConfigStart(){
    if (!serialReady() || jacceUsbStatus(false)!=1) return false;

    for(unsigned n=0;n<4096&&Serial.available();++n)Serial.read();
    if(Serial.available())return false;
    usb_config_.start(millis());Serial.println("JACCE-CONFIG/1 READY");return true;
}
void FirmwareBackend::usbConfigStop(){usb_config_.stop();}
ui::usbconfig::Phase FirmwareBackend::usbConfigTick(){
    using P=ui::usbconfig::Phase;
    if (!serialReady()) { usbConfigStop(); return P::Idle; }
    const auto before=usb_config_.phase;usb_config_.tick(millis());
    for(unsigned n=0;n<256&&usb_config_.phase==P::Listening&&Serial.available();++n){
        int c=Serial.read();if(c>=0)usb_config_.feed(char(c),model_->settings);
    }
    if(before!=usb_config_.phase){
        if(usb_config_.phase==P::Review)Serial.println("JACCE-CONFIG/1 REVIEW");
        else if(usb_config_.phase==P::Invalid)Serial.println("JACCE-CONFIG/1 INVALID");
        else if(usb_config_.phase==P::Expired)Serial.println("JACCE-CONFIG/1 EXPIRED");
    }
    return usb_config_.phase;
}
bool FirmwareBackend::usbConfigApply(){
    using P=ui::usbconfig::Phase;usb_config_.tick(millis());
    if(!serialReady() || jacceUsbStatus(false)!=1 || model_->call.state!=model::CallState::Idle || model_->call.preparing || usb_config_.phase!=P::Review)return false;
    auto proposed=model_->settings;std::string hub;
    if(!usb_config_.validate(proposed,hub)){usb_config_.stop(P::Invalid);return false;}
    if(!hub.empty()){
        Preferences p;
        if(!p.begin("jacce_ui",false)||p.putString("rrc_hub",hub.c_str())!=hub.size()){
            usb_config_.stop(P::Invalid);return false;
        }
    }
    for(const auto& f:usb_config_.fields)if(f.first=="rrc_name")rrc_name_migrate_=false;
    model_->settings=std::move(proposed);
    ui::shell::settingsChanged();
    setFrontlight(model_->settings.frontlight);
    if(!hub.empty())rrc_provision_.start(hub,millis());
    usb_config_.stop(P::Applied);Serial.println("JACCE-CONFIG/1 APPLY-REQUESTED");return true;
}
void FirmwareBackend::rrcConnect(const std::string& hub) { rrc_provision_.cancel(); rrc_.connect(hub); }
void FirmwareBackend::rrcSaveHub(const std::string& hub, bool saved) {
    if(!saved&&model_&&model_->settings.rrc_hub==hub){
        Preferences p;
        if(!p.begin("jacce_ui",false)||!p.remove("rrc_hub"))return;
        model_->settings.rrc_hub.clear();
        rrc_provision_.cancel();
    }
    rrc_.saveHub(hub, saved);
}
void FirmwareBackend::rrcNickname(const std::string& nick) {
    if(!model_||ui::usbconfig::rrcNick(nick)!=nick)return;
    rrc_name_migrate_=false;model_->settings.rrc_name=nick;ui::shell::settingsChanged();
}
void FirmwareBackend::rrcDirectory() { rrc_.directory(); }
void FirmwareBackend::rrcJoin(const std::string& room, bool join) { rrc_.join(room, join); }
void FirmwareBackend::rrcOpenRoom(const std::string& room) {
    if (!room.empty()) {
        open_conv_ = 0;
        history_revision_ = UINT32_MAX;
    }
    rrc_.openRoom(room);
}
bool FirmwareBackend::rrcLatest() { return rrc_.latest(); }
void FirmwareBackend::rrcPage(bool older) { rrc_.page(older); }
void FirmwareBackend::rrcRead(const std::string& room, uint32_t line_id) { rrc_.read(room, line_id); }
void FirmwareBackend::rrcClearHistory(const std::string& room) { rrc_.clearHistory(room); }
uint32_t FirmwareBackend::rrcCostMs(unsigned size) {return mesh::rrcCostMs(size);}
bool FirmwareBackend::rrcAuthor(uint32_t id, std::function<void(std::string,std::string)> done) {return rrc_.author(id,std::move(done));}
bool FirmwareBackend::rrcResolve(const std::string& hub,const std::string& nick,std::function<void(std::string)> done) {return rrc_.resolve(hub,nick,std::move(done));}
bool FirmwareBackend::rrcQueuedText(const std::string& hub, const std::string& room, const std::string& text,
                                    std::function<void()> refused) {
    return rrc_.queuedText(hub, room, text, std::move(refused));
}
void FirmwareBackend::rrcSend(const std::string& text) { rrc_.send(text); }

void FirmwareBackend::wifiScan() {
    if (!model_ || model_->settings.radio_silence) return;
    model_->wifi_scanning = wifi::startScan();
    model_->wifi_scan.clear();
}

void FirmwareBackend::consoleData(bool up) {
    if (up) data_.request(net::DataPolicy::Reason::Manual, millis());
    else data_.release();
    Serial.printf("[lte] console: data link %s\n", up ? "held up" : "released");
}

#include "FieldCheck.inc"

void FirmwareBackend::poll(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out) {
    using ModemRestore=model::Status::ModemRestore;
    static_assert(uint8_t(ModemRestore::Mismatch)==uint8_t(modem::ProfileState::Mismatch));
    m.status.modem_restore=ModemRestore(profiles::state());
    lights.service(now_ms);
    updateUsage(now_ms);
    if(!recording_loaded_&&ui::shell::ownerUnlocked()){
        recording_loaded_=true;
        if (previewAfterUnlock_!=model::LockPreview::Hidden) {
            m.settings.lock_preview=previewAfterUnlock_;
            previewAfterUnlock_=model::LockPreview::Hidden;
        }
        rec::settings(recording_policy_,false);
    }
    if(rec::privatePlay&&!ui::shell::ownerUnlocked())utilityStop(0);
    if(rec::phase==calls::Phase::Residual&&ui::shell::ownerUnlocked()){
        static bool warned=false;
        if(!warned){ui::shell::toast(TR("Check modem storage"),TR("A temporary copy may remain."));warned=true;}
    }
    static uint32_t nextRetention=0;
    if(recording_loaded_&&recording_policy_.accepted&&recording_policy_.days()&&m.status.storage_ok&&
      m.call.state==model::CallState::Idle&&!usbnet::mode()&&!m.status.usb_storage&&
      ui::shell::ownerUnlocked()&&!utilityworker::audioActive()&&int32_t(now_ms-nextRetention)>=0){
        nextRetention=now_ms+3600000;
        rec::manage(calls::Action::Maintain,{},recording_policy_,now());
    }
    if(!usbnet::mode()&&!m.status.usb_storage&&!utilityworker::audioActive())phonejournal::flushLogs(now_ms);
    const bool available = !usbnet::mode() && !m.status.usb_storage;
    if (keepCheckpoint_ && available && now_ms-checkpointAt_>=30000 &&
        m.call.state==model::CallState::Idle && !utilityworker::audioActive() && ui::shell::ownerUnlocked()) {
        checkpointAt_=now_ms;
        refreshCheckpoint();
    }
    // The device is electrically detached in charge-only mode, so SOF
    // cannot be used to discover the cable. Read the charger instead.
    // A data/storage session suppresses charger sampling. Recheck at
    // handoff, before considering the first frame eligible for standby.
    if (!available) usb_resample_ = true;
    if ((available && usb_resample_) || int32_t(now_ms-usb_sample_at_)>=0) {
        usb_sample_at_=now_ms+(m.status.usb_session ? 200 : 750);
        usb_resample_ = !available;
        int cable=available ? jacceUsbStatus(false) : 0;
        // A brief bus NACK on battery should not itself wake the modem.
        // Retry only once, on an otherwise short frame. A persistent
        // error still inhibits standby and never changes the host session.
        if (cable < 0 && (usbserial::session.pending() ||
            (!on_usb_ && !m.status.usb_session && uint32_t(millis()-now_ms)<5)))
            cable=jacceUsbStatus(false);
        charger_present_ = cable != 0;
        if (cable==1 && serialReady() && usb_config_.phase==ui::usbconfig::Phase::Idle)
            drives::reportLastSession();
        // An ejected host may keep VBUS high. Stay in charge-only mode
        // until a real detach/reconnect, even with an automatic data mode.
        static bool suppressPrompt=drives::returnedFromEject();
        if (cable==0) suppressPrompt=false;
        const bool changed = usb_host_.poll(cable,m.status.usb_session);
        bool serialExpired = false;
        if (usbserial::session.resume(cable,now_ms) && changed && m.status.usb_session) {
            jacceSerialAccess(true);
            m.status.usb_mode=model::UsbMode::SerialPort;
            Serial.println("[usb] serial resumed");
        } else if (m.status.usb_mode==model::UsbMode::SerialPort && m.status.usb_session) {
            serialExpired = !usbserial::session.alive(usbserial::retained,now_ms,cable,
                usb_serial_jtag_is_connected());
        }
        if (m.status.usb_mode==model::UsbMode::SerialPort && usbserial::session.waitingForHost())
            usb_sample_at_=now_ms+40;
        if (changed || serialExpired) {
            m.status.usb_after_eject=suppressPrompt;
            m.status.usb_error.clear();
            usb_unlock_.begin(0);
            if (!m.status.usb_session || serialExpired) closeSerial();
            emitChange(out, ui::Change::Status);
        }
    }
    on_usb_ = !available || charger_present_ || usb_serial_jtag_is_connected();
    m.status.usb_storage_available=available && m.call.state==model::CallState::Idle &&
        !m.call.preparing && !emergency_pending_ && !emergency_queued_ && !emergency_window_ &&
        pending_sms_.empty() && !m.status.sim_busy && !m.status.ussd_busy &&
        !utilityworker::active() && !networkPending() && !m.rrc.sending &&
        baseband::ota::state()!=baseband::ota::State::Downloading;
#if !defined(JACCE_ENABLE_DEV_CONSOLE) || !JACCE_ENABLE_DEV_CONSOLE
    // The configuration receiver and LIVE maintenance own USB exclusively.
    // Only non-personal aggregate health data can cross a locked session.
    static usbserial::Probe probe;
    const auto& status=m.status;
    if(!available || !status.usb_session || status.usb_mode!=model::UsbMode::SerialPort ||
       usb_config_.phase!=ui::usbconfig::Phase::Idle || !usb_serial_jtag_is_connected())probe.reset();
    else {
      probe.beginFrame(status.usb_session,serialReady(),Serial.available()>0);
      for(int i=0;i<64&&Serial.available();i++){
        auto op=probe.push(Serial.read(),now_ms);
        if(op==usbserial::Probe::None)continue;
        const bool quiet=m.call.state==model::CallState::Idle&&!m.call.preparing&&!alarmBook.ring()&&
           !status.sim_busy&&!status.tool_busy&&!emergency_pending_&&!emergency_queued_&&!emergency_window_;
        if(op==usbserial::Probe::Clock || op==usbserial::Probe::SetClock){
            if(!serialReady() || !usb_serial_jtag_is_connected() || jacceUsbStatus(false)!=1)continue;
            const bool set=op==usbserial::Probe::SetClock;
            if(set && (!quiet || !setClock(probe.epoch())))Serial.println("[clock] refused");
            else Serial.printf("[clock] %sUTC %lld\n",set?"set: ":"",static_cast<long long>(now()));
            continue;
        }
        const auto mem=ui::tasks::snapshot();
        if(op==usbserial::Probe::Rss){
            int count=quiet&&!networkPending()&&!jacceMemoForeground()&&mem.external.largest>=131072 ?
                utilityworker::feedSelfTest() : -1;
            Serial.printf("JACCE5 RSS %d\n",count);
        }else{
            const auto& a=mem.internal;
            const auto& b=mem.external;
            const auto& d=mem.display;
            const auto code=status.baseband.find("A011B15")==0 ? 15 :
                status.baseband.find("A011B18")==0 ? 18 : 0;
            field::report(status);
            Serial.printf("JACCE5 STATUS 1 %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u %u\n",
              unsigned(now_ms),unsigned(a.free),unsigned(a.largest),unsigned(b.free),unsigned(b.largest),
              unsigned(d.free),unsigned(d.largest),unsigned(mem.failures),
              unsigned(modemAbilities(false)),unsigned(modemAbilities(true)),
              unsigned(status.modem==model::ModemState::Idle),unsigned(status.onNetwork()&&status.registration>0),
              unsigned(status.ims_registered==1),unsigned(status.data==model::DataLink::Up),
              unsigned(ui::tasks::displayIntegrity()),unsigned(code));
        }
      }
    }
#endif
    if(espnowchat::state.active){if(!m.settings.wifiOn())espNowStop();else espnowchat::poll();}
    // A key handler may have sampled millis() after this frame's now_ms.
    // APN selection may need an offline read, write verification and two
    // CFUN=1 attempts. Keep other requests blocked until the modem replies.
    const bool apnRequested = m.status.apn_request == model::Status::ApnRequest::Requested;
    if (m.status.sim_busy && !m.status.tool_busy && int32_t(now_ms - sim_req_at_) > (apnRequested ? 150000 : 45000)) {
        m.status.sim_busy = false;
        if (apnRequested)
            m.status.apn_request = model::Status::ApnRequest::Failed;
        else if (m.status.ims_request == model::Status::ImsRequest::Requested)
            m.status.ims_request = model::Status::ImsRequest::Unconfirmed;
        else if (m.status.auto_network == model::Status::AutoNetwork::Requested)
            m.status.auto_network = model::Status::AutoNetwork::Failed;
        else m.status.sim_result = 2;
        emitChange(out, ui::Change::Status);
    }
    if(m.status.ussd_busy&&int32_t(now_ms-ussd_req_at_)>60000){m.status.ussd_busy=false;m.status.ussd_mode=5;emitChange(out, ui::Change::Status);}

    if(!m.settings.bluetooth_on||m.settings.radio_silence){
      if(btchat::currentPhase()!=bt::Phase::Off)btSession(false);
    }
    btchat::poll();
    if(call_note_){
        if(m.call.state!=model::CallState::Active||m.call.muted||!m.settings.mic||!utilityworker::recording()||!m.status.storage_ok||m.status.usb_storage||(m.status.battery_pct>=0&&m.status.battery_pct<=3)){
            utilityStop(2);call_note_=false;
        }
    }
    if(m.call.state!=model::CallState::Idle){
        utilityStop(0);utilityStop(1);
        if(!call_note_)utilityStop(2);
    }
    if(m.settings.radio_silence){sshStop();for(unsigned i:{1,3,6,7})utilityStop(i);}
    if(!m.settings.mic)utilityworker::stopRecording();

    for(unsigned i:{1,3,6,7}){
        auto& job=requests_[i];
        if(!job.pending.empty()&&utility::networkTimedOut(now_ms,job.requested,i==1?3000:90000)){
            job.pending.clear();job.error=utility::Error::NetworkTimeout;
        }
    }

    const auto bluetooth = btchat::activity();
    pm::hold(pm::Hold::Bluetooth, bluetooth.needsHold());
    const auto incoming = bluetooth.incoming;
    if(incoming!=bt_incoming_){
        bt_incoming_=incoming;
        alert(ui::Alert::Bluetooth);
        emitChange(out, ui::Change::Conversations);
    }
    jacceMotionEnabled(power::motionRequired(m.settings.step_counter, m.settings.motion_wake, m.settings.fall_detection));
    const auto policy = applyEnergyPolicy(m, now_ms);
    hal::motion::configure(m.settings.step_counter,m.settings.motion_wake,m.settings.fall_detection,
        policy.motionLatencyMs(m.settings.motion_wake, m.settings.fall_detection));
    hal::motion::poll(now_ms);
    const auto motion=hal::motion::reading();
    mesh::fallLocation(m.settings.fall_detection&&motion.fall);
    auto& mm=m.motion;
    if(mm.available!=motion.ready||mm.counting!=motion.steps||mm.waking!=motion.wake||mm.fall_ready!=motion.fall||mm.stationary!=motion.still||mm.steps!=motion.count||mm.wake_event!=motion.wakeEvent||mm.fall_event!=motion.fallEvent){
      mm.available=motion.ready;mm.counting=motion.steps;mm.waking=motion.wake;mm.fall_ready=motion.fall;mm.stationary=motion.still;mm.steps=motion.count;mm.wake_event=motion.wakeEvent;mm.fall_event=motion.fallEvent;
      emitChange(out, ui::Change::Motion);
    }
    pollBattery(m, now_ms, out);
    pollGnss(m, now_ms, out);
    if (m.features.cellular) pollSmsHistory(out);
    if (phone::running()) {

        if (desiredModem(m.settings) != applied_modem_power_ && phone::setPower(desiredModem(m.settings)))
            applied_modem_power_ = desiredModem(m.settings);
        pollPhone(m, out);
        pollEmergency(m, now_ms, out);
        pollFallSms(m,now_ms,out);
    }
    pollTool(m,now_ms,out);
    if(field::run.running())pollFieldCheck(m,now_ms);
    if(m.call.state!=model::CallState::Incoming&&ringing_){stopAlert(false);ringing_=ring_silenced_=false;}
    pollAlert(now_ms);
    pollData(m, now_ms, out, policy);
    if (!mesh::running()) {
        // Finish a pending room transition even when the mesh is unavailable.
        // The bridge reports a retryable history error without starting a radio.
        rrc_.poll(m, now_ms, out, policy.standby);
        if (backup_read_==BackupRead::Reading || backup::prepared()) pollBackup();
        return;
    }
    pollMesh(m, out);
    pollConversationList(m, out);
    pollHistory(out);
    pollMemo(m, out);
    const auto changesBeforeRrc = out.size();
    rrc_.poll(m, now_ms, out, policy.standby);
    if (backup_read_==BackupRead::Reading || backup::prepared()) pollBackup();
    // Transition diagnostics never include a hub address, channel or identity.
    static int lastPhase = -1;
    static unsigned lastJoined = 0;
    if (out.size() != changesBeforeRrc || lastPhase != int(m.rrc.phase)) {
        unsigned joined = 0;
        for (const auto& room : m.rrc.rooms)
            if (room.state == model::RrcRoomState::Joined) ++joined;
        if (lastPhase != int(m.rrc.phase) || lastJoined != joined) {
            lastPhase = int(m.rrc.phase);
            lastJoined = joined;
            Serial.printf("[rrc] phase %d joined %u\n", lastPhase, joined);
        }
    }
    if(mesh::client().status().rrc.preferencesReady){
        if(rrc_name_migrate_){
            rrc_name_migrate_=false;const auto& old=m.rrc.nickname;
            if(!old.empty()&&old!="Handheld"&&!(old.size()==7&&(old[0]=='j'||old[0]=='J')&&old.compare(1,6,"acceOS")==0))m.settings.rrc_name=old;
            Preferences p;if(p.begin("jacce_ui",false)){p.putString("rrc_name",m.settings.rrc_name.c_str());p.end();}
        }
        const auto& source=m.settings.nameFor(m.settings.rrc_name);
        if(rrc_name_source_!=source || rrc_name_limit_!=m.rrc.nickname_limit) {
            rrc_name_source_=source;
            rrc_name_limit_=m.rrc.nickname_limit;
            rrc_name_tried_=ui::usbconfig::rrcNick(source,rrc_name_limit_);
            rrc_name_attempts_=0;
        }
        const auto& desired=rrc_name_tried_;
        if(!desired.empty()&&m.rrc.nickname!=desired&&rrc_name_attempts_<3&&now_ms-rrc_name_at_>=3000){
            rrc_name_at_=now_ms;++rrc_name_attempts_;rrc_.nickname(desired);
        }else if(mesh::running()&&!mesh::client().status().rrc.busy){
            rrc_provision_.poll(rrc_,now_ms,m.rrc.phase!=model::RrcPhase::Off&&m.rrc.hub==m.settings.rrc_hub);
        }
    }
}

int64_t FirmwareBackend::now() {
    if (handheld::ClockConfidence::synchronized()) return int64_t(time(nullptr));
    return clock_set_ ? clock_offset_s_ + esp_timer_get_time() / 1000000 : 0;
}

bool FirmwareBackend::setClock(int64_t epoch) {
    if (epoch < 1700000000 || epoch > 2145916799) return false;
    timeval tv{}; tv.tv_sec = static_cast<time_t>(epoch);
    if (settimeofday(&tv, nullptr) != 0) return false;
    handheld::ClockConfidence::markSynchronized(tv.tv_sec);
    return true;
}

namespace {
constexpr const char* kUiNs = "jacce_ui";
constexpr char kPasscodeNamespace[] = "jacce_auth";
constexpr char kPasscodeKey[] = "record";
bool derivePasscode(const std::string& value,const uint8_t* salt,uint8_t* hash) {
    const auto t=millis();
    const bool ok=auth::derive(value,salt,hash);
    Serial.printf("[auth] KDF %lu ms (%s)\n",(unsigned long)(millis()-t),ok?"ok":"failed");
    return ok;
}
}

void FirmwareBackend::loadPasscode() {
    passcode_state_ = ui::PasscodeState::Unavailable;
    nvs_handle_t handle;
    if (nvs_open(kPasscodeNamespace, NVS_READWRITE, &handle) != ESP_OK) return;
    size_t size = sizeof passcode_record_;
    const esp_err_t read = nvs_get_blob(handle, kPasscodeKey, &passcode_record_, &size);
    nvs_close(handle);
    if (read == ESP_ERR_NVS_NOT_FOUND) {
        passcode_state_ = ui::PasscodeState::Missing;
    } else if (read == ESP_OK && size == sizeof passcode_record_ &&
               std::memcmp(passcode_record_.magic, "BPC\1", 4) == 0) {
        passcode_state_ = ui::PasscodeState::Enrolled;
        passcode_attempt_count_=passcode_record_.attempts;
        passcode_attempt_at_ = millis();
    }
}

bool FirmwareBackend::writePasscode(const PasscodeRecord& record) {
    Preferences p;
    if (!p.begin(kPasscodeNamespace, false)) return false;
    bool ok = p.putBytes(kPasscodeKey, &record, sizeof record) == sizeof record;
    p.end();
    if (ok) { passcode_record_ = record; passcode_attempt_count_=record.attempts; }
    return ok;
}

bool FirmwareBackend::replacePasscode(const std::string& pin) {
    if (!security::validPasscode(pin)) return false;
    PasscodeRecord record;
    auto* rng = entropy::global();
    if (!rng || rng->fill(record.salt, sizeof record.salt) != entropy::Entropy::Status::Ok) return false;
    const bool ok = derivePasscode(pin, record.salt, record.hash) && writePasscode(record);
    mbedtls_platform_zeroize(&record, sizeof record);
    if (ok) { passcode_state_ = ui::PasscodeState::Enrolled; cachePasscode(pin); }
    return ok;
}

bool FirmwareBackend::enrollPasscode(const std::string& pin) {
    return passcode_state_ == ui::PasscodeState::Missing && replacePasscode(pin);
}

uint32_t FirmwareBackend::passcodeWaitMs() const {
    const uint32_t delay = security::delayMs(passcode_attempt_count_.load());
    const uint32_t elapsed = millis() - passcode_attempt_at_.load();
    return elapsed < delay ? delay - elapsed : 0;
}

bool FirmwareBackend::unlock(const std::string& pin) {
    if (passcode_state_ != ui::PasscodeState::Enrolled || passcodeWaitMs() ||
        pin.size() < security::kMinLength || pin.size() > security::kLimitLength) return false;
    PasscodeRecord attempt = passcode_record_;
    if (attempt.attempts < UINT32_MAX) ++attempt.attempts;
    if (!writePasscode(attempt)) return false;
    uint8_t computed[32]{};
    const bool warm=session_passcode_.active();
    const uint32_t started=millis();
    const bool matched = warm ? session_passcode_.matches(pin) :
        derivePasscode(pin, attempt.salt, computed) && security::constantEqual(computed, attempt.hash, sizeof computed);
    mbedtls_platform_zeroize(computed, sizeof computed);
    if (warm) Serial.printf("[auth] Session check %lu ms\n",(unsigned long)(millis()-started));
    passcode_attempt_at_ = millis();
    if (!matched) return false;
    attempt.attempts = 0;
    if (!writePasscode(attempt)) return false;
    if (!session_passcode_.active()) cachePasscode(pin);
    return true;
}

bool FirmwareBackend::usbSetAccess(model::UsbAuth method,const std::string& password) {
    if (!model_ || !ui::shell::ownerUnlocked() || method>model::UsbAuth::Password ||
        (method==model::UsbAuth::Passcode && passcodeState()!=ui::PasscodeState::Enrolled)) return false;
    Preferences prefs,settings;
    if (!settings.begin(kUiNs,false) || !prefs.begin(kPasscodeNamespace,false)) return false;
    if (method==model::UsbAuth::Password) {
        auto* rng=entropy::global();
        PasscodeRecord record;
        if (!security::validPasscode(password) || !rng ||
            rng->fill(record.salt,sizeof record.salt)!=entropy::Entropy::Status::Ok) return false;
        record.magic[0]='U';
        const bool ok=derivePasscode(password,record.salt,record.hash) &&
            prefs.putBytes("usb_secret",&record,sizeof record)==sizeof record;
        mbedtls_platform_zeroize(&record,sizeof record);
        if (!ok) return false;
    }
    if (settings.putUChar("usb_auth",uint8_t(method))!=1 ||
        settings.getUChar("usb_auth",0xff)!=uint8_t(method)) return false;
    if (method!=model::UsbAuth::Password && prefs.isKey("usb_secret")) prefs.remove("usb_secret");
    return true;
}

bool FirmwareBackend::usbChoose(model::UsbMode mode,const std::string& password,bool justUnlocked) {
    if (!model_) return false;
    auto& st=model_->status;
    st.usb_error.clear();
    st.usb_wait_ms=0;
    if (mode==model::UsbMode::ChargeOnly) {
        if (st.usb_storage || usbnet::mode()) return false;
        closeSerial();
        return true;
    }
    auto fail=[&](const char* reason){st.usb_error=reason;return false;};
    if (!st.usb_session || !ui::shell::ownerUnlocked() || usbnet::mode() ||
        st.usb_storage || jacceUsbStatus(false)!=1)
        return fail("USB access unavailable. Reconnect and try again.");
    if (mode==model::UsbMode::SerialPort) {
        usb_unlock_.begin(0);
        if (st.usb_mode!=model::UsbMode::SerialPort) {
            const uint32_t started=millis();
            usbserial::session.start(started);
            usb_sample_at_=started+40;
        }
        jacceSerialAccess(true);
        st.usb_mode=mode;
        return true;
    }
    if (mode!=model::UsbMode::Storage) return false;
    const bool freshPin=usb_unlock_.take(st.usb_session,millis()) && justUnlocked;
    if (!st.usb_storage_available || model_->call.preparing ||
        model_->call.state!=model::CallState::Idle || !pending_sms_.empty() ||
        emergency_pending_ || emergency_queued_ || emergency_window_ ||
        usb_config_.phase==ui::usbconfig::Phase::Listening || usb_config_.phase==ui::usbconfig::Phase::Review)
        return fail("Storage is busy. End calls and transfers first.");
    const auto method=model_->settings.usb_auth;
    bool ok=false;
    if (method==model::UsbAuth::None) {
        Preferences persisted;
        ok=persisted.begin(kUiNs,true) && (!persisted.isKey("usb_auth") || persisted.getUChar("usb_auth",0xff)==0);
    } else if (method==model::UsbAuth::Passcode) ok=freshPin || unlock(password);
    else if (method==model::UsbAuth::Password && !passcodeWaitMs() && security::validPasscode(password)) {
        Preferences prefs;
        PasscodeRecord record;
        if (prefs.begin(kPasscodeNamespace,false) &&
            prefs.getBytes("usb_secret",&record,sizeof record)==sizeof record &&
            !std::memcmp(record.magic,"UPC\1",4)) {
            const uint32_t delay=security::delayMs(record.attempts);
            const uint32_t elapsed=millis()-usb_attempt_at_;
            if (elapsed < delay) st.usb_wait_ms=delay-elapsed;
            else {
                if (record.attempts<UINT32_MAX) ++record.attempts;
                uint8_t test[32]{};
                ok=prefs.putBytes("usb_secret",&record,sizeof record)==sizeof record &&
                    derivePasscode(password,record.salt,test) &&
                    security::constantEqual(test,record.hash,sizeof test);
                mbedtls_platform_zeroize(test,sizeof test);
                usb_attempt_at_=millis();
                if (!ok) st.usb_wait_ms=security::delayMs(record.attempts);
                if (ok) {
                    record.attempts=0;
                    ok=prefs.putBytes("usb_secret",&record,sizeof record)==sizeof record;
                }
            }
        }
        mbedtls_platform_zeroize(&record,sizeof record);
    }
    if (!ok) return fail("Check your USB password.");
    if (!ui::shell::ownerUnlocked() || jacceUsbStatus(false)!=1 || !jacceRequestStorage())
        return fail("USB access unavailable. Reconnect and try again.");
    closeSerial();
    st.usb_mode=mode;
    st.usb_storage=true;
    restart();
    return true;
}

bool FirmwareBackend::backupAvailable(bool reading) const {
    if (!model_ || !ui::shell::ownerUnlocked() || !jacceBackupAllowed() ||
        passcodeState()!=ui::PasscodeState::Enrolled || auth_result_!=ui::PasscodeResult::Idle ||
        model_->call.state!=model::CallState::Idle || model_->call.preparing ||
        !pending_sms_.empty() || pending_lxmf_ || fall_sms_client_ || !fall_sms_number_.empty() ||
        emergency_pending_ || emergency_queued_ || emergency_window_ || alarmBook.ring() || alarmSavePending() ||
        model_->memo.phase!=model::MemoState::Phase::Idle || model_->rrc.sending ||
        quiet_incoming_ || model_->rrc.queued || model_->rrc.command_pending ||
        utilityworker::active() || networkPending() || rec::managing || ssh_waiting_ ||
        sshworker::active() || irc_waiting_ || ircworker::active() || ircworker::pendingEvents() ||
        espnowchat::state.active ||
        btchat::activity().enabled() || usbnet::mode() ||
        usb_config_.phase==ui::usbconfig::Phase::Listening || usb_config_.phase==ui::usbconfig::Phase::Review ||
        baseband::ota::state()==baseband::ota::State::Downloading) return false;
    const auto& st=model_->status;
    if ((!reading && phone::configuring()) || profiles::state()==modem::ProfileState::Applying ||
        st.usb_storage || st.sim_busy || st.ussd_busy || st.ussd_mode==1 ||
        st.pdp1=="CHECKING" || st.radio_ims=="RESTART") return false;
    return !mesh::running() || !handheld::voice::active(mesh::client().status().voice.phase);
}

ui::BackupResult FirmwareBackend::backupResult() const {
    return backup_read_==BackupRead::Reading ? ui::BackupResult::ReadingModem : backup::lastResult();
}

void FirmwareBackend::cancelBackupRead() {
    // The KDF task still owns the secret until prepared() hands it back.
    if (backup_read_==BackupRead::Deriving) backup_read_=BackupRead::Cancelled;
    else if (backup_read_==BackupRead::Reading) {
        phone::cancelBackupRead();
        backup_read_=BackupRead::Idle;
        backup::cancel(ui::BackupResult::Idle);
    }
}

ui::BackupResult FirmwareBackend::requestBackup(bool restore,const std::string& current,
                                                 const std::string& archivePin) {
    using R=ui::BackupResult;
    if (checkpointFailed_ && !restore) return R::CheckpointError;
    if (backup::pending() || !backupAvailable()) return R::Busy;
    if (!restore && (!mesh::running() || mesh::client().status().state!=handheld::ServiceState::Running))
        return R::IoError;
    if (model_->status.battery_pct>=0 && model_->status.battery_pct<20) return R::LowBattery;
    if (!security::validPasscode(current) || !unlock(current)) return R::WrongCode;
    if (restore && !security::validPasscode(archivePin)) return R::InvalidArchive;
    const auto status=backup::prepare(restore,restore ? archivePin : current);
    backup_read_=!restore && status==R::Pending ? BackupRead::Deriving : BackupRead::Idle;
    return status;
}

void FirmwareBackend::pollBackup() {
    using R=ui::BackupResult;
    // The KDF may take seconds. Re-check the lock and all live operations
    // before acquiring the maintenance barrier, including a new phone call.
    const auto phase=backup_read_;
    backup_read_=BackupRead::Idle;
    if (phase==BackupRead::Cancelled) return backup::cancel(R::Idle);
    if (!backupAvailable(phase==BackupRead::Reading)) {
        if (phase==BackupRead::Reading) phone::cancelBackupRead();
        return backup::cancel(R::Busy);
    }
    if (!backup::restoring()) {
        if (phase==BackupRead::Reading) {
            if (model_->settings.radio_silence || millis()-backup_read_at_>=60000) {
                phone::cancelBackupRead();
                return backup::cancel(R::ModemError);
            }
            uint8_t level=CallVolume::unset;
            const auto outcome=phone::pollBackupRead(level);
            if (outcome==phone::ReadResult::Pending) {
                backup_read_=BackupRead::Reading;
                return;
            }
            if (outcome==phone::ReadResult::Busy || !backupAvailable()) return backup::cancel(R::Busy);
            if (outcome!=phone::ReadResult::Ready) return backup::cancel(R::ModemError);
            call_volume_.observedIdle(level);
        } else if (model_->settings.radio_silence) {
            // Even a read-only power-up can register on a network.
            if (!profiles::hasCache()) return backup::cancel(R::ModemError);
        } else {
            if (!phone::running()) return backup::cancel(R::ModemError);
            if (!phone::requestBackupRead()) return backup::cancel(R::Busy);
            backup_read_at_=millis();
            backup_read_=BackupRead::Reading;
            return;
        }
        if (!call_volume_.hasPreference() || profiles::state()==modem::ProfileState::Incomplete)
            return backup::cancel(R::ModemError);
    }
    const bool ready=!checkpointFailed_ && mesh::running() && mesh::client().status().state==handheld::ServiceState::Running;
    if (ready ? !checkpointForBackup() : !backup::restoring()) return backup::cancel(R::IoError);
    backup::setCheckpointReady(ready);
    if (!mesh::running()) return jacceRestartForBackup();
    if (!mesh::client().action(handheld::Operation::Restart,ready?"backup":"",
            ready?rrc_.backupGeneration():"",ready?rrc_.backupCursor():0,[this](const handheld::Result& r) {
        if (r.outcome==handheld::Outcome::Stale) return backup::cancel(ui::BackupResult::Busy);
        if (r.outcome!=handheld::Outcome::Ok) return backup::cancel(ui::BackupResult::IoError);
        // Once stopped, boot normally if an interlock changed. A new
        // phone or emergency call must always be allowed to finish first.
        if (!backupAvailable()) {
            backup::cancel(ui::BackupResult::Busy);
            if (!model_ || model_->call.state!=model::CallState::Idle || model_->call.preparing ||
                quiet_incoming_ || emergency_pending_ || emergency_queued_ || emergency_window_ ||
                !pending_sms_.empty() || fall_sms_client_ || !fall_sms_number_.empty() ||
                !jacceBackupAllowed()) return;
        }
        jacceRestartForBackup();
    })) backup::cancel(R::Busy);
}

bool FirmwareBackend::changePasscode(const std::string& current, const std::string& next) {
    if (backup::pending()) return false;
    return security::validPasscode(next) && unlock(current) && replacePasscode(next);
}
void FirmwareBackend::cachePasscode(const std::string& pin) {
    session_passcode_.clear();warm_unlock_=false;
    uint8_t key[32]{};
    auto* rng=entropy::global();
    if (rng && rng->fill(key,sizeof key)==entropy::Entropy::Status::Ok) session_passcode_.start(key,pin);
    warm_unlock_=session_passcode_.active();
    mbedtls_platform_zeroize(key,sizeof key);
}
bool FirmwareBackend::requestPasscode(ui::PasscodeAction action,const std::string& current,const std::string& next) {
    auto expected=ui::PasscodeResult::Idle;
    if (!auth_result_.compare_exchange_strong(expected,ui::PasscodeResult::Pending)) return false;
    usb_unlock_.begin(action==ui::PasscodeAction::Unlock && model_ ? model_->status.usb_session : 0);
    struct Work { FirmwareBackend* self; ui::PasscodeAction action; std::string current,next; };
    auto* work=new (std::nothrow) Work{this,action,current,next};
    auto wipe=[](std::string& value) { if (!value.empty()) mbedtls_platform_zeroize(value.data(),value.size()); };
    if (!work || xTaskCreate([](void* arg) {
        auto* w=static_cast<Work*>(arg); auto* self=w->self;
        const bool ok=w->action==ui::PasscodeAction::Enroll ? self->enrollPasscode(w->current) :
            w->action==ui::PasscodeAction::Unlock ? self->unlock(w->current) : self->changePasscode(w->current,w->next);
        if (!w->current.empty()) mbedtls_platform_zeroize(w->current.data(),w->current.size());
        if (!w->next.empty()) mbedtls_platform_zeroize(w->next.data(),w->next.size());
        delete w;
        self->auth_result_.store(ok?ui::PasscodeResult::Accepted:ui::PasscodeResult::Rejected);
        vTaskDelete(nullptr);
    }, "passcode",8192,work,tskIDLE_PRIORITY+1,nullptr)!=pdPASS) {
        if (work) { wipe(work->current); wipe(work->next); delete work; }
        auth_result_.store(ui::PasscodeResult::Idle); return false;
    }
    return true;
}
ui::PasscodeResult FirmwareBackend::takePasscodeResult() {
    auto result=auth_result_.load();
    if (result==ui::PasscodeResult::Accepted || result==ui::PasscodeResult::Rejected) {
        usb_unlock_.finish(millis(),result==ui::PasscodeResult::Accepted);
        auth_result_.store(ui::PasscodeResult::Idle);
    }
    return result;
}
void FirmwareBackend::locked() {
    cancelBackupRead();
    // Lock ends interactive setup and consumes any fresh PIN grant.
    // The chosen USB transport belongs to the physical cable session.
    usb_unlock_.begin(0);
    usbConfigStop();
    btBackground();
    if (model_ && model_->memo.phase != model::MemoState::Phase::Idle) stopMemo(false);
}

uint32_t FirmwareBackend::openConversation(model::Kind kind, const std::string& address, const std::string& title) {
    if (kind == model::Kind::Sms) {
        auto& c = smsConversation(address);
        if (!title.empty() && c.title == c.address) c.title = title;
        return c.id;
    }
    std::string hex;
    for (char ch : address)
        if (isxdigit(uint8_t(ch))) hex += char(tolower(uint8_t(ch)));
    auto& conv = lxmfConversation(hex, title.empty() && mesh::running() ? nameFor(hex) : title);
    if (!mesh::running() || hex.size() != 32) {
        conv.history_failed = true;
        conv.history_loading = false;
        return conv.id;
    }
    if (open_conv_ != conv.id || rrc_.roomOpen() ||
        mesh::client().historyWindow().mode() == handheld::history::HistoryWindow::Mode::Closed) {
        if (open_conv_ && open_conv_ != conv.id) messageHistory(open_conv_, HistoryAction::Close);
        rrc_.closeRoom();
        open_conv_ = conv.id;
        latest_preview_ = conv.messages.empty() ? model::Message{} : conv.messages.back();
        history_revision_ = history_status_revision_ = UINT32_MAX;
        seek_unread_ = conv.unread != 0;
        conv.history_loading = true;
        conv.history_failed = conv.history_older = conv.history_newer = conv.history_full = false;
        mesh::client().watchHistory(hex);
    }
    return conv.id;
}

bool FirmwareBackend::messageHistory(uint32_t id, HistoryAction action, uint32_t msg) {
    auto* conv = find(id);
    if (conv && conv->kind == model::Kind::Sms) return smsHistory(*conv, action, msg);
    if (!conv || conv->kind != model::Kind::Lxmf) return false;
    if (action == HistoryAction::Close) {
        if (id != open_conv_) return false;
        if (mesh::running() && !mesh::client().rrcHistory()) mesh::client().closeHistory();
        if ((conv->history_newer || conv->history_full) && latest_preview_.id)
            conv->messages.assign(1, std::move(latest_preview_));
        latest_preview_ = {};
        conv->history_loading = conv->history_full = conv->history_newer = conv->history_older = false;
        open_conv_ = 0;
        return true;
    }
    if (!mesh::running()) return false;
    if (action == HistoryAction::Retry) openConversation(conv->kind, conv->address, conv->title);
    if (id != open_conv_ || mesh::client().rrcHistory()) return false;
    auto& h = mesh::client().historyWindow();
    bool ok = false;
    switch (action) {
        case HistoryAction::Older: ok = h.older(); break;
        case HistoryAction::Newer: ok = h.newer(); break;
        case HistoryAction::Retry:
        case HistoryAction::Latest: ok = h.newest(); break;
        case HistoryAction::Back: ok = h.backToChat(); break;
        case HistoryAction::Full:
            for (size_t i = 0; i < h.spanCount(); ++i) {
                const auto* sp = h.span(i);
                if (sp && sp->counter * 2 + unsigned(sp->incoming()) == msg) {
                    ok = h.openFull(i);
                    break;
                }
            }
            break;
        case HistoryAction::Close: break;
        case HistoryAction::Open: break;
    }
    if (ok) {
        seek_unread_ = false;
        conv->history_loading = true;
        conv->history_failed = false;
        conv->history_full = h.mode() == handheld::history::HistoryWindow::Mode::Full;
    }
    return ok;
}

bool FirmwareBackend::sendMessage(uint32_t id, const std::string& text) {
    model::Conversation* conv = find(id);
    if (conv && conv->kind == model::Kind::Sms) {
        const auto refuse = [this](const char* reason) {
            model_->status.sms_error = reason;
            model_->status.last_error = reason;
            ui::shell::toast(TR("SMS not sent"), reason);
            return false;
        };
        const auto destination = text::mobileNumber(conv->address, true);
        if (conv->sms_sender_id || destination.empty()) return refuse(TR("Check the phone number."));
        if (model_->settings.radio_silence) return refuse(TR("Radio silence is active."));
        if (!model_->features.cellular || !model_->settings.voiceOn()) return refuse(TR("Voice and SMS off"));
        if (!phone::running()) return refuse(TR("Modem task unavailable"));
        if (!model_->status.onNetwork()) return refuse(TR("The modem is not registered"));
        model::Message msg;
        msg.id = 0x80000000u | next_msg_id_++;
        msg.outgoing = true;
        msg.text = text;
        msg.time = now();
        msg.via = model::Via::Cellular;
        msg.state = model::Delivery::Sending;
        const uint32_t client = next_sms_client_++;
        if (!phone::sendSms(destination, text, client)) return refuse(TR("Modem queue busy. Try again."));
        pending_sms_.push_back({client, conv->id, msg.id});
        trackSms(*conv, std::move(msg));
        return true;
    }
    if (!conv || conv->kind != model::Kind::Lxmf || !mesh::running()) {
        ui::shell::toast(TR("Message not sent."), TR("Mesh or recipient unavailable."));
        return false;
    }

    const auto accepted = mesh::client().action(handheld::Operation::Send, conv->address, text, 0,
        [this](const handheld::Result& r) {
            --pending_lxmf_;
            if (r.outcome != handheld::Outcome::Ok)
                ui::shell::toast(TR("Message not sent."), TR("Try again"));
        });
    if (!accepted) {
        ui::shell::toast(TR("Message not sent."), TR("Message too long or link busy."));
        return false;
    }
    ++pending_lxmf_;
    model::Message msg;
    msg.id = 0x80000000u | next_msg_id_++;
    msg.outgoing = true;
    msg.text = text;
    msg.time = now();
    msg.state = model::Delivery::Queued;
    conv->messages.push_back(std::move(msg));
    data_.request(net::DataPolicy::Reason::Send, millis());
    return true;
}

void FirmwareBackend::markRead(uint32_t id) {
    // SMS receipts are already durable when the in-memory count is cleared.
    if (auto* conv = find(id); conv && conv->kind == model::Kind::Sms) {
        const auto* preview = sms_index_.preview(id);
        if (!preview || !preview->unread()) conv->unread = 0;
    }
}

bool FirmwareBackend::markVisible(model::Conversation& conv, uint32_t firstId, uint32_t lastId) {
    if (conv.kind == model::Kind::Sms) {
        if (conv.id != sms_view_.conv || conv.history_loading || conv.history_failed || !conv.unread) return false;
        if (sms_read_error_at_ && uint32_t(millis() - sms_read_error_at_) < 5000) return false;
        uint32_t ids[SmsIndex::PageSize];
        size_t count = 0;
        bool inside = false, complete = false;
        for (const auto& msg : conv.messages) {
            if (msg.id == firstId) inside = true;
            if (!inside) continue;
            if (!msg.outgoing && !msg.direct_read) {
                if (!msg.sms_durable || msg.sms_unavailable || count == SmsIndex::PageSize) return false;
                ids[count++] = msg.id;
            }
            if (msg.id == lastId) { complete = true; break; }
        }
        if (!complete || !count) return false;
        if (!sms_index_.markVisible(conv.id, ids, count, phonejournal::markRead)) {
            sms_read_error_at_ = millis();
            ui::shell::toast(TR("Read status not saved"), TR("Try again"));
            return false;
        }
        sms_read_error_at_ = 0;
        sms_dirty_ = true;
        return ui::Backend::markVisible(conv, firstId, lastId);
    }
    if (!conv.unread || conv.history_loading || conv.history_failed ||
        conv.id != open_conv_ || !mesh::running() || read_pending_) return false;
    uint32_t first = 0, last = 0;
    for (const auto& msg : conv.messages) {
        if (msg.outgoing) continue;
        if (!first && msg.id != firstId) continue;
        if (msg.lxmf_preview || !msg.lxmf_counter || msg.lxmf_unavailable || msg.lxmf_more) return false;
        if (msg.id == firstId && msg.lxmf_unread) first = msg.lxmf_counter;
        if (msg.id == lastId && msg.lxmf_unread) { last = msg.lxmf_counter; break; }
    }
    if (!first || last < first) return false;
    // The conversation list remains authoritative until the write commits.
    read_pending_ = mesh::client().markReadRange(conv.address, first, last, [this](const handheld::Result& r) {
        read_pending_ = 0;
        if (r.outcome != handheld::Outcome::Ok || r.storageError != handheld::storage::Error::None) {
            history_status_revision_ = UINT32_MAX;
            ui::shell::toast(TR("Unread"), TR("Try again"));
        }
    });
    if (!read_pending_) ui::shell::toast(TR("Unread"), TR("Try again"));
    return read_pending_ != 0;
}

bool FirmwareBackend::desiredModem(const model::Settings& s) const {
    const bool authorized=emergency_pending_ && (!emergency_service_ ||
        (model_ && emergencyAllowed(*model_,emergency_number_)));
    return s.modemOn() || (!s.radio_silence&&(!fall_sms_number_.empty()||fall_sms_client_)) ||
           authorized || emergency_queued_ || emergency_window_;
}

void FirmwareBackend::btBackground(){btchat::backgroundSession();}
bool FirmwareBackend::btRetry(){return btchat::retry();}
void FirmwareBackend::btSession(bool on){const bool enabled=on&&model_&&model_->settings.bluetooth_on&&!model_->settings.radio_silence;pm::hold(pm::Hold::Bluetooth,enabled||btchat::initializing());btchat::session(enabled,model_?model_->settings.nameFor(model_->settings.bt_name):"jacceOS");}
bt::Phase FirmwareBackend::btPhase()const{return btchat::currentPhase();}
bt::Snapshot FirmwareBackend::btSnapshot()const{return btchat::snapshot();}
void FirmwareBackend::btConnect(const std::string& key){btchat::connect(key);}
void FirmwareBackend::btConfirm(bool yes){btchat::confirm(yes);}
void FirmwareBackend::btForget(const std::string& key){btchat::forget(key);}
void FirmwareBackend::btDisconnect(){btchat::disconnect();}
bool FirmwareBackend::btSend(const std::string& msg){return btchat::send(msg);}
std::vector<std::string> FirmwareBackend::btFiles(){
 std::vector<std::string> result;SharedSPILock lock(pdMS_TO_TICKS(100));
 if(!lock.locked()||SD.cardType()==CARD_NONE)return result;
 SD.mkdir("/jacce/bt-outbox");auto dir=SD.open("/jacce/bt-outbox");
 if(!dir||!dir.isDirectory())return result;
 for(auto f=dir.openNextFile();f&&result.size()<20;f=dir.openNextFile()){
   std::string n=f.name();auto j=n.find_last_of('/');if(j!=std::string::npos)n=n.substr(j+1);
   if(!f.isDirectory()&&bt::safeName(n)&&f.size()>0&&f.size()<=bt::fileLimit)result.push_back(n);
   f.close();
 }
 return result;
}
bool FirmwareBackend::btSendFile(const std::string& n){
 if(!bt::safeName(n))return false;std::string data;
 {SharedSPILock lock(pdMS_TO_TICKS(100));if(!lock.locked()||SD.cardType()==CARD_NONE)return false;
 auto f=SD.open(("/jacce/bt-outbox/"+n).c_str(),FILE_READ);
 if(!f||f.isDirectory()||!f.size()||f.size()>bt::fileLimit)return false;
 data.resize(f.size());if(f.read(reinterpret_cast<uint8_t*>(&data[0]),data.size())!=data.size())return false;}
 return btchat::sendFile(n,data);
}
bool FirmwareBackend::btSaveFile(){
 std::string n,data;if(!btchat::receivedFile(n,data)||!bt::safeName(n))return false;
 SharedSPILock lock(pdMS_TO_TICKS(100));if(!lock.locked()||SD.cardType()==CARD_NONE)return false;
 SD.mkdir("/jacce/bt-inbox");auto path="/jacce/bt-inbox/"+n;if(SD.exists(path.c_str()))return false;
 auto f=SD.open(path.c_str(),FILE_WRITE);if(!f)return false;
 auto wrote=f.write(reinterpret_cast<const uint8_t*>(data.data()),data.size());f.close();
 if(wrote!=data.size()){SD.remove(path.c_str());return false;}btchat::discardFile();return true;
}
void FirmwareBackend::btDiscardFile(){btchat::discardFile();}

bool FirmwareBackend::heldKey(char c)const{return ::jacceKeyHeld(c);}
games::HighScores FirmwareBackend::highScores(unsigned game) {
    games::HighScores t;
    if(game>=3)return t;
    Preferences p;
    if(!p.begin("jacce_scores",true))return t;
    const char key[]={char('0'+game),0};
    if(p.getBytesLength(key)==sizeof t && p.getBytes(key,&t,sizeof t)==sizeof t && t.valid())return t;
    return {};
}
bool FirmwareBackend::saveHighScores(unsigned game,const games::HighScores& t) {
    if(game>=3||!t.valid())return false;
    Preferences p;if(!p.begin("jacce_scores",false))return false;
    const char key[]={char('0'+game),0};
    return p.putBytes(key,&t,sizeof t)==sizeof t;
}
bool FirmwareBackend::retryModem() {
    if (!model_ || !phone::running() || !phone::off() || !ui::shell::ownerUnlocked() ||
        !model_->settings.modemOn() || model_->settings.radio_silence ||
        model_->status.modem!=model::ModemState::Off || model_->status.usb_storage ||
        model_->status.sim_busy || model_->status.tool_busy || model_->status.ussd_busy ||
        model_->call.state!=model::CallState::Idle || model_->call.preparing || quiet_incoming_ ||
        emergency_pending_ || emergency_queued_ || emergency_window_ ||
        !pending_sms_.empty() || !fall_sms_number_.empty() || fall_sms_client_ ||
        backup_read_!=BackupRead::Idle || backup::pending() || usbnet::mode() ||
        baseband::ota::state()==baseband::ota::State::Downloading || !phone::retryPower()) return false;
    // The preference already says ON. Recover this session without touching
    // the saved service policy or replaying the interrupted operation.
    applied_modem_power_=true;
    data_.afterTelephony();
    return true;
}

bool FirmwareBackend::toolAllowed(bool recover) const {
    if (field::run.isolate() || !model_ || !phone::running() || !ui::shell::ownerUnlocked() ||
        !model_->settings.modemOn() || model_->settings.radio_silence ||
        model_->call.state!=model::CallState::Idle || model_->call.preparing || quiet_incoming_ ||
        emergency_pending_ || emergency_queued_ || emergency_window_ ||
        !pending_sms_.empty() || !fall_sms_number_.empty() || fall_sms_client_ ||
        backup_read_!=BackupRead::Idle || backup::pending() ||
        profiles::state()==modem::ProfileState::Applying || usbnet::mode() ||
        baseband::ota::state()==baseband::ota::State::Downloading) return false;
    const auto& st=model_->status;
    using M=model::ModemState;
    // At boot the UI can still lack the model name. The owner verifies
    // CGMM, SIM identity and line state before sending a recovery command.
    if (recover && (st.modem_voltage_alarm || phone::off())) return false;
    if ((st.modem_model!="A7682E" && !(recover && st.modem_model.empty())) ||
        st.usb_storage || st.sim_lock || st.gauge_mv==0 ||
        (st.modem!=M::Registering && (recover ? st.modem!=M::Booting && st.modem!=M::Error : st.modem!=M::Idle)) ||
        st.ussd_busy || st.ussd_mode==1 || st.radio_ims=="RESTART" ||
        st.apn_request==model::Status::ApnRequest::Requested) return false;
    if (st.uplink==model::Uplink::Lte &&
        (networkPending() || utilityworker::networkActive() || ssh_waiting_ || sshworker::active() ||
         irc_waiting_ || ircworker::active() || pending_lxmf_ || model_->rrc.sending ||
         (mesh::running() && mesh::client().status().propagation.busy))) return false;
    return true;
}

void FirmwareBackend::finishTool(model::Status& st,bool ok,std::string result) {
    const bool visible=st.tool_id==phone::toolId(active_tool_) &&
        (active_tool_!=modem::SimAction::AtCommand || ui::shell::ownerUnlocked());
    wipeTool(tool_code_);
    tool_next_.clear();
    active_tool_=modem::SimAction::Info;
    tool_posted_=false;
    st.tool_busy=st.sim_busy=false;
    st.tool_ok=visible && ok;
    wipeTool(st.tool_text);
    if (visible) st.tool_text=std::move(result);
    else {
        st.tool_id=0;
        wipeTool(result);
    }
    data_.afterTelephony();
}

void FirmwareBackend::pollTool(model::Model& m,uint32_t now,std::vector<ui::Change>& out) {
    auto& st=m.status;
    if (st.tool_id==14 && !ui::shell::ownerUnlocked()) {
        // Do not republish a delayed console reply after an unlock.
        wipeTool(st.tool_text);
        st.tool_id=0;
        st.tool_ok=false;
    }
    if (!st.tool_busy) return;
    st.sim_busy=true;
    const auto id=phone::toolId(active_tool_);
    // An operator scan can require three long commands (detach, scan,
    // restore) plus read-back. Keep PPP down through the entire transaction.
    // A directed GSM selection may spend 120 s on COPS before the
    // verification reads. Do not release the network to PPP mid-request.
    const int32_t timeout=!tool_posted_ ? 20000 : id==12 ? 260000 : id==13 ? 195000 :
        active_tool_==modem::SimAction::RecoverNetwork ? 90000 : 45000;
    if (int32_t(now-sim_req_at_)>=timeout) {
        finishTool(st,false,tool_posted_ ? "LOCAL / modem timeout" : "LOCAL / radio busy");
    } else if (tool_posted_) return;
    else if (!toolAllowed()) finishTool(st,false,"LOCAL / request cancelled");
    else {
        if (st.pdp1=="CHECKING" || phone::configuring() || phone::dataStarting() ||
            !phone::toolLinkIdle() || datalink::closing() || datalink::state()==datalink::State::Up ||
            datalink::state()==datalink::State::Starting) return;
        // Rechecking authorization after asynchronous PPP teardown is
        // essential. A posted command is never resent on a timeout.
        tool_posted_=phone::simService(active_tool_,tool_code_,tool_next_);
        wipeTool(tool_code_);
        tool_next_.clear();
        if (tool_posted_) sim_req_at_=now;
        else finishTool(st,false,"LOCAL / request refused");
    }
    emitChange(out,ui::Change::Status);
}

bool FirmwareBackend::simService(modem::SimAction a,const std::string& code,const std::string& next){
    if(!model_||!model_->settings.modemOn()||model_->call.state!=model::CallState::Idle)return false;
    auto& st=model_->status;
    const bool recover=a==modem::SimAction::RecoverNetwork;
    if (st.modem == model::ModemState::Off || (!recover && st.modem == model::ModemState::Booting) ||
        st.modem == model::ModemState::NoSim) return false;
    if (st.tool_busy) return false;
    if (const auto id=phone::toolId(a)) {
        if (st.sim_busy || !phone::validTool(a,code,next) || !toolAllowed(recover)) return false;
        // Waiting for the regular tool-ready gate misses the brief startup
        // window on a modem losing its link during every registration.
        if (recover && !phone::simService(a,code,next)) return false;
        active_tool_=a;
        if (!recover) tool_code_=code;
        tool_next_=next;
        tool_posted_=recover;
        wipeTool(st.tool_text);
        st.tool_id=id;
        st.tool_ok=false;
        st.scan_rejoin_failed=false;
        st.sim_busy=st.tool_busy=true;
        sim_req_at_=millis();
        phone::setDataRecoveryAllowed(false);
        return true;
    }
    if ((a==modem::SimAction::Pin && st.sim_lock!=1) ||
        (a==modem::SimAction::Puk && st.sim_lock!=2)) return false;
    const bool apn = a == modem::SimAction::SetApn || a == modem::SimAction::AutoApn ||
                     a == modem::SimAction::PppIpv4;
    if (apn && (!ui::shell::ownerUnlocked() || st.modem_model != "A7682E" ||
        (st.modem != model::ModemState::Idle && st.modem != model::ModemState::Registering) ||
        st.apn_request == model::Status::ApnRequest::Requested || st.pdp1 == "CHECKING" ||
        st.radio_ims == "RESTART" || (a != modem::SimAction::AutoApn && st.pdp1 == "PROTECTED") ||
        st.sim_lock || st.ussd_busy || st.ussd_mode == 1 || st.gauge_mv == 0 ||
        emergency_pending_ || emergency_queued_ || emergency_window_ || model_->call.preparing ||
        !pending_sms_.empty() || !fall_sms_number_.empty() || fall_sms_client_ ||
        st.data == model::DataLink::Up || st.data == model::DataLink::Starting ||
        phone::dataStarting() || datalink::closing())) return false;
    if (a == modem::SimAction::EnableIms &&
        (st.modem_model != "A7682E" || st.ims_switch != 0 || st.ims_registered == 1 ||
         st.sim_lock || st.ussd_busy || !pending_sms_.empty() || st.gauge_mv == 0 ||
         st.data == model::DataLink::Up || st.data == model::DataLink::Starting)) return false;
    if (a == modem::SimAction::AutoNetwork &&
        (!st.forcedRadioMode() || st.sim_lock || st.ussd_busy || !pending_sms_.empty())) return false;
    const bool ussd=a==modem::SimAction::Ussd||a==modem::SimAction::Cancel;
    if (ussd && st.modem != model::ModemState::Idle) return false;
    if((ussd&&st.ussd_busy&&a!=modem::SimAction::Cancel)||(!ussd&&st.sim_busy))return false;
    if(!phone::simService(a,code,next))return false;
    if (apn) {
        st.apn_request = model::Status::ApnRequest::Requested;
        st.apn_error.clear();
    }
    if (a == modem::SimAction::EnableIms) st.ims_request = model::Status::ImsRequest::Requested;
    if (a == modem::SimAction::AutoNetwork) {
        st.auto_network = model::Status::AutoNetwork::Requested;
        st.auto_network_error.clear();
    }
    if(ussd){ussd_req_at_=millis();st.ussd_busy=true;st.ussd_mode=-1;st.ussd_text.clear();}
    else{sim_req_at_=millis();st.sim_busy=true;st.sim_result=0;}
    return true;
}
void FirmwareBackend::gameMusic(uint8_t code){jacceGameMusic(code&&!utilityworker::audioActive()&&!alarmBook.ring()&&model_&&!model_->settings.mute_audio&&!jacceMemoForeground()&&model_->call.state==model::CallState::Idle?code:0);}
void FirmwareBackend::gameSound(uint8_t code){if(code==0||(!alarmBook.ring()&&!utilityworker::audioActive()&&model_&&!model_->settings.mute_audio&&!jacceMemoForeground()&&model_->call.state==model::CallState::Idle)) ::jacceGameTone(code);}
void FirmwareBackend::resetSteps(){hal::motion::resetSteps();}
void FirmwareBackend::sendFallAlert(){
    if(!model_)return;auto& m=*model_;auto& cfg=m.settings;
    if(!cfg.fall_detection||cfg.radio_silence){m.motion.result="SOS blocked by settings";return;}
    const auto text=motion::message(cfg.display_name,mesh::lastFallFix());
    bool queued=false;
    if(cfg.fall_lxmf&&motion::validLxmf(cfg.emergency_lxmf)&&mesh::running()&&(m.loraTransmits()||cfg.wifiOn()||cfg.modemOn())){
        auto id=mesh::client().action(handheld::Operation::Send,cfg.emergency_lxmf,text,0,[this](const handheld::Result& r){
            --pending_lxmf_;
            Serial.printf("[sos] lxmf outcome %d\n",int(r.outcome));
        });
        if(id){++pending_lxmf_;queued=true;data_.request(net::DataPolicy::Reason::Send,millis());}
    }
    if(cfg.fall_sms&&net::validEmergencyContact(cfg.emergency_contact)&&m.features.cellular&&phone::running()&&fall_sms_number_.empty()&&!fall_sms_client_){
        fall_sms_number_=cfg.emergency_contact;fall_sms_text_=text;fall_sms_at_=millis();queued=true;
    }
    m.motion.result=queued?"SOS queued; delivery not confirmed":"SOS not queued";
}
void FirmwareBackend::pollFallSms(model::Model& m,uint32_t now_ms,std::vector<ui::Change>& out){
    if(fall_sms_number_.empty()&&!fall_sms_client_)return;
    if(m.settings.radio_silence||!m.settings.fall_detection||now_ms-fall_sms_at_>=90000){

        fall_sms_number_.clear();fall_sms_text_.clear();fall_sms_client_=0;
        m.motion.result="SOS SMS stopped / unconfirmed";emitChange(out, ui::Change::Motion);return;
    }
    if(fall_sms_number_.empty()||m.status.modem!=model::ModemState::Idle||m.call.state!=model::CallState::Idle)return;
    const auto id=next_sms_client_++;
    if(phone::sendSms(fall_sms_number_,fall_sms_text_,id)){
        auto& c=smsConversation(fall_sms_number_);model::Message msg;
        msg.id=0x80000000u|next_msg_id_++;msg.outgoing=true;msg.text=fall_sms_text_;msg.time=now();msg.via=model::Via::Cellular;msg.state=model::Delivery::Sending;
        pending_sms_.push_back({id,c.id,msg.id});trackSms(c,std::move(msg));
        fall_sms_client_=id;fall_sms_number_.clear();fall_sms_text_.clear();emitChange(out, ui::Change::Conversations);
    }
}
void FirmwareBackend::emergencyCall(const std::string& number) {
    if (!model_ || !emergencyAllowed(*model_,number)) {
        ui::shell::toast(TR("Call not dialled"),TR("Check the phone number."));
        return;
    }
    startEmergency(number,true);
}
void FirmwareBackend::emergencyContactCall() {
    if(model_ && model_->features.cellular && net::validEmergencyContact(model_->settings.emergency_contact))
        startEmergency(model_->settings.emergency_contact,false);
}
void FirmwareBackend::startEmergency(const std::string& number,bool service) {
    if (!model_ || !phone::running() || model_->call.state != model::CallState::Idle ||
        emergency_pending_ || emergency_queued_) {
        ui::shell::toast(TR("Cannot start call"),TR("Use another working phone if available."));return;
    }
    emergency_number_=number;
    emergency_service_=service;
    emergency_pending_=true;
    emergency_requested_at_=millis();
    model_->call=model::Call{};
    model_->call.state=model::CallState::Dialing;
    model_->call.number=number;
    model_->call.preparing=true;
}
void FirmwareBackend::pollEmergency(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out) {
    if (emergency_window_ && m.call.state == model::CallState::Idle &&
        uint32_t(now_ms - emergency_at_) >= kEmergencyCallbackMs) emergency_window_ = false;
    if (!emergency_pending_) return;
    // The keypad may have been confirmed after this frame's time sample.
    // Cancel a local code immediately if its SIM or network context changed.
    const bool invalid=emergency_service_ && !emergencyAllowed(m,emergency_number_);
    if (invalid || int32_t(now_ms - emergency_requested_at_) >= 60000) {
        emergency_pending_ = false;
        m.call = model::Call{};
        emitChange(out, ui::Change::Call);
        ui::shell::defer([invalid] {
            ui::shell::toast(TR("Call not dialled"),invalid ? TR("Use another working phone if available.") :
                TR("Modem start or registration timed out. Use another working phone."));
        });
        return;
    }
    const auto st = m.status.modem;
    if (phone::off() || st == model::ModemState::Off || st == model::ModemState::Booting) return;
    if (!emergency_service_ && st!=model::ModemState::Idle) return;
    const bool queued=emergency_service_ ? phone::dialEmergency(emergency_number_) : phone::dial(emergency_number_);
    if (queued) {
        emergency_pending_ = false;
        emergency_queued_ = true;
    }
}

void FirmwareBackend::dial(const std::string& number) {
    if (!model_ || model_->call.state != model::CallState::Idle) return;
    const auto refuse = [this](const char* reason) {
        model_->status.call_error = reason;
        model_->status.last_error = reason;
        ui::shell::toast(TR("Cannot call"), reason);
    };
    if (!model_->settings.voiceOn() || !model_->features.cellular) return refuse(TR("Voice and SMS off"));
    if (!phone::running()) return refuse(TR("Modem task unavailable"));
    if (!model_->status.onNetwork()) return refuse(TR("The modem is not registered"));
    const auto clean = text::mobileNumber(number, false);
    if (clean.empty() || modem::emergency::known(clean)) return refuse(TR("Check the phone number."));
    if (!phone::dial(clean)) refuse(TR("Modem queue busy. Try again."));
}
void FirmwareBackend::answer() {
    if (!model_ || model_->call.state != model::CallState::Incoming) return;
    if (phone::answer()) silenceAlert();
    else ui::shell::toast(TR("Cannot answer"), TR("Modem queue busy. Try again."));
}
void FirmwareBackend::hangUp() {
    if (!model_) return;
    if (emergency_pending_) {
        emergency_pending_ = false;
        model_->call = model::Call{};
        return;
    }
    if (phone::hangUp()) silenceAlert();
    else ui::shell::toast(TR("Cannot hang up"), TR("Modem queue busy. Try again."));
}
void FirmwareBackend::dtmf(char digit) {
    if (!phone::dtmf(digit)) ui::shell::toast(TR("Tone not sent"), TR("Modem queue busy. Try again."));
}
void FirmwareBackend::setMute(bool mute) {
    if (!phone::setMute(mute)) ui::shell::toast(TR("Microphone unchanged"), TR("Modem queue busy. Try again."));
}
void FirmwareBackend::setVolume(uint8_t step) {
    if (!phone::setVolume(step)) ui::shell::toast(TR("Volume unchanged"), TR("Modem queue busy. Try again."));
    else if (normalCallVolume()) call_volume_.requested(step);
}
bool FirmwareBackend::normalCallVolume() const {
    return model_ && model_->call.state != model::CallState::Idle && !model_->call.preparing &&
           !call_held_ && !emergency_pending_ && !emergency_queued_ && !emergency_window_ &&
           !modem::emergency::known(model_->call.number);
}
bool FirmwareBackend::syncCallVolume() {
    Preferences p;
    return p.begin(kUiNs, !call_volume_.dirty()) && call_volume_.sync(p);
}
void FirmwareBackend::markCallSeen(size_t index) {
    if (model_ && index < model_->call_log.size()) model_->call_log[index].seen = true;
}
void FirmwareBackend::acknowledgeWarning(uint32_t id) {
    if (!model_) return;
    for (auto& warning : model_->warnings) if (warning.id == id) warning.acknowledged = true;
}

namespace {
bool peerOf(const model::Conversation* c, uint8_t peer[16]) {
    return c && c->kind == model::Kind::Lxmf && c->address.size() == 32 &&
           handheld::storage::decodeHex(c->address.data(), c->address.size(), peer, 16);
}
}

void FirmwareBackend::startMemo(uint32_t conv) {
    if (!model_ || !model_->settings.mic) { ui::shell::toast(TR("Microphone disabled"), TR("Enable voice notes in Settings > Privacy.")); return; }
    uint8_t peer[16];
    if (!mesh::running() || !peerOf(find(conv), peer)) { ui::shell::toast(TR("Cannot record"), TR("Mesh or recipient unavailable.")); return; }
    if (!memo_begun_) {

        memo_ui_.begin(this, [](void* ctx, const handheld::memo::Command& cmd, uint32_t serial) {
            auto* self = static_cast<FirmwareBackend*>(ctx);
            return mesh::client().memoCommand(cmd, [self, serial](const handheld::Result& r) {
                self->memo_ui_.acknowledge(serial, r.outcome == handheld::Outcome::Ok ? handheld::memo::Code::Ok
                                                   : r.next ? handheld::memo::Code(r.next)
                                                            : handheld::memo::Code::Busy);
            }) != 0;
        });
        memo_begun_ = true;
    }
    memo_conv_ = conv;
    memo_ui_.open(peer);
    memo_goal_ = MemoGoal::Record;
}

void FirmwareBackend::stopMemo(bool send) {
    using C = handheld::memo::Ui::Choice;
    if (!memo_begun_) return;
    if (memoOffers(C::Stop)) memo_ui_.choose(C::Stop);
    memo_goal_ = send ? MemoGoal::Send : MemoGoal::Discard;
}

void FirmwareBackend::playMemo(uint32_t conv, uint32_t msg) {
    uint8_t peer[16];
    if (!memo_begun_ || !peerOf(find(conv), peer) || (msg & 0x80000000u)) return;
    memo_conv_ = conv;
    memo_ui_.toggleMessage(peer, msg / 2, (msg & 1) != 0);
}

void FirmwareBackend::announce() {
    if (!mesh::running()) return stub("rns", "announce");
    mesh::client().action(handheld::Operation::Announce, "", "", 0, [this](const handheld::Result& r) {
        if (r.outcome == handheld::Outcome::Ok && model_) model_->mesh.last_announce = now();
        Serial.printf("[rns] announce from UI: outcome %d\n", int(r.outcome));
    });
}
void FirmwareBackend::syncPropagation() {
    if (!mesh::running()) return stub("rns", "syncPropagation");
    if (model_ && model_->settings.lteData() != model::LteData::Off)
        data_.request(net::DataPolicy::Reason::Sync, millis());
    mesh::client().action(handheld::Operation::PropagationSync);
}

bool FirmwareBackend::importLockWallpaper() {

    auto data = std::unique_ptr<uint8_t[]>(new (std::nothrow) uint8_t[ui::wallpaper::fileSize]);
    auto decoded = std::unique_ptr<ui::wallpaper::Pixels>(new (std::nothrow) ui::wallpaper::Pixels);
    if (!data || !decoded) return false;
    {
        SharedSPILock lock(pdMS_TO_TICKS(100));
        if (!lock.locked() || SD.cardType()==CARD_NONE) return false;
        File file=SD.open(ui::wallpaper::path, FILE_READ);
        if (!file || file.isDirectory() || file.size()!=ui::wallpaper::fileSize) return false;
        if (file.read(data.get(),ui::wallpaper::fileSize)!=ui::wallpaper::fileSize) return false;
    }
    if (!ui::wallpaper::decode(data.get(),ui::wallpaper::fileSize,*decoded)) return false;
    wallpaper_=std::move(decoded);
    return true;
}

static void readSetting(Preferences& p, const char* key, std::string& dest, const char* fallback) {
    dest = p.getString(key, fallback).c_str();
}

bool FirmwareBackend::readSettings(model::Settings& st, bool boot) {
    Preferences p;
    bool hasDevice=false;
    const bool uiReady=p.begin(kUiNs,!boot);
    if (uiReady) {
        if (boot) usb_attempt_at_=millis();
        // The usb_mode key alone does not establish consent.
        // Require explicit confirmation for automatic data access.
        const auto mode=p.getUChar("usb_mode2",uint8_t(model::UsbMode::ChargeOnly));
        st.usb_default=mode<=uint8_t(model::UsbMode::ChargeOnly) ? model::UsbMode(mode) : model::UsbMode::ChargeOnly;
        st.usb_timeout=p.getUChar("usb_seconds",10);
        if (st.usb_timeout>120) st.usb_timeout=10;
        const auto method=p.isKey("usb_auth")?p.getUChar("usb_auth",0xff):0;
        st.usb_auth=method>2 ? model::UsbAuth::Passcode : model::UsbAuth(method);
        st.language=i18n::valid(p.getUChar("language",0));
        if (boot) i18n::select(st.language);
        const auto preview=p.getUChar("preview", uint8_t(st.lock_preview));
        st.lock_preview=preview<=uint8_t(model::LockPreview::Full)
            ? model::LockPreview(preview) : model::LockPreview::Hidden;
        st.lora_power=p.getBool("lora_power",true);st.gnss_on=p.getBool("gnss_on",true);
        st.mute_audio=p.getBool("mute_audio",false);
        st.display_inverted=p.getBool("invert",false);
        st.audio_volume=jacce::audio::volumeClamp(p.getUChar("audio_vol",100));
        if (boot) call_volume_.load(p);
        st.banners = p.getBool("banners", st.banners);
        st.auto_lock_s = p.getUShort("autolock", st.auto_lock_s);
        if (!st.auto_lock_s || st.auto_lock_s > 300) st.auto_lock_s = 60;
        st.custom_wallpaper = p.getBool("wallpaper", false);
        st.builtin_wallpaper = p.getUChar("wallpaper_id",0);
        if (st.builtin_wallpaper>2) st.builtin_wallpaper=0;
        st.bluetooth_on=p.getBool("bt_on",false);
        st.show_shortcuts=p.getBool("shortcut_badge",true);
        st.font_pack=p.getUChar("font_pack",0);
        if (st.font_pack>3) st.font_pack=0;
        st.font_size=p.getUChar("font_size",1);
        if(st.font_size>2)st.font_size=1;
        st.touch_feedback=p.getBool("touch_click",true);st.key_sound=p.getBool("key_sound",true);
        st.ntp_enabled=p.getBool("ntp_on",true);
        readSetting(p, "ntp_host", st.ntp_server, "pool.ntp.org");
        if(!net::validNtpServer(st.ntp_server))st.ntp_server="pool.ntp.org";
        readSetting(p, "sos_contact", st.emergency_contact, "");
        if(!net::validEmergencyContact(st.emergency_contact))st.emergency_contact.clear();
        st.energy_profile = power::profileFromStorage(p.getUChar("energy", uint8_t(model::EnergyProfile::Balanced)));
        st.lte_watchdog = p.getUChar("lte_watch", 1);
        if (st.lte_watchdog > 2) st.lte_watchdog = 0;
        st.power_log = p.getBool("power_log", false);
        st.vibration_on = p.getBool("vibration", true);
        st.step_counter=p.getBool("steps_on",true);st.motion_wake=p.getBool("motion_wake",true);
        st.fall_detection=p.getBool("fall_on",false);st.fall_sms=p.getBool("fall_sms",true);st.fall_lxmf=p.getBool("fall_lxmf",true);
        readSetting(p, "sos_lxmf", st.emergency_lxmf, "");if(!motion::validLxmf(st.emergency_lxmf))st.emergency_lxmf.clear();
        st.side_action=p.getUChar("side_action",0);
        if(st.side_action>2)st.side_action=0;
        st.frontlight = p.getUChar("front", st.frontlight);
        st.kbd_backlight = p.getBool("kbdlight", st.kbd_backlight);
        st.voice_destination=p.getUChar("voice_dest",0);
        if(st.voice_destination>2)st.voice_destination=0;
        st.mic = p.getBool("mic", st.mic);
        st.radio_silence = p.getBool("silence", st.radio_silence);
        st.lte_data = model::LteData(p.getUChar("ltedata", uint8_t(st.lte_data)) % 3);
        st.lte_sync_min = p.getUShort("ltesync", st.lte_sync_min);
        for (int i = 0; i < 3; ++i) {
            const char key[4] = {'t', 'k', char('0' + i), 0};
            const uint8_t a = p.getUChar(key, uint8_t(st.touch_keys[i]));
            if (a < model::kKeyActionCount) st.touch_keys[i] = model::KeyAction(a);
        }
        st.wifi_on = p.getBool("wifi", st.wifi_on);
        st.modem_power = p.getBool("modem", st.modem_power);
        st.lte_voice = p.getBool("ltevoice", true);
        st.lte_data_preference = model::LteData(p.getUChar("ltelast", uint8_t(model::LteData::OnDemand)));
        st.normalizeLte();
        if (boot) applied_modem_power_ = st.modemOn();
        st.lora_tx = p.getBool("loratx", true);
        st.uplink_priority = model::UplinkPriority(p.getUChar("uplink", uint8_t(st.uplink_priority)) % 4);
        st.lora_external_antenna = p.getBool("loraext", st.lora_external_antenna);
        p.end();
    }
    if (boot) jacceLoraAntenna(st.lora_external_antenna);

    const bool wifiReady=p.begin("jacce_wifi",!boot);
    if (wifiReady) {
        const uint8_t n = std::min<uint8_t>(p.getUChar("n", 0), 8);
        st.wifi_networks.clear();
        for (uint8_t i = 0; i < n; ++i) {
            char ks[4] = {'s', char('0' + i), 0}, kp[4] = {'p', char('0' + i), 0};
            model::WifiNetwork w;
            readSetting(p, ks, w.ssid, "");
            readSetting(p, kp, w.password, "");
            char key[3]={0,char('0'+i),0};
            key[0]='m';w.ip.manual=p.getBool(key,false);
            key[0]='a';readSetting(p, key, w.ip.address, "");
            key[0]='b';readSetting(p, key, w.ip.mask, "");
            key[0]='g';readSetting(p, key, w.ip.gateway, "");
            key[0]='d';readSetting(p, key, w.ip.dns, "");
            key[0]='e';readSetting(p, key, w.ip.dns2, "");
            if(!w.ip.valid())w.ip={};
            if (!w.ssid.empty()) st.wifi_networks.push_back(w);
        }
        p.end();
    }
    const bool namesReady=p.begin(kUiNs,true);
    if (namesReady) {
        hasDevice=p.isKey("dev_name");
        if(hasDevice)readSetting(p, "dev_name", st.display_name, "jacceOS");
        readSetting(p, "lxmf_name", st.lxmf_name, "");
        readSetting(p, "rrc_hub", st.rrc_hub, "");
        if(!ui::usbconfig::hex(st.rrc_hub,32))st.rrc_hub.clear();
        else if (boot && mesh::running() && mesh::needsRrcImport()) rrc_provision_.start(st.rrc_hub, millis());
        if (boot) rrc_name_migrate_=!p.isKey("rrc_name");
        readSetting(p, "rrc_name", st.rrc_name, "");
        readSetting(p, "bt_name", st.bt_name, "");
        readSetting(p, "espnow_name", st.espnow_name, "");p.end();
    }
    const auto ns = mesh::netSettings();
    st.hub_host = ns.hub_host;
    if (ns.hub_port) st.hub_port = ns.hub_port;
    st.lora_ifac = {ns.lora_ifac_name, ns.lora_ifac_pass};
    st.hub_ifac = {ns.hub_ifac_name, ns.hub_ifac_pass};
    st.stamps_enforced = ns.stamps_enforced;
    st.ratchets_enforced = ns.ratchets_enforced;
    st.gravity_lora = ns.gravity_lora;
    st.gravity_wifi = ns.gravity_wifi;
    st.gravity_lte = ns.gravity_lte;
    if (mesh::running()) {
        const auto& u = boot ? mesh::client().config.settings() : mesh::client().committed().settings();
        if (!hasDevice&&u.displayName.length()) st.display_name = u.displayName.c_str();
        st.lora_tx_power_dbm = u.loraTxPower;
        st.announce_min = u.announceInterval;
        st.propagation = u.propagation.enabled;
        st.timezone_idx = u.timezoneSet ? u.timezoneIdx : 10;
    }
    auto& deviceName = st.display_name;
    // Normalize only the implicit default. An explicit name is user data.
    if (!hasDevice && deviceName=="JacceOS") deviceName[0]='j';
    return uiReady && wifiReady && namesReady;
}

void FirmwareBackend::loadSettings(model::Model& m) {
    readSettings(m.settings,true);
    data_.setInterval(m.settings.lte_sync_min, millis());
    sync_min_ = m.settings.lte_sync_min;
    audio::setMasterVolume(m.settings.mute_audio?0:m.settings.audio_volume);

    setFrontlight(0);
}

void FirmwareBackend::setMasterVolume(uint8_t percent) {
    if (!model_) return;
    percent=jacce::audio::volumeClamp(percent);
    Preferences p;
    if (p.begin(kUiNs,false)) { p.putUChar("audio_vol",percent); if(model_->settings.mute_audio) p.putBool("mute_audio",false); p.end(); }
    model_->settings.audio_volume=percent;
    model_->settings.mute_audio=false;
    audio::setMasterVolume(percent);
}

void FirmwareBackend::saveSettings(const model::Settings& s) {
    powerlog::enable(s.power_log);
    jacceVibrationEnabled(s.vibration_on);
    if (!s.vibration_on && alert_vibration_) {
        alert_vibration_ = false;
        alert_active_ = alert_audio_;
        if (!alarm_owns_) pm::hold(pm::Hold::Alert, false);
    }
    audio::setMasterVolume(alarmBook.ring()?std::max<uint8_t>(75,s.audio_volume):s.mute_audio?0:s.audio_volume);
    Preferences p;
    if (p.begin(kUiNs, false)) {
        p.putUChar("usb_mode2",uint8_t(s.usb_default));
        p.putUChar("usb_seconds",s.usb_timeout);
        p.putString("dev_name",s.display_name.c_str());
        p.putString("lxmf_name",s.lxmf_name.c_str());if(!rrc_name_migrate_)p.putString("rrc_name",s.rrc_name.c_str());
        p.putString("bt_name",s.bt_name.c_str());p.putString("espnow_name",s.espnow_name.c_str());
        p.putUChar("language",static_cast<uint8_t>(i18n::valid(static_cast<uint8_t>(s.language))));
        // The temporary privacy mask at boot is not the owner's preference.
        if (previewAfterUnlock_==model::LockPreview::Hidden)
            p.putUChar("preview", uint8_t(s.lock_preview));
        p.putBool("banners", s.banners);
        p.putBool("mute_audio",s.mute_audio);
        p.putBool("invert",s.display_inverted);
        p.putUChar("audio_vol",jacce::audio::volumeClamp(s.audio_volume));
        p.putBool("lora_power",s.lora_power);p.putBool("gnss_on",s.gnss_on);
        p.putUShort("autolock", s.auto_lock_s);
        p.putBool("wallpaper", s.custom_wallpaper);
        p.putUChar("wallpaper_id",s.builtin_wallpaper<3?s.builtin_wallpaper:0);
        p.putBool("bt_on",s.bluetooth_on);
        p.putBool("shortcut_badge",s.show_shortcuts);
        p.putUChar("font_pack",s.font_pack<4?s.font_pack:0);
        p.putUChar("font_size",s.font_size<3?s.font_size:1);
        p.putBool("touch_click",s.touch_feedback);p.putBool("key_sound",s.key_sound);
        p.putBool("ntp_on",s.ntp_enabled);
        p.putString("ntp_host",net::validNtpServer(s.ntp_server)?s.ntp_server.c_str():"pool.ntp.org");
        p.putString("sos_contact",net::validEmergencyContact(s.emergency_contact)?s.emergency_contact.c_str():"");
        p.putUChar("energy", uint8_t(s.energy_profile));
        p.putUChar("lte_watch", s.lte_watchdog);
        p.putBool("power_log", s.power_log);
        p.putBool("vibration", s.vibration_on);
        p.putBool("steps_on",s.step_counter);p.putBool("motion_wake",s.motion_wake);p.putBool("fall_on",s.fall_detection);
        p.putBool("fall_sms",s.fall_sms);p.putBool("fall_lxmf",s.fall_lxmf);
        p.putString("sos_lxmf",motion::validLxmf(s.emergency_lxmf)?s.emergency_lxmf.c_str():"");
        p.putUChar("side_action",s.side_action<=2?s.side_action:0);
        p.putUChar("front", s.frontlight);
        p.putBool("kbdlight", s.kbd_backlight);
        p.putBool("mic", s.mic);p.putUChar("voice_dest",s.voice_destination);
        p.putBool("silence", s.radio_silence);
        p.putUChar("ltedata", uint8_t(s.lte_data));
        p.putUChar("ltelast", uint8_t(s.lte_data_preference));
        p.putBool("ltevoice", s.lte_voice);
        p.putUShort("ltesync", s.lte_sync_min);
        for (int i = 0; i < 3; ++i) {
            const char key[4] = {'t', 'k', char('0' + i), 0};
            p.putUChar(key, uint8_t(s.touch_keys[i]));
        }
        p.putBool("wifi", s.wifi_on);
        p.putBool("modem", s.modem_power);
        p.putBool("loratx", s.lora_tx);
        p.putUChar("uplink", uint8_t(s.uplink_priority));
        p.putBool("loraext", s.lora_external_antenna);
        p.end();
    }
    jacceLoraAntenna(s.lora_external_antenna);
    if (p.begin("jacce_wifi", false)) {
        const uint8_t n = uint8_t(std::min<size_t>(s.wifi_networks.size(), 8));
        for (uint8_t i = 0; i < 8; ++i) {
            char ks[4] = {'s', char('0' + i), 0}, kp[4] = {'p', char('0' + i), 0};
            p.putString(ks, i < n ? s.wifi_networks[i].ssid.c_str() : "");
            p.putString(kp, i < n ? s.wifi_networks[i].password.c_str() : "");
            const net::IPv4Config ip=i<n?s.wifi_networks[i].ip:net::IPv4Config{};
            char key[3]={0,char('0'+i),0};
            key[0]='m';p.putBool(key,ip.manual&&ip.valid());
            key[0]='a';p.putString(key,ip.address.c_str());
            key[0]='b';p.putString(key,ip.mask.c_str());
            key[0]='g';p.putString(key,ip.gateway.c_str());
            key[0]='d';p.putString(key,ip.dns.c_str());
            key[0]='e';p.putString(key,ip.dns2.c_str());
        }
        p.putUChar("n", n);
        p.end();
    }
    if(s.mute_audio){jacceGameMusic(0);jacceStopAlertAudio();alert_audio_=false;}
    wifi_nets_dirty_ = true;
    lights.set(lighting_awake_ ? s.frontlight : 0, lighting_awake_ && s.kbd_backlight, millis());
    mesh::setRadioAvailability(s.lora_power,s.gnss_on);
    mesh::setLoraTxAllowed(s.loraTransmits());
    if(!s.bluetooth_on||s.radio_silence)btSession(false);

    mesh::NetSettings ns;
    ns.hub_host = s.hub_host;
    // An empty host keeps transport disabled even if a port was configured.
    ns.hub_port = s.hub_host.empty() && s.hub_port==4242 ? 0 : s.hub_port;
    ns.lora_ifac_name = s.lora_ifac.network;
    ns.lora_ifac_pass = s.lora_ifac.passphrase;
    ns.hub_ifac_name = s.hub_ifac.network;
    ns.hub_ifac_pass = s.hub_ifac.passphrase;
    ns.stamps_enforced = s.stamps_enforced;
    ns.ratchets_enforced = s.ratchets_enforced;
    ns.gravity_lora = s.gravity_lora;
    ns.gravity_wifi = s.gravity_wifi;
    ns.gravity_lte = s.gravity_lte;
    if (mesh::running() && ns != mesh::netSettings()) mesh::setNetSettings(ns);
    if (phone::running() && model_ && desiredModem(s) != applied_modem_power_) {
        if (phone::setPower(desiredModem(s))) applied_modem_power_ = desiredModem(s);
        else ui::shell::toast(TR("Modem not changed"), TR("Request queue busy. Try again."));
    }
    if (!mesh::running()) return;

    auto& c = mesh::client();
    auto& u = c.config.settings();
    const String name = s.nameFor(s.lxmf_name).c_str();

    const uint16_t announce = handheld::announce::normalizeMinutes(s.announce_min);
    const bool changed = u.displayName != name || u.loraTxPower != s.lora_tx_power_dbm ||
                         u.announceInterval != announce || u.propagation.enabled != s.propagation ||
                         u.timezoneIdx != s.timezone_idx || !u.timezoneSet;
    if (!changed) return;
    if (s.timezone_idx < TIMEZONE_COUNT) {
        u.timezoneIdx = s.timezone_idx;
        u.timezoneSet = true;
        setenv("TZ", TIMEZONE_TABLE[s.timezone_idx].posixTZ, 1);
        tzset();
    }
    u.displayName = name;
    u.loraTxPower = s.lora_tx_power_dbm;
    u.announceInterval = announce;
    u.propagation.enabled = s.propagation;
    u.propagation.selection = handheld::propagation::Selection::Auto;
    c.applySettings([](const handheld::Result& r) {
        Serial.printf("[cfg] settings applied: outcome %d\n", int(r.outcome));
    });
}

void FirmwareBackend::saveContact(const model::Contact& ct) {
    if (model_) {
        JsonDocument doc;
        if (backupstate::encodeContacts(model_->contacts,doc) && measureJson(doc) <= 16384) {
            String record; serializeJson(doc, record);
            Preferences p;
            if (p.begin("jacce_phone", false)) {
                if (!p.putString("contacts", record)) ui::shell::toast(TR("Contact not saved"), TR("Storage write failed."));
                p.end();
            } else ui::shell::toast(TR("Contact not saved"), TR("Storage unavailable."));
        } else ui::shell::toast(TR("Contact not saved"), TR("Phone contact storage limit reached."));
    }
    if (ct.lxmf.size()==32 && (!mesh::running() || !mesh::client().nodes.addManualContact(ct.lxmf,ct.name)))
        ui::shell::toast(TR("Contact not saved"),TR("Storage unavailable."));
}

FirmwareBackend::BasebandState FirmwareBackend::basebandState() const {
    if (usbnet::mode()) return BasebandState::Tethering;
    using State = baseband::ota::State;
    switch (baseband::ota::state()) {
        case State::Idle: return BasebandState::Idle;
        case State::Downloading: return BasebandState::Downloading;
        case State::Ready: return BasebandState::Ready;
        case State::Manifest: return BasebandState::Manifest;
        case State::Clock: return BasebandState::Clock;
        case State::Network: return BasebandState::Network;
        case State::Storage: return BasebandState::Storage;
        case State::Digest: return BasebandState::Digest;
        case State::Memory: return BasebandState::Memory;
    }
    return BasebandState::Idle;
}

std::string FirmwareBackend::basebandTarget() const { return baseband::ota::target(); }

uint32_t FirmwareBackend::modemAbilities(bool known) const {
    return known ? phone::nativeAudio.probed.load() : phone::nativeAudio.capabilities.load();
}
bool FirmwareBackend::basebandDownload(bool local) {
    if (!model_ || !ui::shell::ownerUnlocked() || usbnet::mode() || model_->settings.radio_silence ||
        !model_->settings.modemOn() || !phone::running() || model_->call.state!=model::CallState::Idle ||
        model_->call.preparing || emergency_pending_ || emergency_queued_ || emergency_window_ ||
        !pending_sms_.empty()) return false;
    const auto& st = model_->status;
    if (st.modem_model!="A7682E" || st.sim_busy || st.ussd_busy || st.ussd_mode==1 ||
        st.pdp1=="CHECKING" || st.radio_ims=="RESTART" || st.modem==model::ModemState::Off ||
        st.modem==model::ModemState::Booting) return false;
    if (local) return st.storage_ok && !st.usb_storage && baseband::ota::start(st.baseband,"");
    if (st.uplink==model::Uplink::None) return false;
    auto* nif = st.uplink==model::Uplink::Wifi ? reinterpret_cast<esp_netif_t*>(wifi::netif()) :
                                              reinterpret_cast<esp_netif_t*>(datalink::pppNetif());
    char name[8]{};
    return nif && esp_netif_get_default_netif()==nif &&
           esp_netif_get_netif_impl_name(nif,name)==ESP_OK && name[0] &&
           baseband::ota::start(st.baseband,name);
}

bool FirmwareBackend::basebandService(bool staged) {
    if (!toolAllowed(false) || (staged && baseband::ota::state()!=baseband::ota::State::Ready))
        return false;
    const auto& st = model_->status;
    if (st.sim_busy || st.modem_voltage_alarm || st.pdp1=="CHECKING" ||
        st.data == model::DataLink::Up || st.data == model::DataLink::Starting ||
        phone::dataStarting() || st.tool_busy || phone::networkCommandPending() ||
        utilityworker::active() || usb_config_.phase!=ui::usbconfig::Phase::Idle ||
        (!staged && !serialReady()) || jacceUsbStatus(true)!=1) return false;
    return jacceRequestService(staged);
}

FirmwareBackend::UsbShare FirmwareBackend::usbShareStatus() const {
    return UsbShare(uint8_t(usbnet::status()));
}
bool FirmwareBackend::usbShare(uint8_t mode) {
    if (!model_ || !ui::shell::ownerUnlocked() || model_->call.state!=model::CallState::Idle ||
        model_->call.preparing || emergency_pending_ || emergency_queued_ || emergency_window_ ||
        !pending_sms_.empty() || model_->status.ussd_busy || model_->status.sim_busy ||
        baseband::ota::state()==baseband::ota::State::Downloading) return false;
    if (mode==usbnet::Off && usbnet::mode()) {
        usbnet::stop();
        restart();
        return true;
    }
    if (model_->settings.radio_silence || !model_->settings.modemOn() ||
        model_->settings.lteData()==model::LteData::Off ||
        model_->status.uplink!=model::Uplink::Lte || jacceUsbStatus(false)!=1) return false;
    usb_cable_check_=millis()+1000;
    closeSerial();
    return usbnet::start(mode);
}
void FirmwareBackend::restart() {
    ircStop();
    usbnet::stop();
    sshStop();
    updateUsage(millis(),true);
    utilityworker::stop();
    stopAlert(true);
    refreshCheckpoint();
    jacceShutdown(false, !mesh::running());
    if (mesh::running())
        mesh::client().action(handheld::Operation::Restart, "", "", 0, [](const handheld::Result& r) {
            Serial.printf("[pwr] mesh quiesced for restart: outcome %d\n", int(r.outcome));
            jacceShutdown(false, true);
        });
}
void FirmwareBackend::powerOff() {
    if(utilityworker::recording()&&(rec::phase==calls::Phase::Recording||rec::phase==calls::Phase::Preparing||rec::phase==calls::Phase::Saving)){
        utilityStop(2);ui::shell::powerOffFailed(TR("Saving..."));return;
    }
    ircStop();
    sshStop();
    updateUsage(millis(),true);
    utilityworker::stop();
    stopAlert(true);

    const int usb=jacceUsbStatus(true);
    if (usb!=0) {
        Serial.println(usb>0?"[pwr] power off refused: USB connected":"[pwr] power off refused: charger unreadable");
        ui::shell::powerOffFailed(usb>0?TR("USB is connected. Unplug it, then power off."):TR("Charger status unavailable. Power off aborted."));
        return;
    }
    refreshCheckpoint();
    jacceShutdown(true, !mesh::running());
    if (mesh::running())
        mesh::client().action(handheld::Operation::PowerOff, "", "", 0, [](const handheld::Result& r) {
            Serial.printf("[pwr] mesh quiesced for power off: outcome %d\n", int(r.outcome));
            jacceShutdown(true, true);
        });
}

void FirmwareBackend::loadNotifications(){
 Preferences p;if(!p.begin("jacce_alerts",false))return;
 auto& all=notificationProfiles();
 for(unsigned i=0;i<notify::count;++i){char k[8];snprintf(k,sizeof k,"e%u",i);notify::Profile v;
  if(p.getBytesLength(k)==sizeof v&&p.getBytes(k,&v,sizeof v)==sizeof v&&v.valid())all.events[i]=v;}
 for(unsigned i=0;i<notify::maxRooms;++i){char k[8];snprintf(k,sizeof k,"r%u",i);notify::Room v;
  if(p.getBytesLength(k)==sizeof v&&p.getBytes(k,&v,sizeof v)==sizeof v&&!v.hub[32]&&!v.name[64]&&v.profile.valid()&&notify::validRoomKey(v.hub,v.name))all.rooms[i]=v;}
}
bool FirmwareBackend::saveNotifications(const notify::Profiles& all){
 if(!all.valid())return false;
 Preferences p;if(!p.begin("jacce_alerts",false))return false;
 for(unsigned i=0;i<notify::count;++i){
  char k[8];snprintf(k,sizeof k,"e%u",i);
  notify::Profile old=notify::defaults(i);
  if(p.getBytesLength(k)==sizeof old)p.getBytes(k,&old,sizeof old);
  if(std::memcmp(&old,&all.events[i],sizeof old)&&p.putBytes(k,&all.events[i],sizeof old)!=sizeof old)return false;
 }
 for(unsigned i=0;i<notify::maxRooms;++i){
  char k[8];snprintf(k,sizeof k,"r%u",i);notify::Room old{};
  if(p.getBytesLength(k)==sizeof old)p.getBytes(k,&old,sizeof old);
  if(std::memcmp(&old,&all.rooms[i],sizeof old)){
    if(!all.rooms[i].hub[0]){if(p.isKey(k)&&!p.remove(k))return false;}
    else if(p.putBytes(k,&all.rooms[i],sizeof old)!=sizeof old)return false;
  }
 }return true;
}
std::vector<std::string> FirmwareBackend::ringtoneFiles(){
 std::vector<std::string> files;SharedSPILock lock(pdMS_TO_TICKS(100));
 if(!lock.locked()||SD.cardType()==CARD_NONE)return files;
 File dir=SD.open("/jacce/ringtones");if(!dir||!dir.isDirectory())return files;
 for(unsigned inspected=0;inspected<64&&files.size()<20;++inspected){
  File f=dir.openNextFile();if(!f)break;
  std::string name=f.name();auto slash=name.find_last_of('/');if(slash!=std::string::npos)name.erase(0,slash+1);
  if(!f.isDirectory()&&notify::wavName(name.c_str())&&f.size()<=16*1024*1024){
    notify::Wav info;
    if(notify::wavHeader(uint32_t(f.size()),[&](uint32_t at,uint8_t* b,size_t n){return f.seek(at)&&f.read(b,n)==n;},info))files.push_back(name);
  }
  f.close();
 }dir.close();std::sort(files.begin(),files.end());return files;
}
void FirmwareBackend::loadAlarms(){
 Preferences p;alarm::Book saved;
 if(p.begin("jacce_alarm",false)&&p.getBytesLength("book")==sizeof(saved)&&p.getBytes("book",&saved,sizeof saved)==sizeof(saved)&&saved.valid())alarmBook=saved;
}
bool FirmwareBackend::persistAlarms(const alarm::Book& b){
 Preferences p;return b.valid()&&p.begin("jacce_alarm",false)&&p.putBytes("book",&b,sizeof b)==sizeof b;
}
void FirmwareBackend::alarmAudio(bool ring){
 if(!model_)return;
 const auto now=millis();
 if(!ring){
  if(!alarm_owns_)return;
  alarm_owns_=false;
  if(utilityworker::alarmPlaying())utilityworker::stop(5);
  jacceStopAlertAudio();jacceAlertVibration(false);pm::hold(pm::Hold::Alert,false);
  audio::setMasterVolume(model_->settings.mute_audio?0:model_->settings.audio_volume);
  return;
 }
 if(!alarm_owns_){
  stopAlert(true);ringing_=false;stopMedia();jacceGameMusic(0);jacceGameTone(0);
  if(model_->memo.phase!=model::MemoState::Phase::Idle)stopMemo(false);
  alarm_owns_=true;alarm_file_=false;alarm_fallback_=false;alarm_retry_=now;alarm_vib_at_=now;alarm_haptic_=false;
  audio::setMasterVolume(std::max<uint8_t>(75,model_->settings.audio_volume));
  pm::hold(pm::Hold::Alert,true);
  Serial.println("[alarm] due; preempting local audio");
 }
 const auto& a=alarmBook.entries[alarmBook.active];

 const bool call=model_->call.state!=model::CallState::Idle&&model_->call.state!=model::CallState::Incoming;
 const bool vib=model_->settings.vibration_on && (now-alarm_vib_at_)%1800<300;
 if(vib!=alarm_haptic_){alarm_haptic_=vib;jacceAlertVibration(vib);}
 if(call){if(utilityworker::alarmPlaying())utilityworker::stop(5);if(jacceAlertAudioPlaying())jacceStopAlertAudio();alarm_file_=false;return;}
 if(utilityworker::alarmPlaying()&&now-utilityworker::lastAudioProgress()>5000){alarm_fallback_=true;utilityworker::stop(5);}
 if(utilityworker::audioActive()||jacceAlertAudioPlaying())return;
 if(alarm_file_){if(utilityworker::status(5)!=2||utilityworker::lastAudioProgress()==alarm_file_started_)alarm_fallback_=true;alarm_file_=false;}
 if(int32_t(now-alarm_retry_)<0)return;
 alarm_retry_=now+250;
 if(a.path[0]&&!alarm_fallback_){
  alarm_file_=utilityworker::start(utilityworker::Mode::AlarmPlay,a.path,std::to_string(alarmBook.active));
  if(alarm_file_){alarm_file_started_=utilityworker::lastAudioProgress();return;}
  alarm_fallback_=true;
 }
 notify::Profile p;p.mode=1;p.source=notify::Source::Composer;
 std::strncpy(p.tune,alarm::tone(a.tone),sizeof p.tune-1);
 jacceAlertAudio(p);
}
bool FirmwareBackend::alertActive() const {return alarm_owns_||alert_active_||jacceAlertAudioPlaying();}
void FirmwareBackend::stopAlert(bool silenceRing){
 if(alarm_owns_)return;
 if(silenceRing&&ringing_)ring_silenced_=true;
 jacceStopAlertAudio();jacceAlertVibration(false);pm::hold(pm::Hold::Alert,false);
 alert_active_=alert_audio_=alert_vibration_=false;
}
bool FirmwareBackend::silenceAlert(){
 if(alarm_owns_)return false;
 bool was=alertActive()||(ringing_&&!ring_silenced_);
 if(was)stopAlert(true);return was;
}
void FirmwareBackend::startAlert(const notify::Profile& p,ui::Alert kind,bool repeat){
 if(alarmBook.ring())return;
 if(kind==ui::Alert::IncomingCall||kind==ui::Alert::Fall||kind==ui::Alert::PublicWarning)utilityworker::stopAudio();
 if(!model_||!p.valid())return;
 stopAlert(false);active_profile_=p;active_alert_=kind;
 alert_since_=vib_at_=millis();vib_index_=0;
 notify::Melody m;
 const char* tune=p.source==notify::Source::Composer?p.tune:notify::builtin(p.preset);
 notify::melody(tune,m);
 alert_duration_=p.source==notify::Source::Wav?8000:m.total;
 alert_audio_=!utilityworker::audioActive()&&(p.mode&1)&&!model_->settings.mute_audio&&model_->settings.audio_volume&&
  (model_->memo.phase==model::MemoState::Phase::Idle||model_->memo.phase==model::MemoState::Phase::Recorded)&&
  (model_->call.state==model::CallState::Idle||model_->call.state==model::CallState::Incoming);
 if(alert_audio_)alert_audio_=jacceAlertAudio(p);else alert_duration_=0;
 vibration_={};
 alert_vibration_=model_->settings.vibration_on&&(p.mode&2)&&notify::vibration(p.pattern[0]?p.pattern:notify::buzz(p.vibe),vibration_);
 if(alert_vibration_){jacceAlertVibration(true);pm::hold(pm::Hold::Alert,true);alert_duration_=std::max<uint32_t>(alert_duration_,vibration_.total);}
 alert_active_=alert_audio_||alert_vibration_;
 if(repeat){ringing_=true;ring_silenced_=false;ring_started_=alert_since_;}
}
void FirmwareBackend::pollAlert(uint32_t now){
 if(alarmBook.ring())return;
 if(alert_active_&&int32_t(now-alert_since_)<0)return;
 if(alert_vibration_){
  uint32_t elapsed=now-alert_since_;
  unsigned idx=0;uint32_t t=0;for(;idx<vibration_.size;++idx){t+=vibration_.ms[idx];if(elapsed<t)break;}
  if(idx>=vibration_.size){jacceAlertVibration(false);alert_vibration_=false;pm::hold(pm::Hold::Alert,false);}
  else if(idx!=vib_index_){vib_index_=idx;jacceAlertVibration((idx%2)==0);}
 }
 if(alert_audio_&&(!jacceAlertAudioPlaying()||now-alert_since_>=9000)){jacceStopAlertAudio();alert_audio_=false;}
 alert_active_=alert_audio_||alert_vibration_;
 if(ringing_&&!ring_silenced_&&!alert_active_&&model_&&model_->call.state==model::CallState::Incoming&&now-ring_started_>=2500){
    startAlert(notificationProfiles().get(ui::Alert::IncomingCall),ui::Alert::IncomingCall,false);ring_started_=now;
 }
}
void FirmwareBackend::alert(ui::Alert a){
 if(!model_)return;
 if(a==ui::Alert::IncomingCall){if(!ringing_)startAlert(notificationProfiles().get(a),a,true);return;}
 if(ringing_&&a!=ui::Alert::PublicWarning)return;
 if(alert_active_&&active_alert_==ui::Alert::PublicWarning&&a!=ui::Alert::PublicWarning)return;
 startAlert(notificationProfiles().get(a),a);
}
void FirmwareBackend::alertRoom(const std::string& hub,const std::string& room){
 if(ringing_||(alert_active_&&active_alert_==ui::Alert::PublicWarning))return;
 startAlert(notificationProfiles().get(ui::Alert::Rrc,hub,room),ui::Alert::Rrc);
}
void FirmwareBackend::previewAlert(const notify::Profile& p,ui::Alert a){
 if(model_&&model_->call.state==model::CallState::Idle)startAlert(p,a);
}

void FirmwareBackend::setLightingAwake(bool awake) {
    lighting_awake_=awake;
    setFrontlight(awake && model_ ? model_->settings.frontlight : 0);
}

void FirmwareBackend::setFrontlight(uint8_t level) {
    lights.set(lighting_awake_ ? level : 0,
               lighting_awake_ && model_ && model_->settings.kbd_backlight, millis());
}

namespace {
using utility::FavoriteRecord;
constexpr const char* flashFavs[]={"/littlefs/.app-stream-0","/littlefs/.app-stream-1"};
constexpr const char* sdFavs[]={"/jacce/.app-stream-0","/jacce/.app-stream-1"};
FavoriteRecord flashFavorite(unsigned slot){
 auto* f=std::fopen(flashFavs[slot],"rb");if(!f)return {};
 std::string b(utility::favoriteLimit+17,'\0');auto n=std::fread(b.data(),1,b.size(),f);
 bool ok=!std::ferror(f)&&std::feof(f);std::fclose(f);if(!ok)return {};
 b.resize(n);return utility::favoriteDecode(b);
}
FavoriteRecord sdFavorite(unsigned slot){
 SharedSPILock lock(pdMS_TO_TICKS(350));if(!lock.locked()||SD.cardType()==CARD_NONE)return {};
 auto f=SD.open(sdFavs[slot],FILE_READ);if(!f||f.isDirectory()||f.size()>utility::favoriteLimit+16)return {};
 std::string b(f.size(),'\0');if(f.read(reinterpret_cast<uint8_t*>(b.data()),b.size())!=b.size())return {};
 return utility::favoriteDecode(b);
}
bool writeFlashFavorite(unsigned slot,const std::string& b){
 auto* f=std::fopen(flashFavs[slot],"wb");if(!f)return false;
 bool ok=std::fwrite(b.data(),1,b.size(),f)==b.size()&&std::fflush(f)==0&&fsync(fileno(f))==0;
 return std::fclose(f)==0&&ok;
}
bool writeSdFavorite(unsigned slot,const std::string& b){
 SharedSPILock lock(pdMS_TO_TICKS(350));if(!lock.locked()||SD.cardType()==CARD_NONE)return false;
 if(!SD.exists("/jacce")&&!SD.mkdir("/jacce"))return false;

 auto f=SD.open(sdFavs[slot],FILE_WRITE);if(!f)return false;
 bool ok=f.write(reinterpret_cast<const uint8_t*>(b.data()),b.size())==b.size();f.flush();f.close();return ok;
}
struct FavoriteCopies {
 FavoriteRecord flash[2]={flashFavorite(0),flashFavorite(1)};
 FavoriteRecord sd[2]={sdFavorite(0),sdFavorite(1)};
 FavoriteRecord newest;
 bool onSd=false;
 FavoriteCopies(){
  for(auto& q:flash)if(q.valid&&(!newest.valid||q.revision>newest.revision))newest=q;
  for(auto& q:sd)if(q.valid&&(!newest.valid||q.revision>newest.revision)){newest=q;onSd=true;}
 }
};
uint64_t favoriteKnownRevision(){Preferences p;return p.begin("jacce_apps",true)?p.getULong64("stream_rev",0):0;}
void rememberFavoriteRevision(uint64_t revision){Preferences p;if(!p.begin("jacce_apps",false)||p.putULong64("stream_rev",revision)!=sizeof(uint64_t))Serial.println("[apps] favorite revision hint not saved");}
}
bool FirmwareBackend::pageCache(const char* app,std::string& data,bool save){
 return !usbnet::mode()&&(!save||!utilityworker::audioActive())&&phonejournal::pageCache(app,data,save);
}
void FirmwareBackend::logLine(unsigned n,const std::string& text){phonejournal::logLine(n,text);}
std::string FirmwareBackend::logPage(unsigned n,unsigned page){
 return ui::shell::ownerUnlocked()&&!usbnet::mode()?phonejournal::logPage(n,page):std::string();
}
std::string FirmwareBackend::utilityLoad(const std::string& k){
 if(k=="stream"){
  FavoriteCopies copies;
  utility_location_=copies.onSd?utility::SaveLocation::Sd:utility::SaveLocation::Flash;
  if(favoriteKnownRevision()>copies.newest.revision){utility_location_=utility::SaveLocation::Missing;return {};}
  if(copies.newest.valid)return copies.newest.data;
 }
 Preferences p;if(k.empty()||k.size()>15||!p.begin("jacce_apps",true))return {};
 std::string legacy=p.getString(k.c_str(),"").c_str();
 return k=="stream"&&!utility::validFavorites(legacy)?std::string():legacy;
}
bool FirmwareBackend::utilitySave(const std::string& k,const std::string& v){
 if(k=="stream"){
  using utility::SaveLocation;
  if(!utility::validFavorites(v)){utility_location_=SaveLocation::Invalid;return false;}
  if(jacceMemoForeground()||utilityworker::audioActive()){utility_location_=SaveLocation::Busy;return false;}
  struct QuietLease{
   bool held=handheld::storage::CaptureQuiet::enter();
   ~QuietLease(){if(held)handheld::storage::CaptureQuiet::leave();}
  } lease;
  if(!lease.held){utility_location_=SaveLocation::Busy;return false;}
  FavoriteCopies copies;
  if(favoriteKnownRevision()>copies.newest.revision){utility_location_=SaveLocation::Missing;return false;}
  const uint64_t revision=copies.newest.revision+1;
  auto bytes=utility::favoriteEncode(revision,v);if(bytes.empty()){utility_location_=SaveLocation::Invalid;return false;}

  unsigned slot=!copies.flash[0].valid?0:!copies.flash[1].valid?1:copies.flash[0].revision<=copies.flash[1].revision?0:1;
  if(writeFlashFavorite(slot,bytes)){
   auto q=flashFavorite(slot);if(q.valid&&q.revision==revision&&q.data==v){rememberFavoriteRevision(revision);utility_location_=SaveLocation::Flash;return true;}
  }
  slot=!copies.sd[0].valid?0:!copies.sd[1].valid?1:copies.sd[0].revision<=copies.sd[1].revision?0:1;
  if(writeSdFavorite(slot,bytes)){
   auto q=sdFavorite(slot);if(q.valid&&q.revision==revision&&q.data==v){rememberFavoriteRevision(revision);utility_location_=SaveLocation::Sd;return true;}
  }
  {SharedSPILock lock(pdMS_TO_TICKS(350));
   if(!lock.locked())utility_location_=SaveLocation::Busy;
   else if(SD.cardType()==CARD_NONE)utility_location_=SaveLocation::NoSd;
   else if(SD.totalBytes()<=SD.usedBytes()+bytes.size())utility_location_=SaveLocation::SdFull;
   else utility_location_=SaveLocation::NoStorage;
  }return false;
 }
 if(k.empty()||k.size()>15||v.size()>3900||v.find('\0')!=std::string::npos)return false;
 Preferences p;if(!p.begin("jacce_apps",false))return false;
 if(v.empty()){if(p.isKey(k.c_str()))return p.remove(k.c_str());return true;}
 return p.putString(k.c_str(),v.c_str())==v.size();
}
utility::SaveLocation FirmwareBackend::utilitySaveLocation(){return utility_location_;}
bool FirmwareBackend::userList(const std::string& path,unsigned offset,std::vector<utility::Entry>& out){
    out.clear();
    if (!utility::storagePath(path)) return false;
    SharedSPILock lock(pdMS_TO_TICKS(100));
    auto* volume=lock.locked()?drives::filesystem(path):nullptr;
    if (!volume) return false;
    auto dir=volume->open(drives::localPath(path));
    if (!dir || !dir.isDirectory()) return false;
    unsigned seen=0;
    while (auto entry=dir.openNextFile()) {
        std::string name=entry.name();
        if (auto i=name.rfind('/'); i!=std::string::npos) name=name.substr(i+1);
        auto full=path+(utility::volumeRoot(path)?"":"/")+name;
        if (utility::storagePath(full) && seen++>=offset) {
            out.push_back({name,uint32_t(entry.size()),entry.isDirectory(),int64_t(entry.getLastWrite())});
            if (out.size()==24) break;
        }
    }
    return true;
}
bool FirmwareBackend::userRead(const std::string& path,uint32_t off,unsigned n,std::string& out){
    out.clear();
    if (!utility::storagePath(path) || n>8192) return false;
    SharedSPILock lock(pdMS_TO_TICKS(100));
    auto* volume=lock.locked()?drives::filesystem(path):nullptr;
    if (!volume) return false;
    auto f=volume->open(drives::localPath(path),FILE_READ);
    if (!f || f.isDirectory() || off>f.size() || !f.seek(off)) return false;
    n=std::min<unsigned>(n,f.size()-off);
    out.resize(n);
    if (n && f.read(reinterpret_cast<uint8_t*>(&out[0]),n)!=n) {out.clear();return false;}
    return true;
}
bool FirmwareBackend::userWrite(const std::string& path,const std::string& data){
    if (!utility::storagePath(path) || utility::volumeRoot(path) || data.size()>8192) return false;
    SharedSPILock lock(pdMS_TO_TICKS(100));
    auto* volume=lock.locked()?drives::filesystem(path):nullptr;
    const auto* local=drives::localPath(path);
    if (!volume || volume->exists(local)) return false;
    auto f=volume->open(local,FILE_WRITE);
    if (!f) return false;
    const bool ok=f.write(reinterpret_cast<const uint8_t*>(data.data()),data.size())==data.size();
    f.close();
    if (!ok) volume->remove(local);
    return ok;
}
bool FirmwareBackend::userMkdir(const std::string& path){
    if (!utility::storagePath(path) || utility::volumeRoot(path)) return false;
    SharedSPILock lock(pdMS_TO_TICKS(100));
    auto* volume=lock.locked()?drives::filesystem(path):nullptr;
    return volume && volume->mkdir(drives::localPath(path));
}
bool FirmwareBackend::userPaste(const std::vector<std::string>& paths,const std::string& dir,bool cut){
 if(paths.empty()||!utility::storagePath(dir)||!ui::shell::ownerUnlocked()||!model_||model_->status.usb_storage)return false;
 return utilityworker::start(utilityworker::Mode::Copy,paths.front(),utility::joinPath(dir,utility::leaf(paths.front())),&paths,cut);
}
bool FirmwareBackend::userCopy(const std::string& a,const std::string& b){return utilityworker::start(utilityworker::Mode::Copy,a,b);}
bool FirmwareBackend::userMove(const std::string& a,const std::string& b){
    if (!utility::storagePath(a) || !utility::storagePath(b) || utility::volumeRoot(a) ||
        utility::volumeRoot(b) || utility::internalPath(a)!=utility::internalPath(b)) return false;
    SharedSPILock lock(pdMS_TO_TICKS(100));
    auto* volume=lock.locked()?drives::filesystem(a):nullptr;
    return volume && !volume->exists(drives::localPath(b)) && volume->rename(drives::localPath(a),drives::localPath(b));
}
bool FirmwareBackend::userDelete(const std::string& path){
    if (!utility::storagePath(path) || utility::volumeRoot(path)) return false;
    SharedSPILock lock(pdMS_TO_TICKS(100));
    auto* volume=lock.locked()?drives::filesystem(path):nullptr;
    const auto* local=drives::localPath(path);
    if (!volume) return false;
    auto f=volume->open(local);
    if (!f) return false;
    bool dir=f.isDirectory();
    f.close();
    return dir?volume->rmdir(local):volume->remove(local);
}

void FirmwareBackend::navigation(bool on){mesh::navigationLocation(on&&model_&&model_->settings.gnss_on);}
jacce::motion::Fix FirmwareBackend::navigationFix(){return mesh::navigationFix();}
note::State FirmwareBackend::noteState(){return utilityworker::noteState();}
void FirmwareBackend::noteControl(int seconds){utilityworker::noteControl(seconds);}
utility::VoiceSpace FirmwareBackend::voiceSpace(){
 const auto available=drives::recordingBytes(true);
 SharedSPILock lock(pdMS_TO_TICKS(350));
 return {available,lock.locked()?drives::recordingBytes(false):0};
}
calls::Status FirmwareBackend::callStatus(){
 auto s=rec::status();s.incoming=call_incoming_;
 if(call_held_)s.leg=0;
 return s;
}
bool FirmwareBackend::callPolicy(calls::Policy& p,bool write){
 if(!write){p=recording_policy_;return recording_loaded_;}
 if(!model_||!ui::shell::ownerUnlocked()||model_->call.state!=model::CallState::Idle||
   passcodeState()!=ui::PasscodeState::Enrolled||!p.accepted||p.mode>2||
   !rec::settings(p,true))return false;
 recording_policy_=p;recording_loaded_=true;return true;
}
bool FirmwareBackend::recordCall(uint32_t token,bool consent){
 if(!normalCallVolume()||model_->call.state!=model::CallState::Active||model_->call.muted||
   !model_->settings.mic||jacceMemoForeground()||alarmBook.ring()||
   !model_->status.storage_ok||model_->status.usb_storage||usbnet::mode()||
   (model_->status.battery_pct>=0&&model_->status.battery_pct<=3)||
   !ui::shell::ownerUnlocked()||passcodeState()!=ui::PasscodeState::Enrolled||
   !recording_loaded_||utilityworker::recording())return false;
 const auto& number=model_->call.number;
 const auto d=calls::decide(recording_policy_,false,call_incoming_,model_->contacts,number);
 if(d==calls::Decision::Block||(d==calls::Decision::Ask&&!consent))return false;
 utilityStop(0);utilityStop(1);requests_[2].error=utility::Error::None;
 call_note_=rec::begin(recording_policy_,token,call_incoming_,calls::exact(number),now());
 return call_note_;
}
calls::ModemDrive FirmwareBackend::modemDrive(){
 if(!ui::shell::ownerUnlocked()||passcodeState()!=ui::PasscodeState::Enrolled)return {};
 return rec::drive();
}
bool FirmwareBackend::modemFiles(const std::string& name,bool erase){
 const bool listing=name.empty()||name.back()=='/';
 if(erase&&listing)return false;
 if(!model_||model_->call.state!=model::CallState::Idle||!ui::shell::ownerUnlocked()||
    passcodeState()!=ui::PasscodeState::Enrolled||usbnet::mode()||model_->status.usb_storage||
    !phone::nativeAudio.available(listing ? modem::NativeAudio::Drive : erase ?
      modem::NativeAudio::Erase : modem::NativeAudio::Copy)||(!erase&&!listing&&!model_->status.storage_ok))return false;
 using A=calls::Action;
 return rec::manage(listing?A::ModemList:erase?A::ModemDelete:A::ModemCopy,{name},{},0);
}
bool FirmwareBackend::callArchive(calls::Action action,const std::vector<std::string>& ids){
 if(action==calls::Action::ModemList||action==calls::Action::ModemCopy||action==calls::Action::ModemDelete)return false;
 if(!model_||model_->call.state!=model::CallState::Idle||!ui::shell::ownerUnlocked()||
    passcodeState()!=ui::PasscodeState::Enrolled||usbnet::mode()||model_->status.usb_storage||
    !model_->status.storage_ok||alarmBook.ring()||jacceMemoForeground())return false;
 if(action==calls::Action::Play){
  if(model_->settings.mute_audio||utilityworker::audioActive())return false;
 }
 return rec::manage(action,ids,recording_policy_,now());
}
std::vector<calls::Item> FirmwareBackend::callItems(){
 if(!model_||!model_->status.storage_ok||!ui::shell::ownerUnlocked()||passcodeState()!=ui::PasscodeState::Enrolled)return {};
 return rec::items();
}
bool FirmwareBackend::modemNote(const std::string& path,unsigned dest){
 if(!model_||!ui::shell::ownerUnlocked()||!model_->settings.mic||dest>2||
   model_->call.state!=model::CallState::Idle||jacceMemoForeground()||alarmBook.ring()||
   !phone::nativeAudio.available(modem::NativeAudio::Note)||path.rfind("/Voice/voice-",0)!=0||rec::managing)return false;
 utilityStop(0);utilityStop(1);requests_[2].error=utility::Error::None;
 return utilityworker::start(utilityworker::Mode::Record,path,"M"+std::to_string(dest));
}
bool FirmwareBackend::recordTo(const std::string& path,unsigned dest){
 if(dest>2)return false;
 voice_dest_=dest;bool ok=utilityJob(2,path);voice_dest_=0;return ok;
}
utility::Error FirmwareBackend::voiceAvailability(){
 using utility::Error;
 if(!model_||!model_->settings.mic)return Error::MicrophoneOff;
 if(voice_dest_!=2&&drives::recordingBytes(true))return Error::None;
 if(voice_dest_==1)return Error::SdFull;
 SharedSPILock lock(pdMS_TO_TICKS(350));if(!lock.locked())return Error::Busy;
 if(SD.cardType()==CARD_NONE)return Error::NoSd;

 if(!drives::recordingBytes(false))return Error::SdFull;
 return Error::None;
}
namespace {
bool utilityNetworkAllowed(const model::Settings& set){
 return !set.radio_silence&&((set.wifiOn()&&set.uplink_priority!=model::UplinkPriority::LteOnly)||
  (set.modemOn()&&set.lteData()!=model::LteData::Off&&set.uplink_priority!=model::UplinkPriority::WifiOnly));
}
}
bool FirmwareBackend::networkPending()const{
 for(auto& job:requests_)if(!job.pending.empty())return true;
 return false;
}
void FirmwareBackend::stopMedia(){for(unsigned i:{0,1,2})utilityStop(i);}
bool FirmwareBackend::utilityJob(unsigned mode,const std::string& target){
 using utility::Error;
 if(mode>=utility::jobCount||mode==4||mode==5)return false;
 auto& slot=requests_[mode];
 if(!slot.pending.empty()||utilityworker::status(mode)==1)return false;
 slot.error=Error::None;
 if(!model_){slot.error=Error::Invalid;return false;}
 if(utility::audioJob(mode)){
  if(model_->call.state!=model::CallState::Idle||jacceMemoForeground()||alertActive()||alarmBook.ring()){
   slot.error=Error::AudioBusy;return false;
  }
  if(mode!=2&&utilityworker::recording()){slot.error=Error::AudioBusy;return false;}
  // Free space and destination are checked by the writer. Never rescan
  // the filesystem synchronously in the touch callback.
  if(mode==2&&!model_->settings.mic){slot.error=Error::MicrophoneOff;return false;}
  if(mode!=2&&model_->settings.mute_audio){slot.error=Error::AudioUnavailable;return false;}
  jacceGameMusic(0);jacceGameTone(0);
 }
 if(utility::networkJob(mode)){
  if(mode>=6?!utility::validHost(target):!utility::validFavoriteUrl(target)){slot.error=Error::Invalid;return false;}
  if(!utilityNetworkAllowed(model_->settings)){slot.error=Error::NetworkDisabled;return false;}
  if(mode==1)utilityworker::resetStream();
  slot.pending=target;slot.requested=millis();slot.route=model::Uplink::None;
  return true;
 }
 bool ok=utilityworker::start(static_cast<utilityworker::Mode>(mode),target,mode==2?std::to_string(voice_dest_):"");
 if(ok&&mode==2)requests_[1].pending.clear();
 if(!ok){slot.error=utilityworker::error(mode);if(slot.error==Error::None)slot.error=Error::Busy;}
 return ok;
}
std::string FirmwareBackend::radioLogo() {
    Preferences p;
    return p.begin("jacce_ui",true)?p.getString("rrc_logo","").c_str():"";
}
bool FirmwareBackend::saveRadioLogo(const std::string& value) {
    Preferences p;
    return p.begin("jacce_ui",false) && p.putString("rrc_logo",value.c_str())==value.size();
}
bool FirmwareBackend::ircCycle(unsigned id,const std::string& room) { return ircworker::cycle(id,room); }
bool FirmwareBackend::ircReconnect(unsigned id) { return ircworker::reconnect(id); }
bool FirmwareBackend::ircText(const std::string& name,unsigned offset,std::string& data) {
    if(name.empty() || name.size()>64 || name.front()=='.' || name.back()=='.' ||
       name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")!=name.npos) return false;
    auto suffix=name.substr(name.rfind('.')+1);
    if(suffix!="txt" && suffix!="irc" && suffix!="bx") return false;
    SharedSPILock bus(pdMS_TO_TICKS(100));
    if(!bus.locked() || SD.cardType()==CARD_NONE) return false;
    auto file=SD.open(("/jacce/irc/"+name).c_str(),FILE_READ);
    if(!file || file.isDirectory() || offset>=file.size() || !file.seek(offset)) return false;
    data.resize(std::min<size_t>(8193,file.size()-offset));
    return file.read(reinterpret_cast<uint8_t*>(data.data()),data.size())==data.size() && data.find('\0')==data.npos;
}
bool FirmwareBackend::ircSettings(unsigned slot,std::string& data,bool save) {
    if(slot>1 || !ui::shell::ownerUnlocked() || usbnet::mode()) return false;
    const char* path=slot?"/bx2.cfg":"/bx1.cfg";
    if(!save) {
        File file=LittleFS.open(path,FILE_READ);
        if(!file || !file.size() || file.size()>8192) return false;
        data.resize(file.size());
        return file.read(reinterpret_cast<uint8_t*>(data.data()),data.size())==data.size();
    }
    if(data.empty() || data.size()>8192 || !handheld::storage::flash::aboveReserve(65536)) return false;
    const char* tmp=slot?"/bx2.new":"/bx1.new";
    File file=LittleFS.open(tmp,FILE_WRITE);
    if(!file) return false;
    bool ok=file.write(reinterpret_cast<const uint8_t*>(data.data()),data.size())==data.size();
    file.flush();
    ok=ok && !file.getWriteError();
    file.close();
    if(ok && LittleFS.rename(tmp,path)) return true;
    LittleFS.remove(tmp);
    return false;
}

bool FirmwareBackend::ircStart(const irc::Config& cfg) {
    using E=irc::StartError;
    irc_error_=!cfg.valid()?E::Invalid:!model_?E::Offline:
        model_->settings.radio_silence?E::Silence:
        !utilityNetworkAllowed(model_->settings)?E::Disabled:
        alarmBook.ring() || model_->call.state!=model::CallState::Idle?E::Busy:
        irc_waiting_ || ircworker::active(cfg.network)?E::Active:E::None;
    if(irc_error_!=E::None) return false;
    irc_pending_=cfg;
    irc_waiting_=true;
    irc_failed_&=~(1u<<cfg.network);
    irc_open_|=1u<<cfg.network;
    irc_requested_=millis();
    return true;
}
void FirmwareBackend::ircStop(unsigned network) {
    if(network>=irc::networks || irc_pending_.network==network) {
        irc_pending_.forget();
        irc_waiting_=false;
    }
    unsigned keep=network>=irc::networks?0u:~(1u<<network);
    irc_failed_&=keep;
    irc_open_&=keep;
    ircworker::stop(network);
}
bool FirmwareBackend::ircRead(irc::Event& event) {
    for(unsigned i=0;i<irc::networks;++i) if(irc_failed_&(1u<<i)) {
        irc_failed_&=~(1u<<i);
        event={{},"*** offline"};event.offline=true;event.network=i;return true;
    }
    if(!ircworker::read(event)) return false;
    if(event.offline && event.network<irc::networks) irc_open_&=~(1u<<event.network);
    return true;
}
bool FirmwareBackend::ircSend(unsigned network,const std::string& line) { return ircworker::send(network,line); }

bool FirmwareBackend::sshStart(ssh::Config& cfg){
 if(!model_||!utilityNetworkAllowed(model_->settings)||alarmBook.ring()||model_->call.state!=model::CallState::Idle||ssh_waiting_||sshworker::active()||!cfg.valid())return false;
 ssh_pending_=cfg;cfg.wipe();ssh_waiting_=true;ssh_pending_result_=ssh::Phase::Idle;ssh_requested_=millis();return true;
}
void FirmwareBackend::sshStop(){if(ssh_waiting_)ssh_pending_result_=ssh::Phase::Closed;ssh_waiting_=false;ssh_pending_.wipe();sshworker::stop();}
bool FirmwareBackend::sshSend(const std::string& text){return !alarmBook.ring()&&sshworker::send(text);}
void FirmwareBackend::sshRelease(){sshworker::discard();}
ssh::Snapshot FirmwareBackend::sshSnapshot(){if(ssh_waiting_)return {ssh::Phase::Waiting,{},{}};if(ssh_pending_result_!=ssh::Phase::Idle)return {ssh_pending_result_,{},{}};return sshworker::snapshot();}
void FirmwareBackend::pollUtilityNetwork(model::Uplink route,uint32_t now){
 if(irc_waiting_ || ircworker::active()) {
    if(!model_ || !utilityNetworkAllowed(model_->settings) || alarmBook.ring() ||
       model_->call.state!=model::CallState::Idle || (irc_waiting_ && utility::networkTimedOut(now,irc_requested_,3000)) || (ircworker::active() && route!=irc_route_)) {
        if(irc_open_) {
            auto failed=irc_open_|irc_failed_;
            ircStop();irc_failed_=failed;
        }
    } else if(irc_waiting_ && route!=model::Uplink::None) {
        auto* nif=route==model::Uplink::Wifi?reinterpret_cast<esp_netif_t*>(wifi::netif()):reinterpret_cast<esp_netif_t*>(datalink::pppNetif());
        char ifname[8]{};
        if(nif && esp_netif_get_default_netif()==nif && esp_netif_get_netif_impl_name(nif,ifname)==ESP_OK) {
            if(!ircworker::start(irc_pending_,ifname)) {
                irc_failed_|=1u<<irc_pending_.network;
                irc_open_&=~(1u<<irc_pending_.network);
            }
            irc_route_=route;
            irc_pending_.forget();
            irc_waiting_=false;
        }
    }
 }
 if(sshworker::active()&&(ssh_route_!=route||!model_||!utilityNetworkAllowed(model_->settings)))sshStop();
 if(ssh_waiting_){
  if(!model_||!utilityNetworkAllowed(model_->settings)||model_->call.state!=model::CallState::Idle||alarmBook.ring()||utility::networkTimedOut(now,ssh_requested_,90000)){sshStop();ssh_pending_result_=ssh::Phase::Network;}
  else if(route!=model::Uplink::None){
   auto* nif=route==model::Uplink::Wifi?reinterpret_cast<esp_netif_t*>(wifi::netif()):reinterpret_cast<esp_netif_t*>(datalink::pppNetif());char ifname[8]{};
   if(nif&&esp_netif_get_default_netif()==nif&&esp_netif_get_netif_impl_name(nif,ifname)==ESP_OK){
    if(sshworker::start(ssh_pending_,ifname))ssh_route_=route;else ssh_pending_result_=ssh::Phase::Memory;
    ssh_pending_.wipe();ssh_waiting_=false;
   }
  }
 }
 using utility::Error;
 const bool enabled=model_&&utilityNetworkAllowed(model_->settings);
 // Dispatch the stream first. Other requests may progress in the same tick.
 for(unsigned mode:{1,3,6,7}){
  auto& slot=requests_[mode];
  if(utilityworker::status(mode)==1){
   if(!enabled||slot.route!=route){
    utilityworker::stop(mode);
    slot.error=enabled?Error::NetworkTimeout:Error::NetworkDisabled;
   }
   continue;
  }
  if(slot.pending.empty())continue;
  if(!enabled||utility::networkTimedOut(now,slot.requested,mode==1?3000:90000)){
   slot.pending.clear();slot.error=enabled?Error::NetworkTimeout:Error::NetworkDisabled;
   continue;
  }
  if(route==model::Uplink::None)continue;
  auto* nif=route==model::Uplink::Wifi?reinterpret_cast<esp_netif_t*>(wifi::netif()):reinterpret_cast<esp_netif_t*>(datalink::pppNetif());
  char ifname[8]{};
  if(!nif||esp_netif_get_default_netif()!=nif||esp_netif_get_netif_impl_name(nif,ifname)!=ESP_OK)continue;
  bool ok=utilityworker::start(static_cast<utilityworker::Mode>(mode),slot.pending,ifname);
  slot.pending.clear();
  if(ok)slot.route=route;
  else{slot.error=utilityworker::error(mode);if(slot.error==Error::None)slot.error=Error::Busy;}
 }
}
bool FirmwareBackend::recording(){return utilityworker::recording()&&(!call_note_||rec::phase==calls::Phase::Recording||rec::phase==calls::Phase::Preparing);}
void FirmwareBackend::utilityStop(unsigned mode){
 if(mode>=utility::jobCount)return;
 requests_[mode].pending.clear();requests_[mode].error=utility::Error::None;
 utilityworker::stop(mode);
}
int FirmwareBackend::utilityStatus(unsigned mode){
 if(mode>=utility::jobCount)return 0;
 if(utilityWaitingNetwork(mode)||utilityworker::status(mode)==1)return 1;
 return requests_[mode].error!=utility::Error::None?-1:utilityworker::status(mode);
}
utility::Error FirmwareBackend::utilityError(unsigned mode){
 if(mode>=utility::jobCount)return utility::Error::Invalid;
 auto err=requests_[mode].error;
 return err==utility::Error::None?utilityworker::error(mode):err;
}
bool FirmwareBackend::utilityWaitingNetwork(unsigned mode){
 return mode<utility::jobCount&&!requests_[mode].pending.empty();
}
utility::StreamInfo FirmwareBackend::streamInfo(){return utilityworker::streamInfo();}
bool FirmwareBackend::finalizeBackup() {
    // The last modem events can arrive while the mesh drains or when
    // shutting down the modem. Include completed calls and broadcasts.
    if (!backup::pending() || !backup::checkpointExpected()) return true;
    if (!model_) return false;
    std::vector<ui::Change> changes;
    if (phone::running()) pollPhone(*model_,changes);
    return model_->call.state==model::CallState::Idle && !model_->call.preparing &&
        !ircworker::pendingEvents() && checkpointForBackup(true);
}

bool FirmwareBackend::checkpointForBackup(bool finalPass) {
    if (!model_ || !pending_sms_.empty() || quiet_incoming_ || fall_sms_client_ ||
        !fall_sms_number_.empty() || (!finalPass && (!rrc_.readyForBackup() ||
        (mesh::running() && mesh::client().settingsPending())))) return false;
    if (!backup::restoring() && (!call_volume_.hasPreference() || profiles::state()==modem::ProfileState::Incomplete ||
        profiles::state()==modem::ProfileState::Applying || !syncCallVolume())) return false;
    if (!finalPass && !backup::restoring()) {
        model::Settings saved;
        if (!backupstate::meshContactsSaved(model_->contacts,mesh::client().nodes) ||
            !mesh::networkSaved() || !readSettings(saved,false) ||
            !backupstate::matches(model_->settings,saved)) return false;
        Preferences p;
        if (!p.begin("jacce_alerts",true) ||
            !backupstate::notificationsSaved(p,notificationProfiles())) return false;
        p.end();
        if (!p.begin("jacce_alarm",true) || !backupstate::alarmsSaved(p,alarmBook)) return false;
        p.end();
        if (p.begin("jacce_phone",true) && p.isKey("contacts")) {
            const auto record=p.getString("contacts","");
            JsonDocument doc;
            if (record.length()>16384 || handheld::readMemoryJson(doc,record) ||
                !backupstate::contactsSaved(model_->contacts,doc.as<JsonArrayConst>())) return false;
        } else {
            for (const auto& c:model_->contacts) if (!c.phone.empty()) return false;
        }
    }
    // A failed outgoing journal append can be retried without resending the
    // message. Incoming messages require the original PDU from the modem.
    while (!sms_volatile_.empty()) {
        auto& msg=sms_volatile_.back();
        auto* row=sms_index_.byId(msg.id);
        if (!row) return false;
        if (!row->location.valid() && msg.outgoing &&
            (msg.state==model::Delivery::Sent || msg.state==model::Delivery::Failed)) {
            auto* conv=find(row->conv);
            if (!conv) return false;
            persistSms(*conv,msg);
        }
        if (!row->location.valid()) return false;
        sms_volatile_.pop_back();
    }
    updateUsage(millis(),true);
    if (usageDirty_ || !hal::motion::flushForBackup() || !powerlog::flushForBackup() ||
        !phonejournal::flushForBackup(millis())) return false;
    std::string data;
    backupstate::Recording recording;
    backupstate::State check;
    bool ok=(backup::restoring() || rec::capturePolicy(recording_policy_,recording)) &&
        backupstate::encode(*model_,data,recording) && backupstate::decode(data,check);
    if (ok) {
        std::string first;
        const bool same=finalPass && phonejournal::readCheckpoint(first) && first==data;
        if (!first.empty()) mbedtls_platform_zeroize(first.data(),first.size());
        ok=same || phonejournal::storeCheckpoint(data);
    }
    if (!data.empty()) mbedtls_platform_zeroize(data.data(),data.size());
    return ok;
}

void FirmwareBackend::restoreCheckpoint() {
    const auto result=backup::lastResult();
    if (!backup::checkpointExpected()) return;
    std::string data;
    backupstate::State state;
    // The full restore receipt is consumed once. Ordinary reboots recover
    // only drafts, alerts and history, never old settings or consent.
    const bool ok=phonejournal::readCheckpoint(data) && backupstate::decode(data,state) &&
        (result!=ui::BackupResult::Restored || rec::restorePolicy(state.recording)) &&
        !mbedtls_sha256(reinterpret_cast<const uint8_t*>(data.data()),data.size(),checkpointDigest_,0) &&
        backup::checkpointLoaded();
    if (!data.empty()) mbedtls_platform_zeroize(data.data(),data.size());
    if (!ok) {
        // Keep the receipt and block overwriting an unreadable checkpoint.
        checkpointFailed_=true;
        return backup::cancel(ui::BackupResult::CheckpointError);
    }
    auto& m=*model_;
    if (result==ui::BackupResult::Restored) previewAfterUnlock_=state.preview;
    backupstate::restoreCalls(m,state,result==ui::BackupResult::Idle);
    m.warnings=std::move(state.warnings);
    for (auto& w:m.warnings) w.id=0x80000000u | next_msg_id_++;
    for (auto& d:state.drafts) {
        auto& c=d.kind==model::Kind::Sms ? smsConversation(d.address,d.senderId)
                                        : lxmfConversation(d.address,d.title);
        c.draft=std::move(d.text);
    }
    m.rrc.split=std::move(state.split);
    m.rrc.drafts=std::move(state.roomDrafts);
    m.rrc.saved_replies=std::move(state.groups);
    m.session_drafts=std::move(state.sessionDrafts);
    keepCheckpoint_=true;
}

void FirmwareBackend::refreshCheckpoint() {
    if (!keepCheckpoint_ || !model_ || backup::pending()) return;
    // Never replay permissions from a session refresh. Avoid rewriting
    // identical state and retain the last verified file on any I/O failure.
    std::string data;
    uint8_t digest[32];
    if (backupstate::encode(*model_,data) &&
        !mbedtls_sha256(reinterpret_cast<const uint8_t*>(data.data()),data.size(),digest,0) &&
        std::memcmp(digest,checkpointDigest_,sizeof digest)) {
        backupstate::State check;
        if (backupstate::decode(data,check) && phonejournal::storeCheckpoint(data))
            std::memcpy(checkpointDigest_,digest,sizeof digest);
        else Serial.println("[backup] session checkpoint deferred");
    }
    if (!data.empty()) mbedtls_platform_zeroize(data.data(),data.size());
}

bool FirmwareBackend::saveUsage(){
 Preferences p;if(!p.begin("jacce_traffic",false)||p.putBytes("usage",&usage_,sizeof usage_)!=sizeof usage_){Serial.println("[lte] usage checkpoint failed");return false;}usageDirty_=false;return true;
}
void FirmwareBackend::updateUsage(uint32_t ms,bool force){
 const auto key=trafficMonth_.resolve(now(),localtime_r);
 if(usage_.update(datalink::takeTraffic(),key))usageDirty_=true;
 if(usageDirty_&&(force||ms-usageSavedAt_>=60000)){usageSavedAt_=ms;saveUsage();}
}
utility::DataUsage FirmwareBackend::mobileTraffic(){updateUsage(millis());return usage_;}
bool FirmwareBackend::resetMobileTrafficTrip(){
 updateUsage(millis());auto prior=usage_.trip;usage_.trip={};usageDirty_=true;
 if(!saveUsage()){usage_.trip=prior;return false;}usageSavedAt_=millis();return true;
}
std::string FirmwareBackend::utilityResult(unsigned mode){return utilityworker::result(mode);}
bool FirmwareBackend::userArchive(const std::string& path,std::vector<utility::ZipEntry>& out){
 if(!utility::storagePath(path))return false;
 SharedSPILock lock(pdMS_TO_TICKS(100));
 auto* volume=lock.locked()?drives::filesystem(path):nullptr;
 if(!volume)return false;
 auto f=volume->open(drives::localPath(path),FILE_READ);
 if(!f||f.isDirectory())return false;return utility::zipList(f.size(),[&](uint32_t off,uint8_t* b,size_t n){return f.seek(off)&&f.read(b,n)==n;},out);
}
bool FirmwareBackend::userArchiveRead(const std::string& path,const std::string& member,std::string& out){
 out.clear();if(!utility::storagePath(path))return false;
 SharedSPILock lock(pdMS_TO_TICKS(100));
 auto* volume=lock.locked()?drives::filesystem(path):nullptr;
 if(!volume)return false;
 auto f=volume->open(drives::localPath(path),FILE_READ);if(!f||f.isDirectory())return false;
 auto read=[&](uint32_t off,uint8_t* b,size_t n){return f.seek(off)&&(!n||f.read(b,n)==n);};
 std::vector<utility::ZipEntry> entries;if(!utility::zipList(f.size(),read,entries))return false;
 auto it=std::find_if(entries.begin(),entries.end(),[&](const auto& e){return e.name==member;});if(it==entries.end()||std::count_if(entries.begin(),entries.end(),[&](const auto& e){return e.name==member;})!=1)return false;
 std::vector<uint8_t> compressed;if(!utility::zipData(f.size(),read,*it,compressed))return false;
 out.resize(it->size);if(it->method==0){if(it->size!=it->packed)return false;if(it->size)std::memcpy(&out[0],compressed.data(),it->size);}
 else {

   if(!it->size||compressed.empty()){out.clear();return false;}
   std::unique_ptr<tinfl_decompressor> decoder(new(std::nothrow) tinfl_decompressor);
   if(!decoder){out.clear();return false;}
   tinfl_init(decoder.get());size_t input=compressed.size(),output=out.size();
   auto* bytes=reinterpret_cast<uint8_t*>(&out[0]);
   auto result=tinfl_decompress(decoder.get(),compressed.data(),&input,bytes,bytes,&output,TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
   if(result!=TINFL_STATUS_DONE||output!=out.size()||input!=compressed.size()){out.clear();return false;}
 }
 if(esp_rom_crc32_le(0,reinterpret_cast<const uint8_t*>(out.data()),out.size())!=it->crc){out.clear();return false;}return true;
}
}

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "Backend.h"
#include "transport/AirTimeHour.h"
#include "protocol/RrcSlash.h"

namespace jacce::fw {

class RrcBridge {
public:
    void begin();
    // Binary payload and cursor for the service owner's checkpoint check.
    std::string backupGeneration() const {
        return std::string(reinterpret_cast<const char*>(&generation_), sizeof generation_);
    }
    uint32_t backupCursor() const { return reply_seen_; }
    bool readyForBackup() const {
        // A pending room refresh may publish a newer private reply cursor.
        // With no active generation, no room request can be issued.
        const bool refreshing=generation_!=0 && generation_!=UINT32_MAX &&
                              (rooms_wanted_ || rooms_busy_ || rooms_ready_);
        return !refreshing && !send_id_ && !command_pending_ && !replies_busy_ && replies_.empty() &&
               reply_seen_>=reply_target_ && !read_pending_;
    }
    void poll(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out, bool standby);

    void connect(const std::string& hub, std::function<void(bool)> done = {});
    void saveHub(const std::string& hub, bool saved,std::function<void(bool)> done={});
    void nickname(const std::string& nick);
    void directory();
    void join(const std::string& room, bool join);
    void openRoom(const std::string& room);
    void page(bool older);
    bool latest();
    void read(const std::string& room, uint32_t line_id);
    void clearHistory(const std::string& room);
    void send(const std::string& text);
    bool author(uint32_t id, std::function<void(std::string,std::string)> done);
    bool resolve(const std::string& hub,const std::string& nick,std::function<void(std::string)> done);
    bool queuedText(const std::string& hub, const std::string& room, const std::string& text,
                    std::function<void()> refused);

    bool roomOpen() const { return !room_.empty(); }
    void closeRoom() { openRoom(""); }

private:
    jacce::airtime::AirTimeHour air_;
    void command(uint8_t action, const char* room, std::string_view body, bool track_send = false,
                 std::function<void()> refused = {});
    void pollStatus(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out, bool standby);
    void pollLines(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out);
    void pollRead(uint32_t now_ms);
    void pollDetail(model::Rrc& room, uint32_t now_ms);
    void submitSlash(const handheld::rrc::SlashCommand& cmd, const uint8_t* recipient = nullptr);
    void commandFailed(const char* reason);
    void requestKnownMembers();
    void pollReplies(model::Rrc& room, uint32_t now_ms, bool& changed);
    void queueReply(model::RrcLine line);

    uint32_t status_rev_ = UINT32_MAX, generation_ = UINT32_MAX, alert_rev_ = 0;
    uint32_t hubs_at_ = 0, rooms_retry_ = 0;
    bool hubs_wanted_ = true, rooms_wanted_ = true;
    bool hubs_busy_ = false, rooms_busy_ = false, dir_busy_ = false;
    uint8_t dir_count_ = 0xff;
    uint32_t dir_generation_ = UINT32_MAX;

    bool hubs_ready_ = false, rooms_ready_ = false, dir_ready_ = false;
    std::vector<model::RrcHub> hubs_;
    std::vector<model::RrcRoom> rooms_;
    std::vector<model::RrcTopic> dir_, dir_partial_;
    std::string error_;

    std::string room_;
    bool room_changed_ = false;
    bool watching_ = false;
    uint32_t watch_retry_ = 0;
    uint32_t failure_query_ = 0;
    uint8_t watch_failures_ = 0, detail_failures_ = 0, read_failures_ = 0;
    uint32_t history_rev_ = UINT32_MAX;
    uint32_t view_ = 0, identity_ = 0;
    uint32_t displayed_ = 0, read_through_ = 0, read_sent_ = 0, read_retry_ = 0;
    bool read_pending_ = false, page_pending_ = false, read_latest_ = false;
    bool detail_pending_ = false, detail_failed_ = false;
    uint32_t detail_id_ = 0, detail_retry_ = 0;
    std::string detail_text_;
    uint32_t opened_at_ = 0;
    bool first_lines_ = false;

    uint32_t send_id_ = 0;
    bool send_done_ = false;
    std::vector<model::RrcLine> replies_;
    uint32_t reply_seen_ = 0, reply_target_ = 0, reply_retry_ = 0, reply_id_ = 0;
    bool replies_busy_ = false;
    handheld::rrc::SlashKind command_kind_ = handheld::rrc::SlashKind::Invalid;
    uint32_t command_serial_ = 0, command_at_ = 0, command_after_ = 0;
    bool command_pending_ = false, members_requested_ = false;
    std::string command_error_, command_room_, private_target_, private_peer_, private_text_;
};

}

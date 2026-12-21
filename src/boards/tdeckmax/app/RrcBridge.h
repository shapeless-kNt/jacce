#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "Backend.h"

namespace jacce::fw {

class RrcBridge {
public:
    void begin();
    void poll(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out);

    void connect(const std::string& hub, std::function<void(bool)> done = {});
    void saveHub(const std::string& hub, bool saved,std::function<void(bool)> done={});
    void nickname(const std::string& nick);
    void directory();
    void join(const std::string& room, bool join);
    void openRoom(const std::string& room);
    void clearHistory(const std::string& room);
    void send(const std::string& text);

    bool roomOpen() const { return !room_.empty(); }
    void closeRoom() { room_.clear(); room_changed_ = true; }

private:
    void command(uint8_t action, const std::string& room, const std::string& body, bool track_send = false);
    void pollStatus(model::Model& m, uint32_t now_ms, std::vector<ui::Change>& out);
    void pollLines(model::Model& m, std::vector<ui::Change>& out);

    uint32_t status_rev_ = UINT32_MAX, generation_ = UINT32_MAX;
    uint32_t hubs_at_ = 0, rooms_at_ = 0;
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
    uint32_t history_rev_ = UINT32_MAX;
    uint32_t read_through_ = 0, read_sent_ = 0;
    uint32_t newest_incoming_ = 0;
    uint32_t opened_at_ = 0;
    bool first_lines_ = false;

    uint32_t send_id_ = 0;
    bool send_done_ = false;
};

}

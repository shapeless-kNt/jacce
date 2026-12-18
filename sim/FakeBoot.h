#pragma once

#include <cstdint>
#include <string>
#include <vector>

class FakeBoot {
public:
    struct Stage {
        const char* key;
        const char* label;
        uint32_t duration_ms;
        const char* fail_detail;
    };

    FakeBoot();

    bool injectFailure(const std::string& key, const std::string& detail);
    static std::string stageKeys();

    void start(uint32_t now, const char* version);
    void tick(uint32_t now);

    bool takeFinished();
    bool stageOk(const char* key) const;

private:
    enum class Phase { Idle, Stages, Ready, Done };

    std::vector<Stage> stages_;
    std::vector<std::string> fail_detail_;
    std::vector<const char*> labels_;
    Phase phase_ = Phase::Idle;
    size_t current_ = 0;
    bool stage_running_ = false;
    uint32_t t_ = 0;
    bool finished_ = false;
};

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace jacce::modem {

class ModemLineReader {
public:
    static constexpr size_t kLimitLine = 512;
    static constexpr size_t kLimitExtended = 8192;

    class Sink {
    public:
        virtual ~Sink() = default;
        virtual void onLine(std::string_view line) = 0;
        virtual void onPrompt() = 0;
    };

    void push(const uint8_t* data, size_t len, Sink& sink);
    void expectPrompt(bool on) { expect_prompt_ = on; }
    bool expectingPrompt() const { return expect_prompt_; }
    void reset();
    void extended(bool on);

    uint32_t droppedLines() const { return dropped_; }

private:
    char buf_[kLimitLine];
    std::unique_ptr<char[]> long_line_;
    bool extended_ = false;
    size_t len_ = 0;
    bool overflow_ = false;
    bool expect_prompt_ = false;
    bool prompt_space_ = false;
    uint32_t dropped_ = 0;
};

}

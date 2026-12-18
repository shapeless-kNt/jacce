#include "ModemLineReader.h"

namespace jacce::modem {

void ModemLineReader::reset() {
    len_ = 0;
    overflow_ = false;
    expect_prompt_ = false;
}

void ModemLineReader::push(const uint8_t* data, size_t len, Sink& sink) {
    for (size_t i = 0; i < len; ++i) {
        const char c = static_cast<char>(data[i]);
        if (c == '\r' || c == '\n') {
            if (overflow_) {
                ++dropped_;
            } else if (len_ > 0) {
                const std::string_view line(buf_, len_);
                len_ = 0;
                sink.onLine(line);
            }
            len_ = 0;
            overflow_ = false;
            continue;
        }
        if (overflow_) continue;
        if (len_ == kLimitLine) {
            overflow_ = true;
            len_ = 0;
            continue;
        }
        buf_[len_++] = c;

        if (expect_prompt_ && len_ == 2 && buf_[0] == '>' && buf_[1] == ' ') {
            len_ = 0;
            expect_prompt_ = false;
            sink.onPrompt();
        }
    }
}

}

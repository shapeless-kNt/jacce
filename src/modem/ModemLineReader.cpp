#include "ModemLineReader.h"
#include <cstring>
#include <new>

namespace jacce::modem {

void ModemLineReader::reset() {
    extended_ = false;
    long_line_.reset();
    len_ = 0;
    overflow_ = false;
    expect_prompt_ = false;
    prompt_space_ = false;
}

void ModemLineReader::extended(bool on) {
    // On timeout drain an unterminated record up to its delimiter. Never
    // interpret the tail of a scan as a reply to the following request.
    if (!on && extended_ && len_) {
        len_ = 0;
        overflow_ = true;
        long_line_.reset();
    }
    extended_ = on;
}

void ModemLineReader::push(const uint8_t* data, size_t len, Sink& sink) {
    for (size_t i = 0; i < len; ++i) {
        const char c = static_cast<char>(data[i]);
        if (prompt_space_) {
            prompt_space_ = false;
            if (c == ' ') continue;
        }
        if (c == '\r' || c == '\n') {
            if (overflow_) {
                ++dropped_;
            } else if (len_ > 0) {
                auto storage = std::move(long_line_);
                const std::string_view line(storage ? storage.get() : buf_, len_);
                len_ = 0;
                sink.onLine(line);
            }
            len_ = 0;
            long_line_.reset();
            overflow_ = false;
            continue;
        }
        if (overflow_) continue;
        if (len_ == kLimitLine && extended_) {
            long_line_.reset(new(std::nothrow) char[kLimitExtended]);
            if (long_line_) std::memcpy(long_line_.get(), buf_, len_);
        }
        if (len_ == (long_line_ ? kLimitExtended : kLimitLine)) {
            overflow_ = true;
            len_ = 0;
            continue;
        }
        // A prompt is not a line. Do not wait for a space or CRLF that
        // might never arrive, and never match '>' in the middle of a URC.
        if (expect_prompt_ && len_ == 0) {
            if (c == ' ' || c == '\t') continue;
            if (c == '>') {
                expect_prompt_ = false;
                prompt_space_ = true;
                sink.onPrompt();
                continue;
            }
        }
        (long_line_ ? long_line_.get() : buf_)[len_++] = c;
    }
}

}

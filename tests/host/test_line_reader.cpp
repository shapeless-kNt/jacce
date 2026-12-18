#include <string>
#include <vector>

#include "ModemLineReader.h"
#include "check.h"

using jacce::modem::ModemLineReader;

namespace {

struct Collect : ModemLineReader::Sink {
    std::vector<std::string> lines;
    int prompts = 0;
    void onLine(std::string_view l) override { lines.emplace_back(l); }
    void onPrompt() override { ++prompts; lines.emplace_back("<PROMPT>"); }
};

void feed(ModemLineReader& r, Collect& c, const std::string& s) {
    r.push(reinterpret_cast<const uint8_t*>(s.data()), s.size(), c);
}

}

TEST(splits_crlf_and_skips_empty_lines) {
    ModemLineReader r;
    Collect c;

    feed(r, c, "\r\n+CSQ: 31,99\r\n\r\nOK\r\n");
    CHECK_EQ(c.lines.size(), 2u);
    CHECK_EQ(c.lines[0], std::string("+CSQ: 31,99"));
    CHECK_EQ(c.lines[1], std::string("OK"));
}

TEST(lines_split_across_pushes) {
    ModemLineReader r;
    Collect c;
    feed(r, c, "\r\n+CMTI: \"S");
    CHECK(c.lines.empty());
    feed(r, c, "M\",3\r");
    feed(r, c, "\n");
    CHECK_EQ(c.lines.size(), 1u);
    CHECK_EQ(c.lines[0], std::string("+CMTI: \"SM\",3"));
}

TEST(lone_cr_or_lf_terminate) {
    ModemLineReader r;
    Collect c;
    feed(r, c, "RING\rOK\nBUSY\r\r\n");
    CHECK_EQ(c.lines.size(), 3u);
    CHECK_EQ(c.lines[2], std::string("BUSY"));
}

TEST(overlong_line_dropped_whole_and_resyncs) {
    ModemLineReader r;
    Collect c;
    std::string big(ModemLineReader::kLimitLine + 100, 'A');
    big += "OK";
    feed(r, c, "\r\n" + big + "\r\nRING\r\n");
    CHECK_EQ(c.lines.size(), 1u);
    CHECK_EQ(c.lines[0], std::string("RING"));
    CHECK_EQ(r.droppedLines(), 1u);
}

TEST(line_of_exactly_max_is_kept) {
    ModemLineReader r;
    Collect c;
    const std::string exact(ModemLineReader::kLimitLine, 'B');
    feed(r, c, exact + "\r\n");
    CHECK_EQ(c.lines.size(), 1u);
    CHECK_EQ(c.lines[0].size(), ModemLineReader::kLimitLine);
    feed(r, c, exact + "C\r\n");
    CHECK_EQ(c.lines.size(), 1u);
}

TEST(prompt_only_when_armed) {
    ModemLineReader r;
    Collect c;
    feed(r, c, "\r\n> ");
    CHECK_EQ(c.prompts, 0);
    feed(r, c, "\r\n");
    CHECK_EQ(c.lines.size(), 1u);
    CHECK_EQ(c.lines[0], std::string("> "));

    r.expectPrompt(true);
    feed(r, c, "\r\n>");
    CHECK_EQ(c.prompts, 0);
    feed(r, c, " ");
    CHECK_EQ(c.prompts, 1);
    CHECK(!r.expectingPrompt());

    feed(r, c, "\r\n+CMGS: 46\r\n\r\nOK\r\n");
    CHECK_EQ(c.lines.back(), std::string("OK"));
}

TEST(nul_and_binary_bytes_stay_inside_the_line) {
    ModemLineReader r;
    Collect c;
    const uint8_t raw[] = {'+', 'C', 'L', 'I', 'P', ':', 0x00, 0xFF, 0x1A, '\r', '\n'};
    r.push(raw, sizeof raw, c);
    CHECK_EQ(c.lines.size(), 1u);
    CHECK_EQ(c.lines[0].size(), 9u);
}

int main() { return jacce_test::runAll(); }

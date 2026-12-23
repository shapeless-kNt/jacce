#include "check.h"
#include "protocol/RrcSlash.h"
#include "protocol/RrcReplyLog.h"

using namespace handheld::rrc;
using K = SlashKind;

TEST(who_always_names_a_room) {
    for (const char* command : {"/who", "/WHO #room", "/who Room", "/names", " \t/names #ROOM "}) {
        auto q = parseSlash(command, "room");
        CHECK(q.kind == K::Who);
        CHECK_EQ(q.room, std::string("room"));
        CHECK_EQ(q.body, std::string("/who room"));
    }
    CHECK_EQ(parseSlash("/who #next", "room").body, std::string("/who next"));
    CHECK(parseSlash("/who", "").kind == K::Invalid);
    CHECK(parseSlash("/who #", "room").kind == K::Invalid);
    CHECK(parseSlash("/who room other", "room").kind == K::Invalid);
}

TEST(room_and_hub_commands_are_distinct_from_public_text) {
    CHECK(parseSlash("ordinary /who", "room").kind == K::Text);
    CHECK(parseSlash("/list", "room").kind == K::Directory);
    CHECK(parseSlash("/ping", "room").kind == K::Ping);
    CHECK(parseSlash("/help", "room").kind == K::Hub);
    auto emote = parseSlash("/me waves", "room");
    CHECK(emote.kind == K::Emote);
    CHECK_EQ(emote.body, std::string("waves"));
    auto join = parseSlash("/join #Camp token", "room");
    CHECK(join.kind == K::Join);
    CHECK_EQ(join.room, std::string("camp"));
    CHECK_EQ(join.body, std::string("token"));
    CHECK(parseSlash("/part", "room").kind == K::Leave);
    CHECK_EQ(parseSlash("/leave #camp", "room").room, std::string("camp"));
    CHECK_EQ(parseSlash("/topic", "room").body, std::string("/topic room"));
    CHECK_EQ(parseSlash("/topic camp", "room").body, std::string("/topic camp"));
    CHECK_EQ(parseSlash("/topic #Camp Evening meeting", "room").body, std::string("/topic camp Evening meeting"));
    for (const char* cmd : {"/nick Name", "/clear", "/connect", "/disconnect", "/quit"})
        CHECK(parseSlash(cmd, "room").kind == K::Local);
    for (const char* cmd : {"/stats", "/reload", "/mode #camp +m", "/op #camp user", "/kick #camp user",
                            "/register #camp", "/ban #camp list", "/invite #camp list", "/custom verb"}) {
        const auto q = parseSlash(cmd, "room");
        CHECK(q.kind == K::Hub && q.room.empty() && q.body.front() == '/');
    }
    CHECK_EQ(parseSlash("/mode #Camp +k AbC", "room").body, std::string("/mode Camp +k AbC"));
}

TEST(hub_commands_preserve_targets_and_case) {
    for (const char* verb : {"/op", "/deop", "/voice", "/devoice", "/invite", "/kick"}) {
        const auto q = parseSlash(std::string(verb) + " #Camp Bob", "other");
        CHECK(q.kind == K::Hub && q.room.empty());
        CHECK_EQ(q.body, std::string(verb) + " Camp Bob");
    }
    for (const char* line : {"/whois Bob", "/stats", "/kline list"}) {
        const auto q = parseSlash(line, "other");
        CHECK(q.kind == K::Hub && q.room.empty());
        CHECK_EQ(q.body, std::string(line));
    }
}

TEST(malformed_or_private_input_cannot_fall_back_to_room_chat) {
    for (const char* cmd : {"/", "//", " /msg", " /w #room secret", "/msg target /stats", "/join",
                            "/me", "/who\nsecret", "/join ##camp key", " / invalid", "/part #room reason"})
        CHECK(parseSlash(cmd, "room").kind == K::Invalid);
    CHECK(parseSlash(std::string(" /msg user\0hidden", 17), "room").kind == K::Invalid);
    CHECK(parseSlash("/join " + std::string(65, 'a'), "room").kind == K::Invalid);
    CHECK(parseSlash("/join room " + std::string(161, 'x'), "room").kind == K::Invalid);
    for (const char* prefix : {"/msg ", "/w ", "/notice ", "/whisper ", "/pm ", "/privmsg ", "/dm ", "/query "}) {
        auto q = parseSlash(std::string(prefix) + "@Alice Private text", "room");
        CHECK(q.kind == K::Private && q.room.empty());
        CHECK_EQ(q.target, std::string("Alice"));
        CHECK_EQ(q.body, std::string("Private text"));
    }
}

TEST(exact_unambiguous_nickname_required_for_private_delivery) {
    PersonView people[2]{};
    uint8_t recipient[16]{};
    people[0].identity[0] = 4;
    people[1].identity[0] = 9;
    std::strcpy(people[0].nickname, "Ada");
    std::strcpy(people[1].nickname, "Anna");
    CHECK(uniqueRecipient("ADA", people, 2, recipient));
    CHECK_EQ(recipient[0], 4);
    CHECK(!uniqueRecipient("Ad", people, 2, recipient));
    CHECK(!uniqueRecipient("unknown", people, 2, recipient));
    std::strcpy(people[1].nickname, "ada");
    CHECK(!uniqueRecipient("Ada", people, 2, recipient));
}

TEST(hub_and_direct_replies_survive_multi_packet_bursts_without_truncation) {
    ReplyLog log;
    ReplyView value, rows[2];
    CHECK_EQ(log.read(0, rows, 2), 0u);
    std::memset(value.text, 'a', PacketCapacity);
    for (uint8_t i = 1; i <= ReplyLog::Capacity; ++i) {
        uint8_t key[16]{i};
        value.text[PacketCapacity-1] = char('A' + i);
        value.kind = i == 2 ? ReplyKind::Direct : ReplyKind::Hub;
        CHECK(log.append(key, value));
        CHECK(!log.append(key, value));
    }
    CHECK_EQ(log.revision(), ReplyLog::Capacity);
    for (uint32_t cursor = 0; cursor < log.revision(); cursor += 2) {
        CHECK_EQ(log.read(cursor, rows, 2), 2u);
        CHECK_EQ(rows[0].sequence, cursor + 1);
        CHECK_EQ(rows[1].sequence, cursor + 2);
        CHECK_EQ(std::strlen(rows[0].text), PacketCapacity);
        CHECK_EQ(rows[1].text[PacketCapacity-1], char('A' + cursor + 2));
        if (!cursor) CHECK(rows[1].kind == ReplyKind::Direct);
    }
    uint8_t next[16]{255};
    CHECK(log.append(next, value));
    CHECK_EQ(log.read(0, rows, 2), 2u);
    CHECK_EQ(rows[0].sequence, 2u);
    log.clear();
    CHECK_EQ(log.revision(), 0u);
    CHECK_EQ(log.read(0, rows, 2), 0u);
}

int main() { return jacce_test::runAll(); }

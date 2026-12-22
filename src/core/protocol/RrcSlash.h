#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

namespace handheld::rrc {

enum class SlashKind { Text, Invalid, Local, Join, Leave, Emote, Private, Who, Directory, Topic, Ping, Hub };
struct SlashCommand {
    SlashKind kind = SlashKind::Invalid;
    std::string verb, room, target, body;
};

namespace slash {
inline void trim(std::string_view& text) {
    const auto start = text.find_first_not_of(" \t\r\n");
    text.remove_prefix(start == text.npos ? text.size() : start);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' ||
                             text.back() == '\n' || text.back() == '\r')) text.remove_suffix(1);
}
inline std::string word(std::string_view& text) {
    auto n = text.find_first_of(" \t");
    if (n == text.npos) n = text.size();
    std::string result(text.substr(0, n));
    text.remove_prefix(n);
    trim(text);
    return result;
}
inline void lower(std::string& value) {
    for (char& c : value) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
}
inline std::string room(std::string value) {
    if (!value.empty() && value.front() == '#') value.erase(0, 1);
    lower(value);
    return value;
}
inline bool validRoom(const std::string& room) {
    return !room.empty() && room.size() <= 64 && room.front() != '#' &&
           room.find_first_of(" \t\r\n") == std::string::npos;
}
inline bool takesRoom(const std::string& verb) {
    return verb == "kick" || verb == "register" || verb == "unregister" || verb == "mode" ||
           verb == "op" || verb == "deop" || verb == "voice" || verb == "devoice" ||
           verb == "ban" || verb == "invite";
}
}

// Only Text may enter normal room delivery. In particular, malformed commands
// and private-message errors never fall back to a public MSG.
inline SlashCommand parseSlash(std::string_view input, std::string_view current) {
    SlashCommand cmd;
    slash::trim(input);
    if (input.empty() || input.find('\0') != input.npos) return cmd;
    if (input.front() != '/') {
        cmd.kind = SlashKind::Text;
        return cmd;
    }
    input.remove_prefix(1);
    if (input.find_first_of("\r\n") != input.npos) return cmd;
    cmd.verb = slash::word(input);
    slash::lower(cmd.verb);
    const auto& verb = cmd.verb;
    if (verb.empty() || verb.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-.") != verb.npos) return cmd;
    if (verb == "nick" || verb == "clear" || verb == "quit" || verb == "disconnect" || verb == "connect") {
        cmd.kind = SlashKind::Local;
        cmd.body = input;
    } else if (verb == "me") {
        if (input.empty()) return cmd;
        cmd.kind = SlashKind::Emote;
        cmd.room = current;
        cmd.body = input;
    } else if (verb == "msg" || verb == "w" || verb == "whisper" || verb == "privmsg" ||
               verb == "pm" || verb == "notice" || verb == "dm" || verb == "query") {
        cmd.target = slash::word(input);
        if (!cmd.target.empty() && cmd.target.front() == '@') cmd.target.erase(0, 1);
        if (cmd.target.empty() || cmd.target.size() > 32 || cmd.target.front() == '#' ||
            input.empty() || input.front() == '/') return cmd;
        cmd.kind = SlashKind::Private;
        cmd.body = input;
    } else if (verb == "join") {
        cmd.room = slash::room(slash::word(input));
        if (!slash::validRoom(cmd.room) || input.size() > 160) return cmd;
        cmd.kind = SlashKind::Join;
        cmd.body = input;
    } else if (verb == "part" || verb == "leave" || verb == "who" || verb == "names") {
        cmd.room = input.empty() ? std::string(current) : slash::room(slash::word(input));
        if (!slash::validRoom(cmd.room) || !input.empty()) return cmd;
        cmd.kind = verb == "who" || verb == "names" ? SlashKind::Who : SlashKind::Leave;
        if (cmd.kind == SlashKind::Who) cmd.body = "/who " + cmd.room;
    } else if (verb == "topic") {
        cmd.room = input.empty() ? std::string(current) : slash::room(slash::word(input));
        if (!slash::validRoom(cmd.room)) return cmd;
        cmd.kind = SlashKind::Topic;
        cmd.body = "/topic " + cmd.room;
        if (!input.empty()) { cmd.body += ' '; cmd.body += input; }
    } else if (verb == "list" && input.empty()) {
        cmd.kind = SlashKind::Directory;
        cmd.body = "/list";
    } else if (verb == "ping" && input.empty()) {
        cmd.kind = SlashKind::Ping;
        cmd.body = "/ping";
    } else {
        cmd.kind = SlashKind::Hub;
        cmd.body = "/" + verb;
        if (slash::takesRoom(verb) && !input.empty() && input.front() == '#') input.remove_prefix(1);
        if (!input.empty()) { cmd.body += ' '; cmd.body += input; }
    }
    return cmd;
}

template<class Person>
inline bool uniqueRecipient(std::string name, const Person* rows, size_t count, uint8_t out[16]) {
    slash::lower(name);
    const Person* match = nullptr;
    for (size_t i = 0; i < count; ++i) {
        std::string nick(rows[i].nickname, strnlen(rows[i].nickname, sizeof rows[i].nickname));
        slash::lower(nick);
        if (nick.empty() || nick != name) continue;
        if (match && std::memcmp(match->identity, rows[i].identity, 16)) return false;
        match = rows + i;
    }
    if (!match) return false;
    std::memcpy(out, match->identity, 16);
    return true;
}

}

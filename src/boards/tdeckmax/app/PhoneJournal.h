#pragma once
#include <ArduinoJson.h>
#include <functional>
namespace jacce::fw::phonejournal {
enum class Kind { Inbox, Outbox, Calls };

bool append(Kind kind, const JsonDocument& doc, const char* dedup = nullptr, bool* internal = nullptr);
void read(Kind kind, const std::function<void(const JsonDocument&)>& visit);
}

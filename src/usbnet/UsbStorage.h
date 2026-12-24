#pragma once
#include <cstdint>
#include <string>
namespace fs { class FS; }
namespace jacce::fw::drives {
bool consume();
void arm();
void reportLastSession();
bool returnedFromEject();
void run(bool (*pump)());
bool mountInternal();
uint64_t recordingBytes(bool internal);
fs::FS* filesystem(const std::string& path);
const char* localPath(const std::string& path);
}

#pragma once
#include <cstdint>

namespace handheld {

enum class ScanResult : uint8_t { Pending, Ready, Cancelled, Failed, NoMemory };
}

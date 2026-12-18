#pragma once

#include <cstdint>

namespace jacce::ui::boot {

enum class StageResult : uint8_t { Ok, Failed };

constexpr uint8_t kLimitStages = 10;

void show(const char* const* labels, uint8_t count, const char* version);

void stageBegin(uint8_t index);

void stageEnd(uint8_t index, StageResult result, const char* detail = nullptr);

void finish();

uint8_t failedCount();

}

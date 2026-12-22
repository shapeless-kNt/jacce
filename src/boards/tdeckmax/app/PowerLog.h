#pragma once

#include <cstddef>
#include <cstdint>

#include "hal/FuelGauge.h"
#include "power/PowerRow.h"

namespace jacce::fw::powerlog {

void enable(bool enabled);
void sample(const hal::GaugeReading* r);

void tick(uint32_t now_ms, int64_t utc, const power::PowerState& s, uint32_t epd_total);

void flush();

void print();

void tail(size_t rows);

}

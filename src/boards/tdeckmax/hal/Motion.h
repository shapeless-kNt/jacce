#pragma once
#include <cstdint>
namespace jacce::hal::motion {
struct Reading {bool ready=false,steps=false,fall=false,wake=false,still=false;uint32_t count=0,wakeEvent=0,fallEvent=0;};
void restoreSteps();
bool flushForBackup();
bool begin();
void end();
void configure(bool step,bool wake,bool fall,uint32_t latency);
void poll(uint32_t now);
uint32_t idleBudgetMs(uint32_t now);
Reading reading();
bool rawActive();
void resetSteps();
}

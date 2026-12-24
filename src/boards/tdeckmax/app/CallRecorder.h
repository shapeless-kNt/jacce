#pragma once
#include "ui/CallRecording.h"
#include <atomic>
namespace jacce::fw::rec {
using namespace jacce::calls;
extern std::atomic<Phase> phase;
extern std::atomic<uint32_t> duration;
extern std::atomic<bool> managing,privatePlay;
bool settings(Policy&,bool);
bool begin(const Policy&,uint32_t token,bool incoming,const std::string&,int64_t);
bool manage(Action,const std::vector<std::string>&,const Policy&,int64_t);
std::vector<Item> items();
Status status();
ModemDrive drive();
}

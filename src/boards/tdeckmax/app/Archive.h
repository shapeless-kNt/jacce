#pragma once
#include <string>
#include <vector>
#include "core/storage/RrcRecord.h"
namespace jacce::fw::phonejournal {
namespace disk=handheld::storage::rrc;
bool archiveRoom(const disk::Record&);
void archivedRows(const disk::Context&,std::vector<disk::Selector>&,uint32_t deleted,bool clear=false);
bool archivedMessage(const disk::Context&,uint32_t,disk::Record&);
bool pageCache(const char*,std::string&,bool);
void logLine(unsigned channel,const std::string& value);
void flushLogs(unsigned now);
std::string logPage(unsigned channel,unsigned index);
}

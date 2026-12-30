#pragma once
#include <string>
#include "ui/UtilityCore.h"
#include "ui/UtilityJobs.h"
#include "ui/VoiceNote.h"
#include "ui/DataUsage.h"
namespace jacce::fw::utilityworker {
using utility::Mode;
bool start(Mode,const std::string&,const std::string& dest={},const std::vector<std::string>* files=nullptr,bool cut=false);
void stop();
void stop(unsigned mode);
void stopAudio();
void stopRecording();
void stopNetwork();
note::State noteState();
void noteControl(int seconds);
bool recording();
bool alarmPlaying();
bool audioActive();
bool active();
bool networkActive();
uint32_t lastAudioProgress();
int status(unsigned mode);
utility::Error error(unsigned mode);
std::string result(unsigned mode);
// Includes dedicated stack storage and retained result buffers. Network
// libraries and the UI account for their own memory separately.
size_t taskBytes(unsigned mode);
size_t feedBytes();
bool releaseFeed();
bool reserveFeed(std::string& data,size_t n) noexcept;
// Local, idle only. 32 entries on success, 0 invalid, -1 busy,
// -2 no memory, -3 timeout. Never opens a socket or publishes data.
int feedSelfTest();
// Asynchronous HTTPS diagnostic. Feed IDs 1 through 3 are each
// allowed once per boot. Reports lengths and counts only. The stack minimum
// is in bytes over the life of the shared RSS task.
bool startPublicFeed(unsigned id,const char* ifname);
// 0 pending, 1 complete, -1 idle, -2 cancelled, -3 clock, -4 connection,
// -5 TLS, -6 HTTP, -7 incomplete, -8 no entries, -9 memory.
int publicFeedResult(size_t& bytes,unsigned& items,unsigned& summaries,unsigned& stackFree);
void cancelPublicFeed();
utility::StreamInfo streamInfo();
void resetStream();
}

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
utility::StreamInfo streamInfo();
void resetStream();
}

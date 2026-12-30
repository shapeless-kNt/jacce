#pragma once
#include "ui/SshClient.h"
namespace jacce::fw::sshworker{
inline constexpr unsigned stackBytes=16384;
bool start(ssh::Config&,const char* iface);
void stop();
size_t cacheBytes();
void discard();
bool send(const std::string&);
ssh::Snapshot snapshot();
bool active();
}

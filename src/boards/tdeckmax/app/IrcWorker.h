#pragma once
#include "ui/Irc.h"
namespace jacce::fw::ircworker {
inline constexpr unsigned stackBytes=16384;
bool cycle(unsigned,const std::string&);
bool reconnect(unsigned);
bool start(const irc::Config&, const char* iface);
bool active(unsigned network=irc::networks);
bool pendingEvents();
void stop(unsigned network=irc::networks);
bool send(unsigned network,const std::string&);
bool read(irc::Event&);
}

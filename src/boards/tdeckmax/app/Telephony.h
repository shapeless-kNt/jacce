#pragma once
#include "modem/NativeAudio.h"
#include "modem/SimServices.h"

#include <cstdint>
#include <string>
#include <vector>

#include "ModemEvents.h"

namespace jacce::hal {
class Xl9555;
}

namespace jacce::fw::phone {
extern modem::NativeAudio nativeAudio;
void wakeAudio();

bool wantedAtBoot(bool serviceMode);
bool begin(hal::Xl9555& io, bool enable);
bool running();
bool off();
bool modemMaySleep();
void setStandby(bool enabled);
uint32_t ringEdges();

void speaker(hal::Xl9555& io, bool on);

void drain(std::vector<modem::ModemEvent>& out);

bool dial(const std::string& number);
bool answer();
bool hangUp();
bool dtmf(char digit);
bool setMute(bool mute);
bool setVolume(uint8_t level);
bool simService(modem::SimAction action,const std::string& code={},const std::string& next={});
bool sendSms(const std::string& number, const std::string& text, uint32_t client_id);
bool setPower(bool on);

bool dataStarting();
void setDataRecoveryAllowed(bool allowed);
bool dataUp();
bool dataDown();

bool pdp(const std::string& apn);

}

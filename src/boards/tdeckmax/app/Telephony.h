#pragma once
#include "power/ModemPath.h"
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
bool begin(hal::Xl9555& io, bool enable, void (*notifyUi)());
bool running();
bool configuring();
bool networkCommandPending();
enum class ReadResult : uint8_t { Pending, Ready, Busy, Error };
bool requestBackupRead();
ReadResult pollBackupRead(uint8_t& volume);
void cancelBackupRead();
bool off();
bool acquireModem(bool (*connected)());
void modemResetWindow(bool enabled);
bool modemUartFault();
void releaseModem();
bool modemMaySleep();
power::DtrTimes dtrTimes();
power::ModemPath standbyPath();
// UI scheduling only. Never release the UART sleep lock based on this.
bool parkedUiIdle();
bool directUiIdle();
void setStandby(bool enabled, uint32_t intervalMs);
uint32_t ringEdges();

void speaker(hal::Xl9555& io, bool on);
void serviceMute(hal::Xl9555& io);

void drain(std::vector<modem::ModemEvent>& out);

bool dial(const std::string& number);
bool dialEmergency(const std::string& number);
bool answer();
bool hangUp();
bool dtmf(char digit);
bool setMute(bool mute);
bool setVolume(uint8_t level);
constexpr uint8_t toolId(modem::SimAction action) {
    switch (action) {
        case modem::SimAction::RecoverNetwork:
        case modem::SimAction::RadioMode: return 11;
        case modem::SimAction::ScanOperators: return 12;
        case modem::SimAction::SelectOperator: return 13;
        case modem::SimAction::AtCommand: return 14;
        default: return 0;
    }
}
bool validTool(modem::SimAction action,const std::string& code,const std::string& next);
bool toolLinkIdle();
// The modem task checks AUTO again and commits a per-SIM rollback
// receipt before transmitting. RadioMode reports the verified CNMP:
// 13 for DCS, 2 for directed selection with unchanged AUTO and bands.
bool trialGsm(bool manual=false);
// Stop entering the trial, including a request still queued for dispatch.
// The modem task retains responsibility for any required rollback.
void cancelTrialGsm();
bool trialGsmPending();
uint32_t trialGsmFlags();
int trialCme();
uint32_t radioTimeouts();
bool simService(modem::SimAction action,const std::string& code={},const std::string& next={});
bool sendSms(const std::string& number, const std::string& text, uint32_t client_id);
bool setPower(bool on);
// Explicit user retry only. The modem task checks the rail a second time.
bool retryPower();

bool dataStarting();
void setDataRecoveryAllowed(bool allowed);
bool dataUp();
bool dataDown();

bool pdp(const std::string& apn);

}

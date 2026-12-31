#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include "Backend.h"
#include "Model.h"
#include "lvgl.h"

namespace jacce::ui::shell {

struct Hooks {

    void (*request_full_refresh)() = nullptr;

    void (*typing)() = nullptr;
    void (*arcade)(bool) = nullptr;
    void (*interaction)() = nullptr;
    void (*transition)(bool game) = nullptr;
    void (*slideAccepted)() = nullptr;
};

struct Options {
    bool start_locked = true;
    bool auto_lock = true;
    const char* version = "";
};

void start(Backend& be, lv_indev_t* keypad, const Hooks& hooks, const Options& opt);
void stop();
bool running();
bool ownerUnlocked();
const char* currentAppId();
model::GaugeView gaugeView();
bool quietMode();
bool sleepTickOptional();
bool idlePage();
void tick(uint32_t now_ms);

bool key(uint32_t key);
// The passive lock face and sleep artwork do not accept keyboard input.
bool keysPaused();

constexpr uint32_t kTerminalChord = 0x1000000;
constexpr uint32_t kKeyMic = 0xE000;

enum class TouchKey : uint8_t { Left, Center, Right };
void touchKey(TouchKey k);
void activity();
void userInput();
void keyboardTyping();

void sideButton();
void sideButton(uint32_t now_ms);

void scrollPage(int dir);

model::Model& model();
Backend& backend();
int64_t now();
uint32_t uptimeMs();
void defer(std::function<void()> fn);
void openApp(const char* id);
void taskManager();
void memoryPressure();
void home();
void back();
void lock();
// UI thread only, outside input and display callbacks.
void lockNow();
bool requestPasscodeChange(const std::string& current,const std::string& next);
void openConversation(uint32_t conv);
void openContact(uint32_t contact);
void newContact(const model::Contact& draft);
void compose(model::Kind kind, const std::string& address, const std::string& title);
void dial(const std::string& number);
bool canReadMessages();
void toast(std::string_view title, std::string_view text);
void toast(const char* title, const char* text);
void sync();
const char* version();
void requestFullRefresh();
void refreshOpportunity(bool game=false);
bool menuAudioAllowed();
// A consumed contact must not reach LVGL. An ignored contact also skips
// activity, feedback and the switch to high-rate scanning.
bool pointerSample(int x,int y,bool down,bool* ignored=nullptr);
void arcadeMode(bool on);
void settingsChanged();

void usbOptions();
void powerMenu();
void mobileMenu(bool quick);
bool canSelectTechnology(int code);
void selectTechnology(int code,bool quick=false);
void powerOffFailed(const std::string& why);

}

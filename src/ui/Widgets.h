#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "lvgl.h"

namespace jacce::ui::w {

using Fn = std::function<void()>;

constexpr lv_coord_t kScreenW = 240;
constexpr lv_coord_t kScreenH = 320;
constexpr lv_coord_t kBarH = 22;

void init();

void on(lv_obj_t* obj, lv_event_code_t code, Fn fn);
inline void onClick(lv_obj_t* obj, Fn fn) { on(obj, LV_EVENT_CLICKED, std::move(fn)); }

lv_obj_t* page(lv_obj_t* parent);

lv_obj_t* header(lv_obj_t* parent, const std::string& title, const char* action = nullptr, Fn on_action = {});

bool headerHelp(lv_obj_t* header, const std::string& extra);
bool helpOpen();
lv_obj_t* helpBody();
void closeHelp();

lv_obj_t* scrollBody(lv_obj_t* parent);

lv_obj_t* buttonRow(lv_obj_t* parent);

lv_obj_t* label(lv_obj_t* parent, const std::string& text, const lv_font_t* font = nullptr, bool wrap = true);
lv_obj_t* section(lv_obj_t* parent, const std::string& text);

lv_obj_t* row(lv_obj_t* parent, const std::string& title, const std::string& sub, const std::string& right, Fn fn);

lv_obj_t* iconRow(lv_obj_t* parent, unsigned glyph, const std::string& title, const std::string& sub,
                  const std::string& right, Fn fn, uint32_t unread = 0);

lv_obj_t* valueRow(lv_obj_t* parent, const std::string& label, const std::string& value, Fn fn);

lv_obj_t* button(lv_obj_t* parent, const std::string& text, Fn fn, bool primary = false);

lv_obj_t* tag(lv_obj_t* parent, const char* text);

lv_obj_t* textarea(lv_obj_t* parent, const char* placeholder, bool one_line);

void keypadStyle(lv_obj_t* pad);

void keyboardSync();
void keyboardClose();
void keyboardAlternative(lv_obj_t* field, lv_obj_t* numeric_pad);
void keyboardDedicated(lv_obj_t* field);

void confirm(const std::string& title, const std::string& body, const char* ok, Fn on_ok,
             const char* cancel = "Cancel");
struct QuickTile {std::string icon,label;Fn toggle;bool selected=false;};
void notice(const std::string& title,const std::string& body);
void quickPanel(const std::string& title,const std::vector<QuickTile>& tiles,
                uint8_t volume,Fn down,Fn up,uint8_t light,Fn dim,Fn brighten);
void choose(const std::string& title, const std::vector<std::pair<std::string, Fn>>& options);
enum class UsbChoice : uint8_t { Closed, Waiting, ChargeOnly, SerialPort, Storage };
void usbPrompt(const std::string& title, const char* hint, UsbChoice preferred);
UsbChoice usbChoice();
lv_obj_t* usbInput();
void usbCountdown(const std::string& caption);
void usbSubmit();
bool modalOpen();
bool noticeOpen();
void closeModal();

void setKeypad(lv_indev_t* kp);

lv_group_t* newPageGroup();
int focusedIndex();
void focusIndex(int i);
lv_obj_t* focused();

}

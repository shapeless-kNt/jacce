#pragma once

#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "lvgl.h"
#include "WidgetFn.h"

namespace jacce::ui::w {

constexpr lv_coord_t kScreenW = 240;
constexpr lv_coord_t kScreenH = 320;
constexpr lv_coord_t kBarH = 22;

void init();

void on(lv_obj_t* obj, lv_event_code_t code, Fn fn);
inline void onClick(lv_obj_t* obj, Fn fn) { on(obj, LV_EVENT_CLICKED, std::move(fn)); }

lv_obj_t* page(lv_obj_t* parent);

lv_obj_t* header(lv_obj_t* parent, std::string_view title, const char* action = nullptr, Fn on_action = {});

bool headerHelp(lv_obj_t* header, const std::string& extra);
bool helpOpen();
lv_obj_t* helpBody();
void closeHelp();

lv_obj_t* scrollBody(lv_obj_t* parent);

lv_obj_t* buttonRow(lv_obj_t* parent);

lv_obj_t* label(lv_obj_t* parent, std::string_view text, const lv_font_t* font = nullptr, bool wrap = true);
lv_obj_t* section(lv_obj_t* parent, std::string_view text);

lv_obj_t* row(lv_obj_t* parent, std::string_view title, std::string_view sub, std::string_view right, Fn fn);

lv_obj_t* iconRow(lv_obj_t* parent, unsigned glyph, std::string_view title, std::string_view sub,
                  std::string_view right, Fn fn, uint32_t unread = 0);

// The renderer measures NUL-terminated strings. Only borrow full strings or C
// strings during the call, never arbitrary substrings. Preserve the actual
// length for row rendering even if an input string contains embedded NULs.
class RowText {
    std::string_view text_;
public:
    RowText(const char* text) : text_(text) {}
    RowText(const std::string& text) : text_(text.c_str(), text.size()) {}
    const char* c_str() const { return text_.data(); }
    bool empty() const { return text_.empty(); }
    operator std::string_view() const { return text_; }
};
lv_obj_t* valueRow(lv_obj_t* parent, RowText label, RowText value, Fn fn);

lv_obj_t* latestButton(lv_obj_t* bar, Fn fn);
void showLatest(lv_obj_t* button, lv_obj_t* view, bool more = false);
void scrollEnd(lv_obj_t* view);
lv_obj_t* button(lv_obj_t* parent, std::string_view text, Fn fn, bool primary = false);

lv_obj_t* tag(lv_obj_t* parent, const char* text);

lv_obj_t* textarea(lv_obj_t* parent, const char* placeholder, bool one_line);

void keypadStyle(lv_obj_t* pad);
// Shared screen coordinates in Phone, the emergency dialler and active calls.
constexpr lv_coord_t kPhonePadTop = 114, kPhonePadHeight = 144;
// An empty plus action selects DTMF (no international prefix).
lv_obj_t* phoneKeypad(lv_obj_t* parent, Fn plus);
lv_obj_t* phoneErase(lv_obj_t* parent, Fn backspace, Fn clear);


void keyboardSync();
void keyboardClose();
void keyboardAlternative(lv_obj_t* field, lv_obj_t* numeric_pad);
void keyboardDedicated(lv_obj_t* field);

void confirm(std::string_view title, std::string_view body, const char* ok, Fn on_ok,
             const char* cancel = "Cancel");
struct QuickTile {std::string icon,label;Fn toggle;bool selected=false;};
lv_obj_t* taskPanel(const char* title,const char* stats,const char* page,Fn prev,Fn next,Fn refresh);
void taskRow(lv_obj_t* box,unsigned row,const char* name,const char* info,Fn open,Fn close);
void finishTasks();
void notice(std::string_view title,std::string_view body);
void quickPanel(const std::string& title,const std::vector<QuickTile>& tiles,
                uint8_t volume,Fn down,Fn up,uint8_t light,Fn dim,Fn brighten);
void choose(std::string_view title, const std::vector<std::pair<std::string, Fn>>& options);
// Braced menus borrow stable labels until row creation. The widget owns
// its callback afterwards. Dynamically assembled menus keep the vector API.
struct Choice { std::string_view text; Fn action; };
lv_obj_t* compact(lv_obj_t*,std::string_view,Fn,int width);
void fileActions(std::string_view info,std::initializer_list<Choice>);
void choose(std::string_view title, const Choice* options, size_t count);
void choose(std::string_view title, std::initializer_list<Choice> options);
enum class UsbChoice : uint8_t { Closed, Waiting, ChargeOnly, SerialPort, Storage };
void usbPrompt(const std::string& title, const char* hint, UsbChoice preferred);
UsbChoice usbChoice();
lv_obj_t* usbInput();
void usbCountdown(const std::string& caption);
void usbSubmit();
bool modalOpen();
bool noticeOpen();
void closeModal();

// Share length handling for the common C-string and translation paths.
lv_obj_t* label(lv_obj_t* parent, const char* text, const lv_font_t* font = nullptr, bool wrap = true);
lv_obj_t* section(lv_obj_t* parent, const char* text);
lv_obj_t* button(lv_obj_t* parent, const char* text, Fn fn, bool primary = false);
lv_obj_t* row(lv_obj_t* parent, const char* title, const char* sub, const char* right, Fn fn);
lv_obj_t* header(lv_obj_t* parent, const char* title, const char* action = nullptr, Fn on_action = {});
void notice(const char* title, const char* body);
void confirm(const char* title, const char* body, const char* ok, Fn on_ok, const char* cancel = "Cancel");

void setKeypad(lv_indev_t* kp);

lv_group_t* newPageGroup();
int focusedIndex();
void focusIndex(int i);
lv_obj_t* focused();

}

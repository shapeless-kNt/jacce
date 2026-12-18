#pragma once

#include "lvgl.h"
#include <cstdint>

namespace jacce::ui::theme {

void init(lv_disp_t* disp);

lv_obj_t* createScreen();

inline lv_color_t ink() { return lv_color_black(); }
inline lv_color_t paper() { return lv_color_white(); }

enum class FontRole : uint8_t { Small, Body, Emphasis, Title, Clock };
constexpr uint8_t kFontPackCount=4, kFontSizeCount=3;
const char* fontPackName(uint8_t pack);
const char* fontSizeName(uint8_t size);
const lv_font_t* fontFor(uint8_t pack, FontRole role, uint8_t size=1);
uint8_t selectedFontPack();
uint8_t selectedFontSize();
void selectFontPack(uint8_t pack, uint8_t size=1);

extern const lv_font_t* const kFontStatus;
extern const lv_font_t* const kFontKey;
extern const lv_font_t* const kFontSmall;
extern const lv_font_t* const kFontBody;
extern const lv_font_t* const kFontEmphasis;
extern const lv_font_t* const kFontIcons;
extern const lv_font_t* const kFontStatusIcons;
extern const lv_font_t* const kFontRadioIcons;
extern const lv_font_t* const kFontTitle;
extern const lv_font_t* const kFontHuge;

}

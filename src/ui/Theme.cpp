#include "I18n.h"
#include "Theme.h"

LV_FONT_DECLARE(jacce_ink_small)
LV_FONT_DECLARE(jacce_ink_body)
LV_FONT_DECLARE(jacce_ink_emphasis)
LV_FONT_DECLARE(jacce_ink_title)
LV_FONT_DECLARE(jacce_ink_clock)
LV_FONT_DECLARE(jacce_ink_atkinson_small)
LV_FONT_DECLARE(jacce_ink_atkinson_body)
LV_FONT_DECLARE(jacce_ink_atkinson_emphasis)
LV_FONT_DECLARE(jacce_ink_atkinson_title)
LV_FONT_DECLARE(jacce_ink_atkinson_clock)
LV_FONT_DECLARE(jacce_ink_mono_small)
LV_FONT_DECLARE(jacce_ink_mono_body)
LV_FONT_DECLARE(jacce_ink_mono_emphasis)
LV_FONT_DECLARE(jacce_ink_mono_title)
LV_FONT_DECLARE(jacce_ink_mono_clock)
LV_FONT_DECLARE(jacce_ink_prog_small)
LV_FONT_DECLARE(jacce_ink_prog_body)
LV_FONT_DECLARE(jacce_ink_prog_emphasis)
LV_FONT_DECLARE(jacce_ink_prog_title)
LV_FONT_DECLARE(jacce_ink_prog_clock)
LV_FONT_DECLARE(jacce_ink_icons)
LV_FONT_DECLARE(jacce_ink_status_icons)
LV_FONT_DECLARE(jacce_ink_radio_icons)
LV_FONT_DECLARE(jacce_ink_compact_small)
LV_FONT_DECLARE(jacce_ink_compact_body)
LV_FONT_DECLARE(jacce_ink_compact_emphasis)
LV_FONT_DECLARE(jacce_ink_compact_title)
LV_FONT_DECLARE(jacce_ink_large_small)
LV_FONT_DECLARE(jacce_ink_large_body)
LV_FONT_DECLARE(jacce_ink_large_emphasis)
LV_FONT_DECLARE(jacce_ink_large_title)
LV_FONT_DECLARE(jacce_ink_atkinson_compact_small)
LV_FONT_DECLARE(jacce_ink_atkinson_compact_body)
LV_FONT_DECLARE(jacce_ink_atkinson_compact_emphasis)
LV_FONT_DECLARE(jacce_ink_atkinson_compact_title)
LV_FONT_DECLARE(jacce_ink_atkinson_large_small)
LV_FONT_DECLARE(jacce_ink_atkinson_large_body)
LV_FONT_DECLARE(jacce_ink_atkinson_large_emphasis)
LV_FONT_DECLARE(jacce_ink_atkinson_large_title)
LV_FONT_DECLARE(jacce_ink_mono_compact_small)
LV_FONT_DECLARE(jacce_ink_mono_compact_body)
LV_FONT_DECLARE(jacce_ink_mono_compact_emphasis)
LV_FONT_DECLARE(jacce_ink_mono_compact_title)
LV_FONT_DECLARE(jacce_ink_mono_large_small)
LV_FONT_DECLARE(jacce_ink_mono_large_body)
LV_FONT_DECLARE(jacce_ink_mono_large_emphasis)
LV_FONT_DECLARE(jacce_ink_mono_large_title)
LV_FONT_DECLARE(jacce_ink_prog_compact_small)
LV_FONT_DECLARE(jacce_ink_prog_compact_body)
LV_FONT_DECLARE(jacce_ink_prog_compact_emphasis)
LV_FONT_DECLARE(jacce_ink_prog_compact_title)
LV_FONT_DECLARE(jacce_ink_prog_large_small)
LV_FONT_DECLARE(jacce_ink_prog_large_body)
LV_FONT_DECLARE(jacce_ink_prog_large_emphasis)
LV_FONT_DECLARE(jacce_ink_prog_large_title)
namespace jacce::ui::theme {
namespace {
constexpr const lv_font_t* kPacks[4][3][5]={
    {
        {&jacce_ink_compact_small, &jacce_ink_compact_body, &jacce_ink_compact_emphasis, &jacce_ink_compact_title, &jacce_ink_clock},
        {&jacce_ink_small, &jacce_ink_body, &jacce_ink_emphasis, &jacce_ink_title, &jacce_ink_clock},
        {&jacce_ink_large_small, &jacce_ink_large_body, &jacce_ink_large_emphasis, &jacce_ink_large_title, &jacce_ink_clock},
    },
    {
        {&jacce_ink_atkinson_compact_small, &jacce_ink_atkinson_compact_body, &jacce_ink_atkinson_compact_emphasis, &jacce_ink_atkinson_compact_title, &jacce_ink_atkinson_clock},
        {&jacce_ink_atkinson_small, &jacce_ink_atkinson_body, &jacce_ink_atkinson_emphasis, &jacce_ink_atkinson_title, &jacce_ink_atkinson_clock},
        {&jacce_ink_atkinson_large_small, &jacce_ink_atkinson_large_body, &jacce_ink_atkinson_large_emphasis, &jacce_ink_atkinson_large_title, &jacce_ink_atkinson_clock},
    },
    {
        {&jacce_ink_mono_compact_small, &jacce_ink_mono_compact_body, &jacce_ink_mono_compact_emphasis, &jacce_ink_mono_compact_title, &jacce_ink_mono_clock},
        {&jacce_ink_mono_small, &jacce_ink_mono_body, &jacce_ink_mono_emphasis, &jacce_ink_mono_title, &jacce_ink_mono_clock},
        {&jacce_ink_mono_large_small, &jacce_ink_mono_large_body, &jacce_ink_mono_large_emphasis, &jacce_ink_mono_large_title, &jacce_ink_mono_clock},
    },
    {
        {&jacce_ink_prog_compact_small, &jacce_ink_prog_compact_body, &jacce_ink_prog_compact_emphasis, &jacce_ink_prog_compact_title, &jacce_ink_prog_clock},
        {&jacce_ink_prog_small, &jacce_ink_prog_body, &jacce_ink_prog_emphasis, &jacce_ink_prog_title, &jacce_ink_prog_clock},
        {&jacce_ink_prog_large_small, &jacce_ink_prog_large_body, &jacce_ink_prog_large_emphasis, &jacce_ink_prog_large_title, &jacce_ink_prog_clock},
    },
};
const char* const kNames[]={"Open Sans","Atkinson","DejaVu Mono","ProgCleanCo"};
const char* const kSizeNames[]={"Compact","Standard","Large"};
lv_font_t roles[5]={jacce_ink_small,jacce_ink_body,jacce_ink_emphasis,jacce_ink_title,jacce_ink_clock};
lv_font_t statusFont=jacce_ink_small;
lv_font_t keyFont=jacce_ink_compact_small;
uint8_t selected=0, selectedSize=1;
}
const char* fontPackName(uint8_t p) { return kNames[p<kFontPackCount?p:0]; }
const char* fontSizeName(uint8_t z) { return TR(kSizeNames[z<kFontSizeCount?z:1]); }
const lv_font_t* fontFor(uint8_t p,FontRole role,uint8_t z) { return kPacks[p<kFontPackCount?p:0][z<kFontSizeCount?z:1][uint8_t(role)]; }
uint8_t selectedFontPack() { return selected; }
uint8_t selectedFontSize() { return selectedSize; }
void selectFontPack(uint8_t p,uint8_t z) {
    if(p>=kFontPackCount) p=0;
    if(z>=kFontSizeCount) z=1;
    if(p==selected && z==selectedSize) return;
    selected=p;selectedSize=z;
    for(size_t i=0;i<5;++i) roles[i]=*kPacks[p][z][i];
    statusFont=*kPacks[p][1][0];
    keyFont=*kPacks[p][0][0];
    lv_obj_report_style_change(nullptr);
}
const lv_font_t* const kFontSmall=&roles[0];
const lv_font_t* const kFontBody=&roles[1];
const lv_font_t* const kFontEmphasis=&roles[2];
const lv_font_t* const kFontTitle=&roles[3];
const lv_font_t* const kFontHuge=&roles[4];
const lv_font_t* const kFontIcons=&jacce_ink_icons;
const lv_font_t* const kFontStatusIcons=&jacce_ink_status_icons;
const lv_font_t* const kFontRadioIcons=&jacce_ink_radio_icons;
const lv_font_t* const kFontStatus=&statusFont;
const lv_font_t* const kFontKey=&keyFont;

static lv_style_t s_screen;

void init(lv_disp_t* disp) {
    lv_theme_t* th = lv_theme_mono_init(disp, false  , kFontBody);
    lv_disp_set_theme(disp, th);

    lv_style_init(&s_screen);
    lv_style_set_bg_color(&s_screen, paper());
    lv_style_set_bg_opa(&s_screen, LV_OPA_COVER);
    lv_style_set_text_color(&s_screen, ink());
    lv_style_set_text_font(&s_screen, kFontBody);
    lv_style_set_pad_all(&s_screen, 0);
    lv_style_set_border_width(&s_screen, 0);
}

lv_obj_t* createScreen() {
    lv_obj_t* scr = lv_obj_create(nullptr);
    lv_obj_remove_style_all(scr);
    lv_obj_add_style(scr, &s_screen, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    return scr;
}

}

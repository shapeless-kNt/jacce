#include "I18n.h"
#include "Widgets.h"
#include "Help.h"

#include "Shell.h"
#include "Text.h"
#include "Theme.h"
#include <cstring>
#include <algorithm>

namespace jacce::ui::w {

namespace {

lv_style_t st_plain, st_row, st_pressed, st_focus, st_btn, st_btn_primary, st_tag, st_header;
bool styles_ready = false;

lv_indev_t* s_keypad = nullptr;
lv_group_t* s_page_group = nullptr;

struct Modal {
    bool notice = false;
    UsbChoice usb = UsbChoice::Closed;
    lv_obj_t* usbTimer = nullptr;
    lv_obj_t* usbField = nullptr;
    lv_obj_t* shade = nullptr;
    lv_group_t* group = nullptr;
} s_modal;

// Help can cover a choice list or quick controls without discarding its callbacks.
Modal s_help;
lv_obj_t* s_help_body = nullptr;

void trampoline(lv_event_t* e) {

    Fn fn = *static_cast<Fn*>(lv_event_get_user_data(e));
    if (fn) fn();
}
void freeFn(lv_event_t* e) { delete static_cast<Fn*>(lv_event_get_user_data(e)); }

void later(Fn fn) {
    lv_async_call(
        [](void* p) {
            auto* f = static_cast<Fn*>(p);
            (*f)();
            delete f;
        },
        new Fn(std::move(fn)));
}

void plain(lv_obj_t* o) {
    lv_obj_remove_style_all(o);
    lv_obj_add_style(o, &st_plain, 0);
}

lv_obj_t* foldedLabel(lv_obj_t* parent, const std::string& folded, const lv_font_t* font) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    if (font) lv_obj_set_style_text_font(l, font, 0);
    lv_label_set_text(l, folded.c_str());
    return l;
}

lv_obj_t* rawLabel(lv_obj_t* parent, std::string_view text, const lv_font_t* font) {
    return foldedLabel(parent, text::foldForFont(text), font);
}

int cornerInset(int row,int r){
    if(row>=r||r<1)return 0;
    const int y=2*(r-row)-1,R=2*r;
    const auto pow4=[](int v){return int64_t(v)*v*v*v;};
    int inset=0;while(inset<r&&pow4(2*(r-inset)-1)+pow4(y)>pow4(R))++inset;
    return inset;
}
void squircle(lv_draw_ctx_t* ctx,lv_area_t a,lv_color_t color,int r){
    const int h=lv_area_get_height(&a),width=lv_area_get_width(&a);
    if(h<=0||width<=0)return;r=std::min({r,h/2,width/2});
    lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.bg_color=color;d.bg_opa=LV_OPA_COVER;
    for(int y=0;y<h;){
        int n=cornerInset(std::min(y,h-1-y),r),end=y+1;
        while(end<h&&cornerInset(std::min(end,h-1-end),r)==n)++end;
        lv_area_t span={lv_coord_t(a.x1+n),lv_coord_t(a.y1+y),lv_coord_t(a.x2-n),lv_coord_t(a.y1+end-1)};
        lv_draw_rect(ctx,&d,&span);y=end;
    }
}
void squashRect(lv_obj_draw_part_dsc_t* part){
    if(!part||!part->rect_dsc||!part->draw_area||!part->draw_ctx)return;
    auto* d=part->rect_dsc;if(d->bg_opa==LV_OPA_TRANSP&&d->border_opa==LV_OPA_TRANSP)return;
    lv_area_t a=*part->draw_area;const int r=std::min(10,int(lv_area_get_height(&a))/2);
    int border=d->border_width;
    if(border>0&&d->border_opa!=LV_OPA_TRANSP){squircle(part->draw_ctx,a,d->border_color,r);a.x1+=border;a.x2-=border;a.y1+=border;a.y2-=border;}
    if(d->bg_opa!=LV_OPA_TRANSP)squircle(part->draw_ctx,a,d->bg_color,std::max(0,r-border));
    d->bg_opa=LV_OPA_TRANSP;d->border_opa=LV_OPA_TRANSP;d->shadow_opa=LV_OPA_TRANSP;d->outline_opa=LV_OPA_TRANSP;
}
void buttonShape(lv_obj_t* o){
    lv_obj_add_event_cb(o,[](lv_event_t* e){auto* d=lv_event_get_draw_part_dsc(e);if(d&&d->part==LV_PART_MAIN)squashRect(d);},LV_EVENT_DRAW_PART_BEGIN,nullptr);
}
void styleClickable(lv_obj_t* o, lv_style_t* base) {
    lv_obj_remove_style_all(o);
    lv_obj_add_style(o, base, 0);
    lv_obj_add_style(o, &st_pressed, LV_STATE_PRESSED);

    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLL_ELASTIC | LV_OBJ_FLAG_SCROLL_MOMENTUM);
}

}

void init() {
    if (styles_ready) return;
    styles_ready = true;

    lv_style_init(&st_plain);
    lv_style_set_bg_opa(&st_plain, LV_OPA_TRANSP);
    lv_style_set_border_width(&st_plain, 0);
    lv_style_set_pad_all(&st_plain, 0);
    lv_style_set_radius(&st_plain, 0);

    lv_style_init(&st_row);
    lv_style_set_bg_color(&st_row, theme::paper());
    lv_style_set_bg_opa(&st_row, LV_OPA_COVER);
    lv_style_set_text_color(&st_row, theme::ink());
    lv_style_set_border_color(&st_row, theme::ink());
    lv_style_set_border_width(&st_row, 1);
    lv_style_set_border_side(&st_row, LV_BORDER_SIDE_BOTTOM);
    lv_style_set_pad_hor(&st_row, 8);
    lv_style_set_pad_ver(&st_row, 4);
    lv_style_set_pad_row(&st_row, 1);
    lv_style_set_width(&st_row, LV_PCT(100));
    lv_style_set_min_height(&st_row, 34);

    lv_style_init(&st_pressed);
    lv_style_set_bg_color(&st_pressed, theme::ink());
    lv_style_set_bg_opa(&st_pressed, LV_OPA_COVER);
    lv_style_set_text_color(&st_pressed, theme::paper());

    lv_style_init(&st_focus);
    lv_style_set_border_width(&st_focus, 2);
    lv_style_set_border_side(&st_focus, LV_BORDER_SIDE_BOTTOM);
    lv_style_set_border_color(&st_focus, theme::ink());

    lv_style_init(&st_btn);
    lv_style_set_bg_color(&st_btn, theme::paper());
    lv_style_set_bg_opa(&st_btn, LV_OPA_COVER);
    lv_style_set_text_color(&st_btn, theme::ink());
    lv_style_set_border_color(&st_btn, theme::ink());
    lv_style_set_border_width(&st_btn, 1);
    lv_style_set_radius(&st_btn, 10);
    lv_style_set_pad_hor(&st_btn, 8);
    lv_style_set_pad_ver(&st_btn, 5);
    lv_style_set_min_height(&st_btn, 32);
    lv_style_set_text_align(&st_btn, LV_TEXT_ALIGN_CENTER);
    lv_style_set_text_font(&st_btn, theme::kFontEmphasis);

    lv_style_init(&st_btn_primary);
    lv_style_set_bg_color(&st_btn_primary, theme::paper());
    lv_style_set_text_color(&st_btn_primary, theme::ink());
    lv_style_set_border_width(&st_btn_primary, 2);

    lv_style_init(&st_tag);
    lv_style_set_bg_color(&st_tag, theme::ink());
    lv_style_set_bg_opa(&st_tag, LV_OPA_COVER);
    lv_style_set_text_color(&st_tag, theme::paper());
    lv_style_set_text_font(&st_tag, theme::kFontSmall);
    lv_style_set_pad_hor(&st_tag, 3);
    lv_style_set_pad_ver(&st_tag, 0);
    lv_style_set_radius(&st_tag, 2);

    lv_style_init(&st_header);
    lv_style_set_bg_color(&st_header, theme::paper());
    lv_style_set_bg_opa(&st_header, LV_OPA_COVER);
    lv_style_set_border_color(&st_header, theme::ink());
    lv_style_set_border_width(&st_header, 1);
    lv_style_set_border_side(&st_header, LV_BORDER_SIDE_BOTTOM);
    lv_style_set_pad_right(&st_header, 6);
    lv_style_set_pad_left(&st_header, 5);
    lv_style_set_pad_column(&st_header, 4);
}

void on(lv_obj_t* obj, lv_event_code_t code, Fn fn) {
    auto* f = new Fn(std::move(fn));
    lv_obj_add_event_cb(obj, trampoline, code, f);
    lv_obj_add_event_cb(obj, freeFn, LV_EVENT_DELETE, f);
}

lv_obj_t* page(lv_obj_t* parent) {
    lv_obj_t* p = lv_obj_create(parent);
    plain(p);
    lv_obj_set_size(p, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    return p;
}

static void showHelp(const std::string& title, const std::string& extra = {});

struct HeaderGuide {
    std::string title, extra;
};

static void guideEvent(lv_event_t* e) {
    auto* guide = static_cast<HeaderGuide*>(lv_event_get_user_data(e));
    if (lv_event_get_code(e) == LV_EVENT_DELETE) delete guide;
    else if (lv_event_get_code(e) == LV_EVENT_CLICKED) showHelp(guide->title,guide->extra);
}

static void fitHeaderTitle(lv_obj_t* h, int actionWidth) {
    auto* label=lv_obj_get_child(h,1);
    if(!label) return;
    const std::string full=lv_label_get_text(label);
    // Header padding, Back, Help and the 4 px gaps between controls.
    const int available=kScreenW-5-6-30-32-8-(actionWidth ? actionWidth+4 : 0);
    const lv_font_t* choices[]={theme::kFontTitle,theme::kFontEmphasis,theme::kFontBody,
        theme::fontFor(theme::selectedFontPack(),theme::FontRole::Body,1),
        theme::fontFor(theme::selectedFontPack(),theme::FontRole::Small,1),
        theme::fontFor(theme::selectedFontPack(),theme::FontRole::Body,0)};
    const lv_font_t* choice=choices[5];
    for(auto* f:choices) {
        if(lv_txt_get_width(full.c_str(),full.size(),f,0,LV_TEXT_FLAG_NONE)<=available) {choice=f;break;}
    }
    lv_obj_set_style_text_font(label,choice,0);

    const bool wrap = lv_txt_get_width(full.c_str(),full.size(),choice,0,LV_TEXT_FLAG_NONE) > available;
    if (wrap) {
        choice = theme::fontFor(theme::selectedFontPack(),theme::FontRole::Small,0);
        if (lv_font_get_line_height(choice) > 17) choice = theme::kFontStatus;
        lv_obj_set_style_text_font(label,choice,0);
    }
    lv_label_set_long_mode(label,wrap ? LV_LABEL_LONG_WRAP : LV_LABEL_LONG_CLIP);
    lv_obj_set_height(label,wrap ? 34 : lv_font_get_line_height(choice));
    lv_label_set_text(label,full.c_str());
}

lv_obj_t* header(lv_obj_t* parent, std::string_view title, const char* action, Fn on_action) {
    lv_obj_t* h = lv_obj_create(parent);
    lv_obj_remove_style_all(h);
    lv_obj_add_style(h, &st_header, 0);
    lv_obj_set_size(h, LV_PCT(100), 38);
    lv_obj_clear_flag(h, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(h, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(h, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* back = lv_btn_create(h);
    styleClickable(back, &st_btn);
    lv_obj_set_style_border_width(back,1,0);
    buttonShape(back);
    lv_obj_set_style_pad_all(back,0,0);
    lv_obj_set_size(back,30,32);
    lv_obj_t* arrow = rawLabel(back, LV_SYMBOL_LEFT, theme::kFontTitle);
    lv_obj_center(arrow);
    onClick(back, [] { shell::back(); });

    lv_obj_t* t = rawLabel(h, title, theme::kFontTitle);
    lv_label_set_long_mode(t, LV_LABEL_LONG_CLIP);
    lv_obj_set_flex_grow(t, 1);

    const bool customHelp = action && std::strcmp(action, "?") == 0;
    int actionWidth = 0;
    if (action && *action && !customHelp) {
        auto* f=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Small,0);
        auto width = [&]{ return int(lv_txt_get_width(action,std::strlen(action),f,0,LV_TEXT_FLAG_NONE)); };
        // A trailing count must survive even in wide typefaces.
        if (width() > 78) {
            const auto* small = f;
            f = theme::kFontStatus;
            if (width() > lv_txt_get_width(action, std::strlen(action), small, 0, LV_TEXT_FLAG_NONE)) f = small;
        }
        actionWidth = std::clamp(width() + (width() > 78 ? 6 : 12), 38, 108);
        auto* a = button(h, action, std::move(on_action));
        lv_obj_set_size(a,actionWidth,32);
        lv_obj_set_style_pad_all(a,0,0);
        auto* caption = lv_obj_get_child(a,0);
        lv_obj_set_style_text_font(caption,f,0);
        lv_obj_set_size(caption,actionWidth-4,lv_font_get_line_height(f));
        lv_label_set_long_mode(caption,LV_LABEL_LONG_DOT);
    }
    auto* guide = button(h,"?",customHelp ? std::move(on_action) : Fn{});
    lv_obj_set_style_pad_all(guide,0,0);
    lv_obj_set_style_text_font(guide,theme::fontFor(theme::selectedFontPack(),theme::FontRole::Emphasis,1),0);
    lv_obj_set_size(guide,32,32);
    if (!customHelp) lv_obj_add_event_cb(guide,guideEvent,LV_EVENT_ALL,new HeaderGuide{std::string(title),{}});
    fitHeaderTitle(h,actionWidth);
    return h;
}

bool headerHelp(lv_obj_t* h, const std::string& extra) {
    if (!h || lv_obj_get_child_cnt(h)<3 || extra.empty()) return false;
    auto* guide = static_cast<HeaderGuide*>(lv_obj_get_event_user_data(lv_obj_get_child(h,-1),guideEvent));
    if (!guide) return false;
    if (!guide->extra.empty()) guide->extra += "\n\n";
    guide->extra += extra;
    return true;
}

lv_obj_t* scrollBody(lv_obj_t* parent) {
    lv_obj_t* b = lv_obj_create(parent);
    plain(b);
    lv_obj_set_width(b, LV_PCT(100));
    lv_obj_set_style_pad_hor(b, 8, 0);
    lv_obj_set_style_pad_top(b, 2, 0);
    lv_obj_set_style_pad_bottom(b, 4, 0);
    lv_obj_set_style_pad_row(b, 0, 0);
    lv_obj_set_flex_grow(b, 1);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(b, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(b, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_add_event_cb(b,[](lv_event_t* e){
        auto* body=lv_event_get_target(e);auto* ctx=lv_event_get_draw_ctx(e);
        const bool down=lv_obj_get_scroll_bottom(body)>1,up=lv_obj_get_scroll_top(body)>1;
        if(!ctx||(!down&&!up))return;
        lv_area_t a;lv_obj_get_coords(body,&a);lv_draw_rect_dsc_t bg;lv_draw_rect_dsc_init(&bg);bg.bg_color=theme::paper();bg.bg_opa=LV_OPA_COVER;
        auto mark=[&](bool bottom){
            const int x=a.x2-14,y=bottom?a.y2-12:a.y1+1;
            lv_area_t box={lv_coord_t(x),lv_coord_t(y),lv_coord_t(x+13),lv_coord_t(y+11)};
            lv_draw_rect(ctx,&bg,&box);
            lv_draw_line_dsc_t d;lv_draw_line_dsc_init(&d);d.color=theme::ink();d.width=2;
            lv_point_t p{lv_coord_t(x+2),lv_coord_t(y+(bottom?3:8))},q{lv_coord_t(x+6),lv_coord_t(y+(bottom?8:3))},r{lv_coord_t(x+11),p.y};
            lv_draw_line(ctx,&d,&p,&q);lv_draw_line(ctx,&d,&q,&r);
        };
        if(up)mark(false);if(down)mark(true);
    },LV_EVENT_DRAW_POST_END,nullptr);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLL_ELASTIC | LV_OBJ_FLAG_SCROLL_MOMENTUM);
    return b;
}

lv_obj_t* buttonRow(lv_obj_t* parent) {
    lv_obj_t* r = lv_obj_create(parent);
    plain(r);
    lv_obj_set_size(r, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(r, 4, 0);
    lv_obj_set_style_pad_row(r, 4, 0);
    lv_obj_set_style_pad_column(r, 4, 0);
    lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    return r;
}

lv_obj_t* label(lv_obj_t* parent, std::string_view text, const lv_font_t* font, bool wrap) {
    lv_obj_t* l = rawLabel(parent, text, font);
    lv_obj_set_width(l, LV_PCT(100));
    lv_obj_set_style_pad_hor(l, 6, 0);
    lv_obj_set_style_pad_ver(l, 2, 0);
    lv_label_set_long_mode(l, wrap ? LV_LABEL_LONG_WRAP : LV_LABEL_LONG_DOT);
    if (!wrap) {

        const lv_font_t* f = font ? font : lv_obj_get_style_text_font(l, LV_PART_MAIN);
        lv_obj_set_height(l, lv_font_get_line_height(f) + 4);
    }
    return l;
}

lv_obj_t* section(lv_obj_t* parent, std::string_view text) {
    lv_obj_t* l = rawLabel(parent, text, theme::kFontSmall);
    lv_obj_set_width(l, LV_PCT(100));
    lv_obj_set_style_pad_left(l, 9, 0);
    lv_obj_set_style_pad_top(l, 12, 0);
    lv_obj_set_style_pad_bottom(l, 2, 0);
    lv_obj_set_style_text_font(l, theme::kFontEmphasis, 0);
    return l;
}

lv_obj_t* row(lv_obj_t* parent, std::string_view title, std::string_view sub, std::string_view right, Fn fn) {
    return iconRow(parent, 0, title, sub, right, std::move(fn));
}

lv_obj_t* iconRow(lv_obj_t* parent, unsigned glyph, std::string_view title, std::string_view sub,
                  std::string_view right, Fn fn, uint32_t unread) {
    lv_obj_t* r = lv_btn_create(parent);
    styleClickable(r, &st_row);
    lv_obj_set_height(r, LV_SIZE_CONTENT);

    lv_obj_t* lines = r;

    const auto* font = static_cast<const lv_font_fmt_txt_dsc_t*>(theme::kFontIcons->dsc);
    if (glyph && font && font->cmap_num == 1 && font->cmaps[0].range_start == 0xE100 &&
        glyph - 0xE100u < font->cmaps[0].range_length) {
        lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_set_style_pad_hor(r, 1, 0);
        lv_obj_set_style_pad_ver(r, 3, 0);
        lv_obj_set_style_pad_column(r, 4, 0);

        const char utf8[] = {char(0xE0 | (glyph >> 12)), char(0x80 | ((glyph >> 6) & 63)),
                             char(0x80 | (glyph & 63)), 0};
        auto* icon = lv_label_create(r);
        lv_obj_remove_style_all(icon);
        lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_text_font(icon, theme::kFontIcons, 0);
        lv_label_set_text(icon, utf8);

        lines = lv_obj_create(r);
        plain(lines);
        lv_obj_clear_flag(lines, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_flex_grow(lines, 1);
        lv_obj_set_height(lines, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_row(lines, 1, 0);
    }
    lv_obj_set_flex_flow(lines, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(lines, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t* top = lv_obj_create(lines);
    plain(top);
    lv_obj_clear_flag(top, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(top, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(top, 4, 0);

    lv_obj_t* t = rawLabel(top, title, fn?theme::kFontEmphasis:theme::kFontBody);
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    lv_obj_set_flex_grow(t, 1);
    if (unread) tag(top, unread > 99 ? "99+" : std::to_string(unread).c_str());
    if (!right.empty()) {
        auto* value = rawLabel(top, right, theme::kFontSmall);
        lv_obj_set_style_max_width(value, 106, 0);
        lv_obj_set_height(value, lv_font_get_line_height(theme::kFontSmall));
        lv_label_set_long_mode(value, LV_LABEL_LONG_DOT);
    }

    if (!sub.empty()) {
        lv_obj_t* s = rawLabel(lines, sub, theme::kFontSmall);
        lv_obj_set_width(s, LV_PCT(100));
        lv_label_set_long_mode(s, lines == r ? LV_LABEL_LONG_DOT : LV_LABEL_LONG_WRAP);
        lv_obj_set_height(s, lines == r ? lv_font_get_line_height(theme::kFontSmall) : LV_SIZE_CONTENT);
    }
    if (fn) {
        onClick(r, std::move(fn));
    } else {
        lv_obj_clear_flag(r, LV_OBJ_FLAG_CLICKABLE);
        lv_group_remove_obj(r);
    }
    return r;
}

lv_obj_t* valueRow(lv_obj_t* parent, RowText label_text, RowText value, Fn fn) {

    if (value.empty()) return row(parent, label_text, "", fn ? LV_SYMBOL_RIGHT : "", std::move(fn));
    lv_point_t labelSize{}, valueSize{};
    lv_txt_get_size(&labelSize, label_text.c_str(), theme::kFontEmphasis, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_txt_get_size(&valueSize, value.c_str(), theme::kFontSmall, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    if (valueSize.x > 106 || labelSize.x + valueSize.x + 42 > kScreenW) {
        auto* r = row(parent, label_text, value, fn ? LV_SYMBOL_RIGHT : "", std::move(fn));
        auto* detail = lv_obj_get_child(r, 1);
        lv_label_set_long_mode(detail, LV_LABEL_LONG_WRAP);
        lv_obj_set_height(detail, LV_SIZE_CONTENT);
        return r;
    }
    return row(parent, label_text, "", value, std::move(fn));
}

lv_obj_t* button(lv_obj_t* parent, std::string_view text, Fn fn, bool primary) {
    lv_obj_t* b = lv_btn_create(parent);
    styleClickable(b, &st_btn);
    if (primary) lv_obj_add_style(b, &st_btn_primary, 0);
    lv_obj_add_style(b, &st_pressed, LV_STATE_PRESSED);
    buttonShape(b);
    lv_obj_t* l = rawLabel(b, text, nullptr);
    lv_obj_center(l);
    if (fn) onClick(b, std::move(fn));
    return b;
}

lv_obj_t* latestButton(lv_obj_t* bar, Fn fn) {
    auto* b = button(bar, LV_SYMBOL_DOWN, std::move(fn), true);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_set_style_min_width(b, 28, 0);
    lv_obj_set_style_min_height(b, 28, 0);
    lv_obj_set_style_text_font(b, theme::fontFor(0,theme::FontRole::Emphasis,2), 0);
    lv_obj_set_style_bg_color(b, theme::ink(), 0);
    lv_obj_set_style_text_color(b, theme::paper(), 0);
    lv_obj_set_size(b, 28, 28);
    lv_obj_set_flex_grow(b, 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
    return b;
}

void showLatest(lv_obj_t* b, lv_obj_t* view, bool more) {
    if (!b) return;
    if (more || lv_obj_get_scroll_bottom(view) > 2) lv_obj_clear_flag(b, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(b, LV_OBJ_FLAG_HIDDEN);
}

void scrollEnd(lv_obj_t* view) {
    lv_obj_update_layout(view);
    lv_obj_scroll_to_y(view, lv_obj_get_scroll_y(view) + lv_obj_get_scroll_bottom(view), LV_ANIM_OFF);
}

lv_obj_t* tag(lv_obj_t* parent, const char* text) {
    lv_obj_t* l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_add_style(l, &st_tag, 0);
    lv_label_set_text(l, text);
    return l;
}

lv_obj_t* textarea(lv_obj_t* parent, const char* placeholder, bool one_line) {
    lv_obj_t* ta = lv_textarea_create(parent);
    lv_textarea_set_one_line(ta, one_line);
    if (placeholder) lv_textarea_set_placeholder_text(ta, placeholder);
    lv_obj_set_width(ta, LV_PCT(100));

    lv_obj_set_style_anim_time(ta, 0, LV_PART_CURSOR);
    lv_obj_set_style_anim_time(ta, 0, LV_PART_CURSOR | LV_STATE_FOCUSED);
    lv_anim_del(ta, nullptr);
    lv_obj_set_style_border_width(ta, 1, 0);
    lv_obj_set_style_radius(ta, 4, 0);
    lv_obj_set_style_pad_all(ta, 5, 0);
    lv_obj_clear_flag(ta, LV_OBJ_FLAG_SCROLL_ELASTIC | LV_OBJ_FLAG_SCROLL_MOMENTUM);
    return ta;
}

void keypadStyle(lv_obj_t* pad) {
    lv_obj_remove_style_all(pad);
    lv_obj_set_style_bg_opa(pad, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(pad, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(pad, 2, LV_PART_MAIN);
    lv_obj_set_style_pad_gap(pad, 4, LV_PART_MAIN);
    lv_obj_set_style_text_font(pad, theme::kFontTitle, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(pad, theme::paper(), LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(pad, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_text_color(pad, theme::ink(), LV_PART_ITEMS);
    lv_obj_set_style_radius(pad, 9, LV_PART_ITEMS);
    lv_obj_set_style_border_width(pad, 1, LV_PART_ITEMS);
    lv_obj_set_style_border_color(pad, theme::ink(), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(pad, theme::ink(), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_text_color(pad, theme::paper(), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(pad, 1, LV_PART_ITEMS | LV_STATE_FOCUS_KEY);
    lv_obj_add_event_cb(pad, [](lv_event_t* e) {
        auto* d=lv_event_get_draw_part_dsc(e);
        if (!d || d->part!=LV_PART_ITEMS || !d->rect_dsc || !d->label_dsc) return;
        auto* m=lv_event_get_target(e);
        const char* t=lv_btnmatrix_get_btn_text(m,d->id);
        if (t && std::strcmp(t,LV_SYMBOL_OK)==0 &&
            !lv_btnmatrix_has_btn_ctrl(m,d->id,LV_BTNMATRIX_CTRL_DISABLED)) {
            const bool active=lv_btnmatrix_get_selected_btn(m)==d->id &&
                              lv_obj_has_state(m,LV_STATE_PRESSED);
            d->rect_dsc->bg_color=active?theme::ink():theme::paper();
            d->label_dsc->color=active?theme::paper():theme::ink();
            d->rect_dsc->border_width=2;
        }
        squashRect(d);
    },LV_EVENT_DRAW_PART_BEGIN,nullptr);
}

namespace {
// Keep the map literal. Neither the number editor nor the modem should
// ever see the legends printed under a key.
void drawPhoneKey(lv_event_t* e) {
    auto* d = lv_event_get_draw_part_dsc(e);
    if (!d || d->part != LV_PART_ITEMS || !d->label_dsc || !d->draw_area) return;
    auto* pad = lv_event_get_target(e);
    const char* key = lv_btnmatrix_get_btn_text(pad, d->id);
    if (!key || key[0] < '0' || key[0] > '9') return;
    static constexpr const char* legends[] = {"+", "", "ABC", "DEF", "GHI", "JKL", "MNO", "PQRS", "TUV", "WXYZ"};
    const char* legend = legends[key[0] - '0'];
    if (!*legend || (*key == '0' && lv_event_get_user_data(e) == nullptr)) return;

    // keypadStyle has already painted the key and its pressed state.
    // Draw both lines in the full button area before layout narrows it.
    auto label = *d->label_dsc;
    d->label_dsc->opa = LV_OPA_TRANSP;
    label.align = LV_TEXT_ALIGN_CENTER;
    auto area = *d->draw_area;
    const int height = lv_area_get_height(&area);
    const auto* small = theme::fontFor(0, theme::FontRole::Small, 0);
    // These fixed faces have 13 px figures and 9 px capitals. Leave
    // room for the tail of Q even on the shortest row of the dialler.
    const int gap = height >= 36 ? 4 : 2;
    const int baseline = area.y1 + (height - (13 + gap + 9)) / 2 + 13;
    area.y1 = baseline - label.font->line_height + label.font->base_line;
    lv_draw_label(d->draw_ctx, &label, &area, key, nullptr);
    area.y1 = baseline + gap + 9 - small->line_height + small->base_line;
    label.font = small;
    label.letter_space = 1;
    lv_draw_label(d->draw_ctx, &label, &area, legend, nullptr);
}
} // namespace

lv_obj_t* phoneKeypad(lv_obj_t* parent, Fn plus) {
    static const char* dial[] = {"1", "2", "3", "\n", "4", "5", "6", "\n",
                                 "7", "8", "9", "\n", "*", "0", "#", ""};
    auto* pad = lv_btnmatrix_create(parent);
    lv_btnmatrix_set_map(pad, dial);
    keypadStyle(pad);
    lv_obj_set_size(pad, kScreenW, kPhonePadHeight);
    lv_obj_set_style_pad_all(pad, 3, 0);
    lv_obj_set_style_pad_gap(pad, 3, 0);
    lv_group_remove_obj(pad);
    lv_obj_set_style_text_font(pad, theme::fontFor(0, theme::FontRole::Title, 0), LV_PART_ITEMS);
    lv_obj_add_event_cb(pad, drawPhoneKey, LV_EVENT_DRAW_PART_BEGIN, plus ? pad : nullptr);
    lv_btnmatrix_set_btn_ctrl_all(pad, LV_BTNMATRIX_CTRL_CLICK_TRIG | LV_BTNMATRIX_CTRL_NO_REPEAT);
    if (plus) {
        on(pad, LV_EVENT_LONG_PRESSED, [pad, plus = std::move(plus)] {
            const char* key = lv_btnmatrix_get_btn_text(pad, lv_btnmatrix_get_selected_btn(pad));
            if (!key || *key != '0') return;
            // Consume this contact, including any movement before release.
            lv_indev_wait_release(lv_indev_get_act());
            plus();
        });
    }
    return pad;
}

lv_obj_t* phoneErase(lv_obj_t* parent, Fn backspace, Fn clear) {
    auto* erase = button(parent, LV_SYMBOL_BACKSPACE, {});
    lv_obj_set_size(erase, 42, 36);
    lv_obj_set_style_pad_all(erase, 0, 0);
    lv_group_remove_obj(erase);
    on(erase, LV_EVENT_SHORT_CLICKED, std::move(backspace));
    on(erase, LV_EVENT_LONG_PRESSED, std::move(clear));
    return erase;
}

namespace {
enum class InkKeys { Lower, Upper, Number, Symbols, More, Accents, AccentsUpper };
constexpr lv_coord_t kMiniKeys = 24, kFullKeys = 156;
static_assert(kFullKeys <= kScreenH / 2);
struct KeyDock {
    lv_obj_t* root = nullptr;
    lv_obj_t* target = nullptr;
    lv_obj_t* panel = nullptr;
    lv_obj_t* bar = nullptr;
    lv_obj_t* matrix = nullptr;
    lv_coord_t original_height = 0;
    bool full = false;
    InkKeys page = InkKeys::Lower;
    const char* display[64]{};
    const char* semantic[64]{};
} keys;
lv_obj_t* alternate_field = nullptr;
lv_obj_t* alternate_pad = nullptr;
constexpr const char* kShift = "Shift";
constexpr const char* kDel = LV_SYMBOL_BACKSPACE;
constexpr const char* kLeft = LV_SYMBOL_LEFT;
constexpr const char* kRight = LV_SYMBOL_RIGHT;
constexpr const char* kAccent = "àé";
constexpr const char* kAccentUpper = "ÀÉ";
constexpr const char* kSpace = "Space";
constexpr const char* kEnter = "Enter";

static const char* lower[] = {
    "q","w","e","r","t","y","u","i","o","p","\n",
    "a","s","d","f","g","h","j","k","l","\n",
    kShift,"z","x","c","v","b","n","m",kDel,"\n",
    "123",kAccent,kLeft,kSpace,kRight,kEnter,""
};
static const char* upper[] = {
    "Q","W","E","R","T","Y","U","I","O","P","\n",
    "A","S","D","F","G","H","J","K","L","\n",
    kShift,"Z","X","C","V","B","N","M",kDel,"\n",
    "123",kAccentUpper,kLeft,kSpace,kRight,kEnter,""
};
static const char* lowerAscii[] = {
    "q","w","e","r","t","y","u","i","o","p","\n",
    "a","s","d","f","g","h","j","k","l","\n",
    kShift,"z","x","c","v","b","n","m",kDel,"\n",
    "123","#+=",kLeft,kSpace,kRight,kEnter,""
};
static const char* upperAscii[] = {
    "Q","W","E","R","T","Y","U","I","O","P","\n",
    "A","S","D","F","G","H","J","K","L","\n",
    kShift,"Z","X","C","V","B","N","M",kDel,"\n",
    "123","#+=",kLeft,kSpace,kRight,kEnter,""
};
static const char* numbers[] = {
    "1","2","3","4","5","6","7","8","9","0","\n",
    "@","#","$","%","&","-","+","(",")","/","\n",
    "*","\"","'",":",";","!","?",".",",",kDel,"\n",
    "ABC","#+=",kLeft,kSpace,kRight,kEnter,""
};
static const char* symbols[] = {
    "~","`","_","=","[","]","{","}","<",">","\n",
    "\\","|","^","€","£","¥","¢","°","§","±","\n",
    "©","®","×","÷","µ","¿","¡","«","»",kDel,"\n",
    "ABC","More",kLeft,kSpace,kRight,kEnter,""
};
static const char* symbolsAscii[] = {
    "~","`","_","=","[","]","{","}","<",">","\n",
    "\\","|","^","@","#","$","%","&","-","+","\n",
    "*","/","(",")","!","?",":",";","'",kDel,"\n",
    "ABC","123",kLeft,kSpace,kRight,kEnter,""
};
static const char* more[] = {
    "…","–","—","‘","’","“","”","•","·","¬","\n",
    "¹","²","³","¼","½","¾","ª","º","¤","¦","\n",
    "Ð","ð","Þ","þ","ß","¨","¯","´","¸",kDel,"\n",
    "ABC","#+=",kLeft,kSpace,kRight,kEnter,""
};
static const char* accents[] = {
    "à","á","â","ã","ä","å","æ","ç","è","é","\n",
    "ê","ë","ì","í","î","ï","ñ","ò","ó","ô","\n",
    "õ","ö","ø","ù","ú","û","ü","ý","ÿ",kDel,"\n",
    "ABC",kAccentUpper,kLeft,kSpace,kRight,kEnter,""
};
static const char* accentsUpper[] = {
    "À","Á","Â","Ã","Ä","Å","Æ","Ç","È","É","\n",
    "Ê","Ë","Ì","Í","Î","Ï","Ñ","Ò","Ó","Ô","\n",
    "Õ","Ö","Ø","Ù","Ú","Û","Ü","Ý","ß",kDel,"\n",
    "ABC",kAccent,kLeft,kSpace,kRight,kEnter,""
};

bool live(lv_obj_t* o) { return o && lv_obj_is_valid(o); }
bool isPassword() { return live(keys.target) && lv_obj_has_flag(keys.target,LV_OBJ_FLAG_USER_2); }
// Callers validate the object first. lv_obj_is_valid walks the display tree.
lv_obj_t* rootFor(lv_obj_t* o) {
    lv_obj_t* screen = lv_obj_get_screen(o);
    while (o && lv_obj_get_parent(o) != screen) o = lv_obj_get_parent(o);
    return o;
}
void restoreFocus() {
    if (live(keys.target) && lv_obj_get_group(keys.target)) lv_group_focus_obj(keys.target);
}
void keyPage(InkKeys page) {
    if (!live(keys.matrix)) return;
    if (isPassword() && (page == InkKeys::Accents || page == InkKeys::AccentsUpper || page == InkKeys::More))
        page = InkKeys::Lower;
    keys.page = page;
    const char** map = isPassword() ? lowerAscii : lower;
    switch(page) {
        case InkKeys::Upper: map=isPassword()?upperAscii:upper; break;
        case InkKeys::Number: map=numbers; break;
        case InkKeys::Symbols: map=isPassword()?symbolsAscii:symbols; break;
        case InkKeys::More: map=more; break;
        case InkKeys::Accents: map=accents; break;
        case InkKeys::AccentsUpper: map=accentsUpper; break;
        default: break;
    }
    size_t index=0,button=0;
    for(const char** p=map; **p && index+1<64; ++p) {
        keys.display[index++]=TR(*p);
        if(std::strcmp(*p,"\n")!=0&&button<64)keys.semantic[button++]=*p;
    }
    keys.display[index]="";
    lv_btnmatrix_set_map(keys.matrix, keys.display);

    uint16_t i=0;
    for (const char** p=map; **p; ++p) {
        if (std::strcmp(*p,"\n")==0) continue;
        if (std::strcmp(*p,kSpace)==0) lv_btnmatrix_set_btn_width(keys.matrix,i,3);
        else if (std::strcmp(*p,kEnter)==0 || std::strcmp(*p,kShift)==0 ||
                 std::strcmp(*p,kDel)==0 || std::strcmp(*p,"ABC")==0 ||
                 std::strcmp(*p,"123")==0 || std::strcmp(*p,"#+=")==0 ||
                 std::strcmp(*p,"More")==0 || std::strcmp(*p,kAccent)==0 ||
                 std::strcmp(*p,kAccentUpper)==0) lv_btnmatrix_set_btn_width(keys.matrix,i,2);

        if (isPassword() && (std::strcmp(*p,kAccent)==0 || std::strcmp(*p,kAccentUpper)==0 ||
            ((page==InkKeys::Symbols || page==InkKeys::More) && static_cast<unsigned char>((*p)[0])>=0x80 &&
             std::strcmp(*p,kLeft)!=0 && std::strcmp(*p,kRight)!=0 && std::strcmp(*p,kDel)!=0)))
            lv_btnmatrix_set_btn_ctrl(keys.matrix,i,LV_BTNMATRIX_CTRL_DISABLED | LV_BTNMATRIX_CTRL_HIDDEN);
        const char* accepted=lv_textarea_get_accepted_chars(keys.target);
        if (accepted && ((std::strlen(*p)==1 && !std::strchr(accepted,(*p)[0])) ||
            (std::strcmp(*p,kSpace)==0 && !std::strchr(accepted,' ')) ||
            (static_cast<unsigned char>((*p)[0])>=0x80 && std::strcmp(*p,kLeft)!=0 &&
             std::strcmp(*p,kRight)!=0 && std::strcmp(*p,kDel)!=0 &&
             std::strcmp(*p,kAccent)!=0 && std::strcmp(*p,kAccentUpper)!=0)))
            lv_btnmatrix_set_btn_ctrl(keys.matrix,i,LV_BTNMATRIX_CTRL_DISABLED);
        ++i;
    }
    lv_btnmatrix_set_btn_ctrl_all(keys.matrix, LV_BTNMATRIX_CTRL_CLICK_TRIG);
    lv_btnmatrix_set_btn_ctrl_all(keys.matrix, LV_BTNMATRIX_CTRL_NO_REPEAT);
}
void dockSize(bool full) {
    if (!live(keys.panel) || !live(keys.root)) return;
    keys.full=full;
    const auto h=full?kFullKeys:kMiniKeys;
    if (alternate_field==keys.target && live(alternate_pad)) {
        if (full) lv_obj_add_flag(alternate_pad, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_clear_flag(alternate_pad, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_set_height(keys.root, keys.original_height-h);
    lv_obj_set_height(keys.panel,h);
    lv_obj_align(keys.panel,LV_ALIGN_BOTTOM_MID,0,0);
    if (full) lv_obj_clear_flag(keys.matrix,LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(keys.matrix,LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(lv_obj_get_child(keys.bar,0), full ? TR(LV_SYMBOL_KEYBOARD "  Hide keyboard " LV_SYMBOL_DOWN) : TR(LV_SYMBOL_KEYBOARD "  Keyboard " LV_SYMBOL_UP));
    restoreFocus();
    lv_obj_update_layout(keys.root);
    if (live(keys.target)) lv_obj_scroll_to_view_recursive(keys.target,LV_ANIM_OFF);
}
void handleKey() {
    if (!live(keys.target) || !live(keys.matrix) || rootFor(keys.target)!=keys.root) return;
    const auto selected=lv_btnmatrix_get_selected_btn(keys.matrix);
    const char* raw=selected<64?keys.semantic[selected]:nullptr;
    if (!raw) return;
    std::string t(raw);
    shell::keyboardTyping();
    restoreFocus();
    if (t=="ABC") keyPage(InkKeys::Lower);
    else if (t=="123") keyPage(InkKeys::Number);
    else if (t=="#+=") keyPage(InkKeys::Symbols);
    else if (t=="More") keyPage(InkKeys::More);
    else if (t==kAccent) keyPage(InkKeys::Accents);
    else if (t==kAccentUpper) keyPage(InkKeys::AccentsUpper);
    else if (t==kShift) keyPage(keys.page==InkKeys::Upper?InkKeys::Lower:InkKeys::Upper);
    else if (t==kDel) lv_textarea_del_char(keys.target);
    else if (t==kLeft) lv_textarea_cursor_left(keys.target);
    else if (t==kRight) lv_textarea_cursor_right(keys.target);
    else if (t==kSpace) lv_textarea_add_text(keys.target," ");
    else if (t==kEnter) {
        if (lv_textarea_get_one_line(keys.target)) dockSize(false);
        else lv_textarea_add_text(keys.target,"\n");
    } else {
        if (isPassword() && static_cast<unsigned char>(t[0])>=0x80) return;
        lv_textarea_add_text(keys.target,t.c_str());
        if (keys.page==InkKeys::Upper) keyPage(InkKeys::Lower);
    }
}
void watchDelete(lv_event_t* e) {
    auto* o=lv_event_get_target(e);
    if (o==keys.root) keys.root=nullptr;
    if (o==keys.target) keys.target=nullptr;
    if (o==keys.panel) { keys.panel=nullptr; keys.bar=nullptr; keys.matrix=nullptr; }
    if (o==alternate_field) alternate_field=nullptr;
    if (o==alternate_pad) alternate_pad=nullptr;
}
void watch(lv_obj_t* o) { lv_obj_add_event_cb(o,watchDelete,LV_EVENT_DELETE,nullptr); }
void keyDraw(lv_event_t* e) {
    auto* d=lv_event_get_draw_part_dsc(e);
    if (!d || d->type!=LV_BTNMATRIX_DRAW_PART_BTN || !d->label_dsc) return;
    auto* matrix=lv_event_get_target(e);
    const char* text=lv_btnmatrix_get_btn_text(matrix,static_cast<uint16_t>(d->id));
    if (!text) return;

    int n=0;
    for (const unsigned char* p=reinterpret_cast<const unsigned char*>(text);*p;++p)
        if ((*p&0xc0)!=0x80) ++n;
    if (!d->draw_area) return;
    const auto* preferred=n==1?theme::kFontEmphasis:theme::kFontSmall;
    const lv_coord_t width=lv_area_get_width(d->draw_area)-4;
    const lv_coord_t height=lv_area_get_height(d->draw_area)-2;
    if(preferred->line_height<=height && lv_txt_get_width(text,std::strlen(text),preferred,0,LV_TEXT_FLAG_NONE)<=width)
        d->label_dsc->font=preferred;
    else d->label_dsc->font=theme::kFontKey;
}
void makeDock(lv_obj_t* target,lv_obj_t* root) {
    keys.target=target; keys.root=root;
    lv_obj_update_layout(root);
    keys.original_height=lv_obj_get_height(root);
    if (keys.original_height<=kFullKeys) { keys=KeyDock{}; return; }
    watch(root); if (target!=alternate_field) watch(target);
    keys.panel=lv_obj_create(lv_obj_get_screen(root));
    watch(keys.panel);
    plain(keys.panel);
    lv_obj_set_width(keys.panel,kScreenW);
    lv_obj_set_style_bg_opa(keys.panel,LV_OPA_COVER,0);
    lv_obj_set_style_bg_color(keys.panel,theme::paper(),0);
    lv_obj_clear_flag(keys.panel,LV_OBJ_FLAG_SCROLLABLE);
    keys.bar=button(keys.panel,TR(LV_SYMBOL_KEYBOARD "  Keyboard " LV_SYMBOL_UP),[] {
        shell::activity(); dockSize(!keys.full);
    });
    lv_obj_set_size(keys.bar,kScreenW,kMiniKeys);
    lv_obj_set_style_pad_all(keys.bar,0,0);
    lv_obj_set_style_radius(keys.bar,0,0);
    lv_obj_set_style_text_font(keys.bar,theme::kFontKey,0);
    lv_group_remove_obj(keys.bar);
    keys.matrix=lv_btnmatrix_create(keys.panel);
    keypadStyle(keys.matrix);
    lv_obj_set_pos(keys.matrix,0,kMiniKeys);
    lv_obj_set_size(keys.matrix,kScreenW,kFullKeys-kMiniKeys);
    lv_obj_set_style_pad_gap(keys.matrix,2,LV_PART_MAIN);
    lv_obj_set_style_text_font(keys.matrix,theme::kFontKey,LV_PART_ITEMS);
    lv_group_remove_obj(keys.matrix);
    lv_obj_add_event_cb(keys.matrix,keyDraw,LV_EVENT_DRAW_PART_BEGIN,nullptr);
    on(keys.matrix,LV_EVENT_VALUE_CHANGED,handleKey);
    const char* accepted=lv_textarea_get_accepted_chars(target);
    keyPage(accepted && !std::strchr(accepted,'a') && !std::strchr(accepted,'A') ? InkKeys::Number : InkKeys::Lower);
    dockSize(false);
}
}

void keyboardDedicated(lv_obj_t* field) { lv_obj_add_flag(field,LV_OBJ_FLAG_USER_1); }
void keyboardAlternative(lv_obj_t* field,lv_obj_t* pad) {
    alternate_field=field; alternate_pad=pad;
    watch(field); watch(pad);
}
void keyboardClose() {
    if (alternate_field==keys.target && live(alternate_pad)) lv_obj_clear_flag(alternate_pad,LV_OBJ_FLAG_HIDDEN);
    if (live(keys.root)) { lv_obj_set_height(keys.root,keys.original_height); lv_obj_remove_event_cb(keys.root,watchDelete); }
    if (live(keys.target) && keys.target!=alternate_field) lv_obj_remove_event_cb(keys.target,watchDelete);
    if (live(keys.panel)) lv_obj_del(keys.panel);
    keys=KeyDock{};
}
void keyboardSync() {
    if (helpOpen() || (modalOpen() && !s_modal.usbField)) { keyboardClose(); return; }
    lv_obj_t* f=s_modal.usbField ? s_modal.usbField : focused();

    if (keys.panel && (!live(keys.target) || rootFor(keys.target)!=keys.root ||
        lv_obj_get_screen(keys.panel)!=(s_modal.usbField ? lv_layer_top() : lv_scr_act()))) keyboardClose();
    // The target of a surviving panel was validated above. If closing the
    // panel removed the focused widget, validate it again before use.
    const bool current = keys.panel && keys.target == f;
    if ((!current && !live(f)) || !lv_obj_check_type(f, &lv_textarea_class)) return;
    if (lv_obj_has_flag(f, LV_OBJ_FLAG_USER_1) || lv_obj_has_flag(f, LV_OBJ_FLAG_HIDDEN)) {
        keyboardClose();
        return;
    }
    if (current) return;
    lv_obj_t* root=rootFor(f);
    if (!root || root==keys.panel) return;
    bool full=keys.full;
    keyboardClose();
    makeDock(f,root);
    if (full && keys.panel) dockSize(true);
}

bool helpOpen() { return s_help.shade != nullptr; }
lv_obj_t* helpBody() { return s_help_body; }
bool modalOpen() { return s_modal.shade || helpOpen(); }
bool noticeOpen() { return s_modal.shade && s_modal.notice; }

void closeHelp() {
    if (!helpOpen()) return;
    lv_obj_del(s_help.shade);
    lv_group_del(s_help.group);
    s_help = Modal{};
    s_help_body = nullptr;
    if (s_keypad) lv_indev_set_group(s_keypad,s_modal.group ? s_modal.group : s_page_group);
}

static void showHelp(const std::string& title, const std::string& extra) {
    if (helpOpen()) return;
    keyboardClose();
    s_help.group = lv_group_create();
    lv_group_set_default(s_help.group);
    if (s_keypad) lv_indev_set_group(s_keypad,s_help.group);
    auto* panel = s_help.shade = page(lv_layer_top());
    lv_obj_set_size(panel,kScreenW,kScreenH);
    lv_obj_set_style_bg_color(panel,theme::paper(),0);
    lv_obj_set_style_bg_opa(panel,LV_OPA_COVER,0);
    lv_obj_set_style_text_color(panel,theme::ink(),0);
    lv_obj_add_flag(panel,LV_OBJ_FLAG_CLICKABLE);

    auto* bar = buttonRow(panel);
    lv_obj_set_flex_flow(bar,LV_FLEX_FLOW_ROW);
    auto* heading = label(bar,TR("Help"),theme::kFontTitle,false);
    lv_obj_set_flex_grow(heading,1);
    auto* close = button(bar,TR("Close"),[]{ later(closeHelp); },true);
    lv_obj_set_style_text_font(close,theme::fontFor(theme::selectedFontPack(),theme::FontRole::Emphasis,1),0);
    lv_obj_set_size(close,84,36);
    lv_obj_set_style_pad_all(close,0,0);
    s_help_body = scrollBody(panel);
    lv_obj_set_style_pad_row(s_help_body,8,0);
    if (!title.empty()) label(s_help_body,title,theme::kFontEmphasis);
    label(s_help_body,help::guide(shell::currentAppId(),title),theme::kFontBody);
    if (!extra.empty()) label(s_help_body,extra,theme::kFontBody);
    lv_group_set_default(s_page_group);
}

void closeModal() {
    closeHelp();
    if (!s_modal.shade) return;
    if (s_modal.usbField) {
        keyboardClose();
        lv_textarea_set_text(s_modal.usbField, "");
    }
    lv_obj_del(s_modal.shade);
    if (s_modal.group) lv_group_del(s_modal.group);
    s_modal = Modal{};
    if (s_keypad) lv_indev_set_group(s_keypad, s_page_group);
    lv_group_set_default(s_page_group);
}

namespace {

lv_obj_t* modalBox(std::string_view title, std::string_view body) {
    closeModal();
    keyboardClose();
    s_modal.group = lv_group_create();
    lv_group_set_default(s_modal.group);
    if (s_keypad) lv_indev_set_group(s_keypad, s_modal.group);

    s_modal.shade = lv_obj_create(lv_layer_top());
    plain(s_modal.shade);
    lv_obj_set_style_bg_color(s_modal.shade, theme::paper(), 0);
    lv_obj_set_style_bg_opa(s_modal.shade, LV_OPA_COVER, 0);
    lv_obj_set_size(s_modal.shade, kScreenW, kScreenH);
    lv_obj_add_flag(s_modal.shade, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(s_modal.shade, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* box = lv_obj_create(s_modal.shade);
    lv_obj_remove_style_all(box);
    lv_obj_set_style_bg_color(box, theme::paper(), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(box, theme::ink(), 0);
    lv_obj_set_style_border_width(box, 2, 0);
    lv_obj_set_style_radius(box, 6, 0);
    lv_obj_set_style_pad_all(box, 10, 0);
    lv_obj_set_style_pad_row(box, 7, 0);
    lv_obj_set_style_text_color(box, theme::ink(), 0);
    lv_obj_set_width(box, kScreenW - 16);
    lv_obj_set_height(box, LV_SIZE_CONTENT);
    lv_obj_set_style_max_height(box, kScreenH - kBarH - 16, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_align(box, LV_ALIGN_CENTER, 0, kBarH / 2);

    constexpr lv_coord_t textWidth=kScreenW-16-24;
    auto* titleFont=theme::kFontTitle;
    const auto titleText=text::foldForFont(title);
    if(lv_txt_get_width(titleText.c_str(),titleText.size(),titleFont,0,LV_TEXT_FLAG_NONE)>textWidth)
        titleFont=theme::kFontEmphasis;
    if(lv_txt_get_width(titleText.c_str(),titleText.size(),titleFont,0,LV_TEXT_FLAG_NONE)>textWidth)
        titleFont=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Emphasis,1);
    lv_obj_t* t=foldedLabel(box,titleText,titleFont);
    lv_obj_set_width(t,LV_PCT(100));lv_label_set_long_mode(t,LV_LABEL_LONG_WRAP);
    if (!body.empty()) {

        lv_point_t ts{};
        lv_txt_get_size(&ts,titleText.c_str(),titleFont,0,0,textWidth,LV_TEXT_FLAG_NONE);
        const lv_coord_t limit=kScreenH-kBarH-16-24-ts.y-14-49;
        const std::string bodyText=text::foldForFont(body);
        const lv_font_t* alternatives[]={theme::kFontBody,
            theme::fontFor(theme::selectedFontPack(),theme::FontRole::Body,1),
            theme::fontFor(theme::selectedFontPack(),theme::FontRole::Small,1),
            theme::fontFor(theme::selectedFontPack(),theme::FontRole::Body,0)};
        const lv_font_t* font=alternatives[3];
        lv_point_t bs{};
        for(auto* candidate:alternatives) {
            lv_txt_get_size(&bs,bodyText.c_str(),candidate,0,0,textWidth,LV_TEXT_FLAG_NONE);
            font=candidate;if(bs.y<=limit)break;
        }
        auto* scroll=lv_obj_create(box);plain(scroll);
        lv_obj_set_flex_flow(scroll,LV_FLEX_FLOW_COLUMN);
        lv_obj_set_size(scroll,LV_PCT(100),LV_SIZE_CONTENT);
        lv_obj_set_style_max_height(scroll,limit,0);
        lv_obj_set_scroll_dir(scroll,LV_DIR_VER);
        lv_obj_set_scrollbar_mode(scroll,LV_SCROLLBAR_MODE_AUTO);
        auto* b=foldedLabel(scroll,bodyText,font);lv_obj_set_width(b,LV_PCT(100));
        lv_label_set_long_mode(b,LV_LABEL_LONG_WRAP);
    }
    return box;
}

void finishModal() {
    lv_group_set_default(s_page_group);
}

}

void confirm(std::string_view title, std::string_view body, const char* ok, Fn on_ok, const char* cancel) {
    lv_obj_t* box = modalBox(title, body);
    auto* btns=buttonRow(box);
    lv_obj_set_style_pad_all(btns,0,0);
    lv_obj_set_style_pad_column(btns,6,0);
    lv_obj_set_flex_flow(btns,LV_FLEX_FLOW_ROW);
    lv_obj_set_height(btns,38);
    auto make=[btns](const char* label,Fn action,bool primary) {
        auto* b=button(btns,label,std::move(action),primary);
        lv_obj_set_size(b,96,36);
        lv_obj_set_style_pad_all(b,0,0);
        const lv_font_t* font=theme::kFontEmphasis;
        if(lv_txt_get_width(label,std::strlen(label),font,0,LV_TEXT_FLAG_NONE)>90)
            font=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Emphasis,1);
        if(lv_txt_get_width(label,std::strlen(label),font,0,LV_TEXT_FLAG_NONE)>90)
            font=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Body,0);
        lv_obj_set_style_text_font(b,font,0);
    };
    make(cancel,[]{later(closeModal);},false);
    make(ok,[on_ok]{later([on_ok]{closeModal();if(on_ok)on_ok();});},true);
    finishModal();
}

UsbChoice usbChoice() { return s_modal.usb; }
lv_obj_t* usbInput() { return s_modal.usbField; }
void usbSubmit() {
    if (s_modal.usbField && s_modal.usb == UsbChoice::Waiting) s_modal.usb = UsbChoice::Storage;
}
void usbCountdown(const std::string& caption) {
    if (s_modal.usbTimer) lv_label_set_text(s_modal.usbTimer, caption.c_str());
}

void usbPrompt(const std::string& title, const char* hint, UsbChoice preferred) {
    auto* box = modalBox(title, "");
    s_modal.usb = UsbChoice::Waiting;
    if (hint) {
        // Keep the entire password prompt above the expanded touch keyboard.
        lv_obj_align(box, LV_ALIGN_CENTER, 0, 0);
        lv_obj_set_style_pad_ver(box, 5, 0);
        auto* field = s_modal.usbField = textarea(box, hint, true);
        lv_textarea_set_max_length(field, 64);
        lv_textarea_set_password_mode(field, true);
        lv_textarea_set_password_show_time(field, 0);
        lv_obj_add_flag(field, LV_OBJ_FLAG_USER_2);
        lv_group_focus_obj(field);
    } else {
        const auto* small = theme::fontFor(theme::selectedFontPack(),theme::FontRole::Small,1);
        lv_obj_set_style_pad_ver(box, 7, 0);
        lv_obj_set_style_pad_row(box, 5, 0);
        auto* note = rawLabel(box, TR("Storage pauses calls. This device restarts on entry and exit."), small);
        lv_obj_set_width(note, LV_PCT(100));
        s_modal.usbTimer = rawLabel(box, "", small);
        lv_obj_set_width(s_modal.usbTimer, LV_PCT(100));
    }
    auto* row = buttonRow(box);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_pad_gap(row, 4, 0);
    lv_obj_set_flex_flow(row, hint ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
    lv_obj_set_height(row, hint ? 38 : 118);
    auto make = [row,hint](const char* text, Fn fn, bool selected) {
        auto* btn = button(row, text, std::move(fn), selected);
        lv_obj_set_size(btn, hint ? 96 : LV_PCT(100), 36);
        lv_obj_set_style_pad_all(btn, 0, 0);
        auto* font = theme::fontFor(theme::selectedFontPack(),theme::FontRole::Emphasis,1);
        if (lv_txt_get_width(text,std::strlen(text),font,0,LV_TEXT_FLAG_NONE) > (hint ? 90 : 190))
            font = theme::fontFor(theme::selectedFontPack(),theme::FontRole::Body,0);
        lv_obj_set_style_text_font(btn, font, 0);
    };
    make(hint ? TR("Cancel") : TR("Charge only"), [] { s_modal.usb = UsbChoice::ChargeOnly; },
         !hint && preferred == UsbChoice::ChargeOnly);
    if (!hint)
        make(TR("Serial"), [] { s_modal.usb = UsbChoice::SerialPort; }, preferred == UsbChoice::SerialPort);
    make(hint ? TR("OK") : TR("Storage"), [] { s_modal.usb = UsbChoice::Storage; }, preferred == UsbChoice::Storage);
    finishModal();
}

void notice(std::string_view title,std::string_view body){
    auto* box=modalBox(title,body);
    s_modal.notice = true;
    auto* btns=buttonRow(box);
    auto* b=button(btns,TR("OK"),[]{later(closeModal);},true);
    lv_obj_set_height(b,36);
    finishModal();
}
static lv_obj_t* fullPanel(std::string_view title){
    auto* box=modalBox(title,"");
    lv_obj_clean(box);lv_obj_set_layout(box,0);
    lv_obj_set_style_max_height(box,kScreenH,0);lv_obj_set_size(box,kScreenW,kScreenH);
    lv_obj_set_style_pad_all(box,0,0);lv_obj_set_style_border_width(box,0,0);
    lv_obj_set_style_radius(box,0,0);lv_obj_align(box,LV_ALIGN_CENTER,0,0);
    lv_obj_clear_flag(box,LV_OBJ_FLAG_SCROLLABLE);
    return box;
}
static lv_obj_t* panelButton(lv_obj_t* box,int x,int y,int width,int height,const char* caption,Fn action) {
    auto* b=button(box,caption,[action]{if(action)later([action]{closeModal();action();});});
    lv_obj_set_size(b,width,height);
    lv_obj_set_pos(b,x,y);
    lv_obj_set_style_pad_all(b,0,0);
    lv_obj_set_style_text_font(b,theme::fontFor(0,theme::FontRole::Emphasis,0),0);
    if(!action){lv_obj_add_state(b,LV_STATE_DISABLED);lv_group_remove_obj(b);}
    return b;
}
lv_obj_t* taskPanel(const char* title,const char* stats,const char* page,Fn prev,Fn next,Fn refresh){
    auto* box=fullPanel(title);
    auto* head=rawLabel(box,title,theme::fontFor(0,theme::FontRole::Emphasis,1));
    lv_obj_set_pos(head,8,9);
    auto* close=panelButton(box,164,3,70,30,TR("Close"),[]{});
    lv_group_focus_obj(close);
    auto* summary=rawLabel(box,stats,theme::fontFor(0,theme::FontRole::Small,0));
    lv_obj_set_pos(summary,8,36);
    lv_obj_set_style_text_line_space(summary,1,0);
    if(prev)panelButton(box,6,283,45,33,LV_SYMBOL_LEFT,prev);
    if(next)panelButton(box,189,283,45,33,LV_SYMBOL_RIGHT,next);
    panelButton(box,56,283,128,33,page,refresh);
    return box;
}
void taskRow(lv_obj_t* box,unsigned index,const char* name,const char* info,Fn open,Fn close){
    const int y=87+49*index;
    auto* row=panelButton(box,6,y,close?181:228,45,"",open);
    lv_obj_clean(row);
    for(unsigned i=0;i<2;++i){
        auto* l=rawLabel(row,i?info:name,theme::fontFor(0,i?theme::FontRole::Small:theme::FontRole::Emphasis,0));
        lv_obj_set_width(l,close?164:212);
        lv_label_set_long_mode(l,LV_LABEL_LONG_DOT);
        lv_obj_set_pos(l,6,i?23:3);
    }
    if(close)panelButton(box,191,y,43,45,LV_SYMBOL_CLOSE,close);
}
void finishTasks(){finishModal();}
void quickPanel(const std::string& title,const std::vector<QuickTile>& tiles,uint8_t volume,Fn down,Fn up,uint8_t light,Fn dim,Fn brighten){
    auto* box=fullPanel(title);
    auto fit = [](const char* text, int width, int height, const lv_font_t* preferred) {
        for (auto* font : {preferred, theme::kFontStatus, theme::kFontKey, theme::fontFor(0,theme::FontRole::Small,0)}) {
            if (lv_font_get_line_height(font) <= height &&
                lv_txt_get_width(text, std::strlen(text), font, 0, LV_TEXT_FLAG_NONE) <= width) return font;
        }
        return theme::fontFor(3,theme::FontRole::Small,0);
    };
    const auto* caption = theme::fontFor(theme::selectedFontPack(),theme::FontRole::Emphasis,0);
    const auto* titleFont = fit(title.c_str(),118,26,caption);
    auto* heading=rawLabel(box,title,titleFont);
    lv_obj_set_size(heading,118,lv_font_get_line_height(titleFont));
    lv_label_set_long_mode(heading,LV_LABEL_LONG_CLIP);
    lv_obj_align(heading,LV_ALIGN_TOP_LEFT,8,(40-lv_font_get_line_height(titleFont))/2);
    auto* guide=button(box,"?",[title]{showHelp(title);});
    lv_obj_set_style_pad_all(guide,0,0);
    lv_obj_set_size(guide,32,32);lv_obj_set_pos(guide,129,4);
    auto* close=button(box,TR("Close"),[]{later(closeModal);});lv_obj_set_size(close,68,31);lv_obj_set_pos(close,166,4);
    lv_obj_set_style_pad_all(close,0,0);
    lv_obj_set_style_text_font(close,fit(TR("Close"),64,26,caption),0);
    lv_group_focus_obj(close);
    auto action=[](Fn f){return [f]{if(f)later([f]{closeModal();f();});};};
    auto icon=[](lv_obj_t* parent,const std::string& glyph){
        auto* ic=lv_label_create(parent);lv_obj_remove_style_all(ic);lv_obj_set_style_text_font(ic,theme::kFontRadioIcons,0);
        lv_label_set_text(ic,glyph.c_str());return ic;
    };
    for(unsigned i=0;i<tiles.size()&&i<9;++i){
        const auto& t=tiles[i];auto* b=button(box,"",action(t.toggle),t.selected);
        lv_obj_clean(b);lv_obj_set_size(b,73,55);lv_obj_set_pos(b,6+77*(i%3),40+59*(i/3));lv_obj_set_style_pad_all(b,0,0);
        auto* ic=icon(b,t.icon);
        if(t.icon==LV_SYMBOL_LIST)lv_obj_set_style_text_font(ic,theme::kFontTitle,0);
        lv_obj_align(ic,LV_ALIGN_TOP_MID,0,3);
        auto* label=rawLabel(b,t.label,fit(t.label.c_str(),69,15,theme::kFontStatus));lv_obj_set_size(label,69,15);
        lv_obj_set_style_text_align(label,LV_TEXT_ALIGN_CENTER,0);lv_label_set_long_mode(label,LV_LABEL_LONG_CLIP);
        lv_obj_align(label,LV_ALIGN_BOTTOM_MID,0,-1);
        if(t.selected){lv_obj_set_style_bg_color(b,theme::ink(),0);lv_obj_set_style_text_color(ic,theme::paper(),0);lv_obj_set_style_text_color(label,theme::paper(),0);}
        if(!t.toggle){lv_obj_add_state(b,LV_STATE_DISABLED);lv_group_remove_obj(b);}
    }
    auto control=[&](int y,const char* name,const std::string& value,const char* minus,const char* plus,Fn dec,Fn inc){
        auto* band=lv_obj_create(box);plain(band);lv_obj_set_size(band,228,48);lv_obj_set_pos(band,6,y);
        lv_obj_set_style_border_width(band,1,0);lv_obj_set_style_border_color(band,theme::ink(),0);
        lv_obj_set_style_radius(band,5,0);lv_obj_clear_flag(band,LV_OBJ_FLAG_SCROLLABLE);
        auto* nameLabel=rawLabel(band,name,fit(name,114,17,theme::kFontStatus));lv_obj_align(nameLabel,LV_ALIGN_TOP_MID,0,3);
        auto* val=rawLabel(band,value,fit(value.c_str(),114,22,theme::kFontEmphasis));lv_obj_align(val,LV_ALIGN_BOTTOM_MID,0,-3);
        auto key=[&](int x,const char* glyph,Fn fn){auto* b=button(band,"",action(fn));lv_obj_clean(b);lv_obj_set_size(b,52,42);lv_obj_set_pos(b,x,2);lv_obj_set_style_pad_all(b,0,0);lv_obj_center(icon(b,glyph));if(!fn){lv_obj_add_state(b,LV_STATE_DISABLED);lv_group_remove_obj(b);}};
        key(2,minus,dec);key(172,plus,inc);
    };
    control(218,TR("Volume"),std::to_string(volume)+"%","\xee\x85\x82","\xee\x85\x81",down,up);
    control(270,TR("Screen light"),std::to_string(light)+"/3","\xee\x85\x84","\xee\x85\x83",dim,brighten);
    finishModal();
}

static lv_obj_t* beginChoices(std::string_view title) {
    lv_obj_t* box = modalBox(title, "");
    lv_obj_t* list = lv_obj_create(box);
    plain(list);
    lv_obj_set_width(list, LV_PCT(100));
    lv_obj_set_height(list, LV_SIZE_CONTENT);
    lv_obj_set_style_max_height(list, 176, 0);
    lv_obj_set_scroll_dir(list,LV_DIR_VER);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    return list;
}

static void addChoice(lv_obj_t* list, std::string_view text, const Fn& fn) {
    if(!fn){
        auto* item=row(list,text,"","",{});
        lv_obj_add_state(item,LV_STATE_DISABLED);
        lv_obj_clear_flag(item,LV_OBJ_FLAG_CLICKABLE);
        lv_group_remove_obj(item);
        lv_obj_set_style_opa(item,LV_OPA_40,0);
        return;
    }
    row(list, text, "", "", [f = fn] {
        later([f] {
            closeModal();
            if (f) f();
        });
    });
}

static void endChoices(lv_obj_t* list, std::string_view title) {
    auto* box = lv_obj_get_parent(list);
    lv_obj_t* btns = buttonRow(box);
    auto* cancel = button(btns, TR("Cancel"), [] { later(closeModal); });
    auto* guide = button(btns, TR("Help"), [title=std::string(title)]{ showHelp(title); });
    for (auto* b : {cancel, guide}) {
        lv_obj_set_size(b,92,34);
        lv_obj_set_style_pad_all(b,0,0);
        lv_obj_set_style_text_font(b,theme::fontFor(theme::selectedFontPack(),theme::FontRole::Emphasis,1),0);
    }
    finishModal();
}

void choose(std::string_view title, const std::vector<std::pair<std::string, Fn>>& options) {
    auto* list = beginChoices(title);
    for (const auto& [text, fn] : options) addChoice(list, text, fn);
    endChoices(list, title);
}

lv_obj_t* compact(lv_obj_t* bar,std::string_view text,Fn fn,int width){
    auto* b=button(bar,text,fn);
    lv_obj_set_size(b,width,32);
    lv_obj_set_style_pad_all(b,0,0);
    auto* l=lv_obj_get_child(b,0);
    auto* font=theme::kFontSmall;
    if(lv_txt_get_width(text.data(),text.size(),font,0,LV_TEXT_FLAG_NONE)>width-4)
        font=theme::fontFor(theme::selectedFontPack(),theme::FontRole::Small,0);
    lv_obj_set_style_text_font(l,font,0);
    if(lv_txt_get_width(text.data(),text.size(),font,0,LV_TEXT_FLAG_NONE)>width-4)
        lv_obj_set_style_text_letter_space(l,-1,0);
    if(!fn){
        lv_obj_add_state(b,LV_STATE_DISABLED);
        lv_group_remove_obj(b);
        lv_obj_clear_flag(b,LV_OBJ_FLAG_CLICKABLE);
        // Dither disabled text explicitly on the one-bit e-paper panel.
        lv_obj_add_event_cb(l,[](lv_event_t* ev){
            auto* ctx=lv_event_get_draw_ctx(ev);lv_area_t a;lv_obj_get_coords(lv_event_get_target(ev),&a);
            lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.bg_color=theme::paper();d.bg_opa=LV_OPA_COVER;
            for(int y=a.y1;y<=a.y2;++y)for(int x=a.x1+(y%3);x<=a.x2;x+=3){
                lv_area_t dot;lv_area_set(&dot,x,y,x,y);lv_draw_rect(ctx,&d,&dot);
            }
        },LV_EVENT_DRAW_POST_END,nullptr);
    }
    return b;
}

void fileActions(std::string_view info,std::initializer_list<Choice> actions){
    auto* box=modalBox(TR("Details"),info);
    auto* scroll=lv_obj_get_child(box,1);
    lv_obj_set_style_pad_row(box,4,0);
    lv_obj_set_style_max_height(scroll,actions.size()>4?91:actions.size()==3?90:126,0);
    lv_obj_set_style_text_font(lv_obj_get_child(scroll,0),theme::kFontSmall,0);
    auto* bar=buttonRow(box);
    lv_obj_set_style_pad_all(bar,0,0);
    for(auto& c:actions){
        Fn action;
        if(c.action)action=[f=c.action]{later([f]{closeModal();f();});};
        compact(bar,c.text,action,actions.size()>3?97:198);
    }
    compact(bar,TR("Cancel"),[]{later(closeModal);},actions.size()%2&&actions.size()>3?97:198);
    finishModal();
}

void choose(std::string_view title, const Choice* options, size_t count) {
    auto* list = beginChoices(title);
    for (size_t i = 0; i < count; ++i) addChoice(list, options[i].text, options[i].action);
    endChoices(list, title);
}

void choose(std::string_view title, std::initializer_list<Choice> options) {
    choose(title, options.begin(), options.size());
}

[[gnu::noinline]] lv_obj_t* label(lv_obj_t* parent, const char* text, const lv_font_t* font, bool wrap) {
    return label(parent, std::string_view(text), font, wrap);
}
[[gnu::noinline]] lv_obj_t* section(lv_obj_t* parent, const char* text) {
    return section(parent, std::string_view(text));
}
[[gnu::noinline]] lv_obj_t* button(lv_obj_t* parent, const char* text, Fn fn, bool primary) {
    return button(parent, std::string_view(text), std::move(fn), primary);
}
[[gnu::noinline]] lv_obj_t* row(lv_obj_t* parent, const char* title, const char* sub, const char* right, Fn fn) {
    return row(parent, std::string_view(title), sub, right, std::move(fn));
}
[[gnu::noinline]] lv_obj_t* header(lv_obj_t* parent, const char* title, const char* action, Fn on_action) {
    return header(parent, std::string_view(title), action, std::move(on_action));
}
[[gnu::noinline]] void notice(const char* title, const char* body) {
    notice(std::string_view(title), body);
}
[[gnu::noinline]] void confirm(const char* title, const char* body, const char* ok, Fn on_ok, const char* cancel) {
    confirm(std::string_view(title), body, ok, std::move(on_ok), cancel);
}

void setKeypad(lv_indev_t* kp) { s_keypad = kp; }

lv_group_t* newPageGroup() {
    keyboardClose();
    if (s_page_group) lv_group_del(s_page_group);
    s_page_group = lv_group_create();
    lv_group_set_default(s_page_group);
    if (s_keypad && !modalOpen()) lv_indev_set_group(s_keypad, s_page_group);
    return s_page_group;
}

int focusedIndex() {
    if (!s_page_group) return -1;
    lv_obj_t* f = lv_group_get_focused(s_page_group);
    int i = 0;
    for (auto* p = static_cast<lv_obj_t**>(_lv_ll_get_head(&s_page_group->obj_ll)); p;
         p = static_cast<lv_obj_t**>(_lv_ll_get_next(&s_page_group->obj_ll, p))) {
        if (*p == f) return i;
        ++i;
    }
    return -1;
}

void focusIndex(int idx) {
    if (!s_page_group || idx < 0) return;
    int i = 0;
    for (auto* p = static_cast<lv_obj_t**>(_lv_ll_get_head(&s_page_group->obj_ll)); p;
         p = static_cast<lv_obj_t**>(_lv_ll_get_next(&s_page_group->obj_ll, p))) {
        if (i++ == idx) {
            lv_group_focus_obj(*p);
            return;
        }
    }
}

lv_obj_t* focused() { return s_page_group ? lv_group_get_focused(s_page_group) : nullptr; }

}

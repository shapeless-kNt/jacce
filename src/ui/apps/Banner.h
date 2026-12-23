#pragma once
#include "lvgl.h"
#include <array>

namespace jacce::ui::apps {
// Compact monochrome rendering of the original BitchX banner. See licenses/BitchX.txt.
namespace banner {
constexpr auto render(const char* art) {
    std::array<uint8_t, 8+28*36> data{};
    data[0]=data[1]=data[2]=data[3]=data[7]=255;
    unsigned x=0,y=0;
    for (;*art;++art) {
        char c=*art;
        if(c=='\n') { y+=4; x=0; continue; }
        unsigned mask=c==' '?0:c=='.'?0x006:c==39?0x240:c==96?0x840:
            c=='^'?0x540:c=='s'?0x367:c=='S'?0x767:c=='$'?0xfdf:0x7be;
        for(unsigned b=0;b<12;++b) if(mask&(2048>>b)) {
            unsigned col=x+b%3;
            data[8+(y+b/3)*28+col/8]|=0x80>>(col%8);
        }
        x+=3;
    }
    return data;
}
inline constexpr auto x=render(R"ART(    .sssSS$$s.s$$$$$$ $$sss..   s$$$^`$ss.   $$$$$s s$$$$  .s$$$$$s   s$s
 .$$$$$'  `$$$ $$$$$$ $$$$$$$$$s $$'   `$$$$s $$$'   `$$$  $$$$$$$'  s$$'
s$$$$'      `$s $$$$ $$' $$$ $$$ $      d$$$$s $$     $$$   `$$$$'  s$$'
$$$$$sss..ssS$'s$$$'s$' .$$' `$$ $     d$$$$$'s$$sssss$$$ $$$s`$$  s$'
$$$$$$$^^^^$$s $$$$     $$$  s  s$           s$$$     $$$ $$$$s`$$s'
$$$$'       `$$s $$     $$$s $$$$$       ..sSb $$     $$$      s$`$s
$$$'         $$$s $    .$$$$ `$$$$     d$$$$$$ $$$    $$$    .$'  `$s.
$$$s.      .s$$$$ $$  .$$$$$  `$$$$s.   $$$$$$ $$$s   $$$   s$     `$$$$s
`$$$$Xavier$$$$$'s$$s $$$$$$s   `S$$sss$$$$$'s$$$$$  s$$$ s$$s      `$$$')ART");
}
inline void showBanner(lv_obj_t* parent) {
    static lv_img_dsc_t desc{};
    desc.header.cf=LV_IMG_CF_INDEXED_1BIT;
    desc.header.w=222;
    desc.header.h=36;
    desc.data_size=banner::x.size();
    desc.data=banner::x.data();
    auto* image=lv_img_create(parent);
    lv_img_set_src(image,&desc);
}
}

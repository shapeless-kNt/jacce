#pragma once
#include "lvgl.h"
#include <vector>
#include <string>
#include <cstdlib>
#include <algorithm>
extern "C" bool jacce_inflate_ink_pool(const uint8_t*,size_t,uint8_t*,size_t);

namespace jacce::ui::apps::radioart {
struct Art {
    const char* name;
    const uint8_t* data;
    uint16_t length;
    uint8_t width,height;
};
#include "../assets/BitchRArt.inc"

inline const Art* find(std::string key,const Art* last) {
    if(key.empty() || key=="random" || key=="auto") {
        auto i=std::rand()%std::size(gallery);
        if(last==&gallery[i]) i=(i+1)%std::size(gallery);
        return &gallery[i];
    }
    if(key.compare(0,3,"bx:")==0) key.erase(0,3);
    if(key.empty()) return nullptr;
    if(key.size()==1 && key[0]>='0' && key[0]<='9') key="0"+key;
    const Art* result=nullptr;
    unsigned matches=0;
    for(const auto& item:gallery) {
        std::string name=item.name;
        if(name==key || name.substr(0,2)==key) return &item;
        if(name.find(key)!=name.npos) { result=&item; ++matches; }
    }
    return matches==1?result:nullptr;
}
struct Canvas {
    lv_img_dsc_t desc{};
    std::vector<uint8_t> pixels;
    ~Canvas(){ lv_img_cache_invalidate_src(&desc); }
};
inline bool show(lv_obj_t* parent,const Art& art) {
    std::vector<uint8_t> cells(art.width*art.height);
    if(!jacce_inflate_ink_pool(art.data,art.length,cells.data(),cells.size())) return false;
    auto* canvas=new Canvas;
    auto& desc=canvas->desc;
    desc.header.cf=LV_IMG_CF_INDEXED_1BIT;
    desc.header.w=std::min<unsigned>(222,3*art.width);
    desc.header.h=4*art.height;
    const unsigned stride=(desc.header.w+7)/8;
    auto& pixels=canvas->pixels;
    pixels.resize(8+stride*desc.header.h);
    pixels[0]=pixels[1]=pixels[2]=pixels[3]=pixels[7]=255;
    for(unsigned i=0;i<cells.size();++i) {
        const auto mask=masks[cells[i]];
        for(unsigned b=0;b<12;++b) if(mask&(2048>>b)) {
            const unsigned col=((i%art.width)*3+b%3)*desc.header.w/(3*art.width);
            pixels[8+(i/art.width*4+b/3)*stride+col/8]|=128>>(col%8);
        }
    }
    desc.data_size=pixels.size();
    desc.data=pixels.data();
    auto* image=lv_img_create(parent);
    lv_img_set_src(image,&desc);
    lv_obj_add_event_cb(image,[](lv_event_t* e){
        delete static_cast<Canvas*>(lv_event_get_user_data(e));
    },LV_EVENT_DELETE,canvas);
    return true;
}
}

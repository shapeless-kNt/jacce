#pragma once
#include <cstdint>
namespace jacce::ui {

struct EmergencyPresses {
    static constexpr uint32_t gap=650,total=2500;
    uint32_t first=0,last=0;
    unsigned count=0;
    void reset(){count=0;}
    bool press(uint32_t now){
        if(!count || now-last>gap || now-first>total){first=now;count=0;}
        last=now;
        if(++count==5){reset();return true;}return false;
    }
};

struct EmergencySlide {
    bool armed=false, middle=false;
    void cancel(){armed=middle=false;}
    void start(int x,int y,int width,int height){cancel();armed=x>=0&&x<=height+3&&y>=0&&y<height&&width>2*height;}
    bool move(int x,int y,int width,int height){
        if(!armed||y<0||y>=height||x<0||x>=width){cancel();return false;}
        if(x>=width/3&&x<=2*width/3)middle=true;
        return true;
    }
    bool release(int x,int y,int width,int height){
        const bool ok=move(x,y,width,height)&&middle&&x>=width-height/2-5;
        cancel();return ok;
    }
};
}

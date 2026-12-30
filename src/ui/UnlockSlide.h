#pragma once

#include <cstdint>

namespace jacce::ui {

// Shared hit geometry. Only unlock may act before the finger lifts.
struct SlideBounds {
    static bool starts(int x,int y,int width,int height) {
        return width>=2*height && height>0 && x>=-6 && x<=height+10 && y>=-5 && y<height+5;
    }
    static bool contains(int x,int y,int width,int height) {
        return x>=-12 && x<width+12 && y>=-18 && y<height+18;
    }
    static bool reached(int x,int start,int width) {
        return x-start>=112 && x*4>=width*3;
    }
};

// Own the contact until lift, including after switching to the PIN page.
// Input is sampled before rendering, independent of frame rate or midpoint.
struct UnlockSlide {
    enum class Result : uint8_t { Pass, Consume, OpenPin };
    bool down=false, captured=false, armed=false, preview=false;
    int start=0, x=0;
    uint32_t began=0, moved=0;

    // Coordinates are relative to the visible track. The controller may
    // report the last position on lift or an empty frame at (0,0).
    Result sample(int px,int py,bool pressed,int width,int height,uint32_t now,bool available) {
        const bool first=pressed && !down;
        down=pressed;
        if(first){
            captured=armed=available && SlideBounds::starts(px,py,width,height);
            start=x=px;
            began=moved=now;
            preview=false;
        }
        if(!captured) return Result::Pass;
        if(!pressed) captured=false;
        if(!available || !SlideBounds::contains(px,py,width,height))
            armed=false;
        // Require deliberate travel from the knob to the final quarter,
        // even if the first report was near the right edge of the hit area.
        if(armed && SlideBounds::reached(px,start,width)){
            armed=false;
            return Result::OpenPin;
        }
        if(!pressed) armed=false;
        if(armed && (px-x>3 || x-px>3)){x=px;moved=now;}
        return Result::Consume;
    }

    // Only a deliberate pause mid-drag gets an intermediate ink update.
    // Normal swipes go straight from the lock screen to the PIN in one job.
    bool showPreview(uint32_t now) {
        if(!armed || preview || x-start<32 || now-began<400 || now-moved<180) return false;
        preview=true;
        return true;
    }
};
}

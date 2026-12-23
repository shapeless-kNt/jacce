#pragma once
#include <cstdint>

namespace jacce::airtime {
// A single reader samples the monotonic TX counter from the radio task.
// Each bucket covers one minute, including the current partial minute.
class AirTimeHour {
    uint32_t values_[60]{};
    uint32_t last_=0, counter_=0, sum_=0, index_=0;
public:
    uint32_t update(uint32_t now,uint32_t counter) {
        uint32_t steps=(now-last_)/60000;
        last_+=steps*60000;
        if(steps>60) steps=60;
        while(steps--) {
            index_=(index_+1)%60;
            sum_-=values_[index_];
            values_[index_]=0;
        }
        const uint32_t amount=counter-counter_;
        counter_=counter;
        values_[index_]+=amount;
        sum_+=amount;
        return sum_;
    }
};
}

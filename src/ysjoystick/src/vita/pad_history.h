#pragma once

// sceCtrlPeek can return overlapping windows. Keep axes from the newest
// sample and latch short button presses only once between simulation ticks.
struct VitaPadHistory {
    unsigned long long last=0;
    template<class Sample>
    Sample read(const Sample *samples,int n){
        Sample result=samples[0];
        unsigned pressed=0;
        for(int i=0;i<n;++i){
            const auto &s=samples[i];
            if(s.timeStamp>result.timeStamp)result=s;
            if(last && s.timeStamp>last)pressed|=s.buttons;
        }
        last=result.timeStamp;
        result.buttons|=pressed;
        return result;
    }
};

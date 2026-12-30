#pragma once
namespace VitaTakeoff {
// Sample the first three airborne draws, then one per two simulation seconds.
struct FlightTrace {
    unsigned initial=0;
    double next=0;
    bool Report(bool airborne,double now){
        if(!airborne){initial=0;next=0;return false;}
        if(initial>=3 && now<next)return false;
        if(initial<3)++initial;
        next=now+2.0;
        return true;
    }
};
// Only used for manual ground control. A held throttle button may already
// be present in the previous sample taken while preparing the simulation.
inline bool RequestMax(bool maximum,bool idle){
    return maximum && !idle;
}
inline bool ReleaseBrake(double power,bool hold,bool toggleAssigned,bool axisAssigned){
    return power>=0.1 && !hold && !toggleAssigned && !axisAssigned;
}
}

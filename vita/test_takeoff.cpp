#include "takeoff.h"
#include <cassert>
int main(){
    using namespace VitaTakeoff;
    FlightTrace trace;
    for(int flight=0;flight<1000;++flight){
        assert(!trace.Report(false,17.34));
        assert(trace.Report(true,17.38));
        assert(trace.Report(true,17.42));
        assert(trace.Report(true,17.46));
        assert(!trace.Report(true,17.50));
        assert(trace.Report(true,19.50));
        assert(!trace.Report(true,19.51));
    }
    assert(RequestMax(true,false));
    assert(!RequestMax(false,false));
    assert(!RequestMax(true,true));
    assert(!RequestMax(false,true));
    assert(!ReleaseBrake(0.0,false,false,false));
    assert(ReleaseBrake(0.1,false,false,false));
    assert(ReleaseBrake(1.0,false,false,false));
    assert(!ReleaseBrake(1.0,true,false,false));
    assert(!ReleaseBrake(1.0,false,true,false));
    assert(!ReleaseBrake(1.0,false,false,true));
}

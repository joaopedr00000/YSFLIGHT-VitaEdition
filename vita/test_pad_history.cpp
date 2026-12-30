#include "../src/ysjoystick/src/vita/pad_history.h"
#include <cassert>
struct Sample {unsigned long long timeStamp; unsigned buttons; int lx;};
int main(){
    VitaPadHistory history;
    Sample startup[]={{1,1,0},{2,0,128}};
    assert(history.read(startup,2).buttons==0);
    Sample tap[]={{5,0,145},{4,2,120},{3,0,100},{2,0,128}};
    auto p=history.read(tap,4);
    assert(p.buttons==2 && p.lx==145);
    assert(history.read(tap,4).buttons==0);
    Sample hold[]={{5,0,145},{6,4,0},{7,4,255}};
    assert(history.read(hold,3).buttons==4);
    assert(history.read(hold,3).buttons==4);
    Sample release[]={{7,4,255},{8,0,128}};
    assert(history.read(release,2).buttons==0);
}

// PS Vita controller backend for the original YsJoyReader interface.
#include "../ysjoyreader.h"
#include "pad_history.h"
#include <psp2/ctrl.h>
#include <psp2/io/stat.h>
#include <cstring>
#include <cstdio>

namespace {
const unsigned masks[]={SCE_CTRL_CROSS,SCE_CTRL_CIRCLE,SCE_CTRL_SQUARE,SCE_CTRL_TRIANGLE,
    SCE_CTRL_LTRIGGER,SCE_CTRL_RTRIGGER,SCE_CTRL_START,SCE_CTRL_SELECT,
    SCE_CTRL_UP,SCE_CTRL_DOWN,SCE_CTRL_RIGHT,SCE_CTRL_LEFT};
int axisValue(unsigned raw)
{
    // Map 8-bit sticks to the original calibration range, with center dead zone.
    const int d=static_cast<int>(raw)-128;
    if(d>=-8 && d<=8) return 32768;
    if(d<0) return (d+128)*32768/120;
    return 32768+(d-8)*32767/119;
}
int hat(unsigned b)
{
    const int x=!!(b&SCE_CTRL_RIGHT)-!!(b&SCE_CTRL_LEFT);
    const int y=!!(b&SCE_CTRL_DOWN)-!!(b&SCE_CTRL_UP);
    if(y<0) return x<0?8:x>0?2:1;
    if(y>0) return x<0?6:x>0?4:5;
    return x<0?7:x>0?3:0;
}
}
YsJoyReaderElement::YsJoyReaderElement():exist(0),value(0),platformDependentInfoPtr(nullptr){}
YsJoyReaderElement::~YsJoyReaderElement(){}
YsJoyReaderAxis::YsJoyReaderAxis():min(0),max(65535),calibCenter(32768),calibMin(0),calibMax(65535){}
int YsJoyReaderHatSwitch::GetDiscreteValue() const {return value>=0 && value<=8?value:0;}
YsJoyReader::YsJoyReader():platformDependentInfoPtr(nullptr),joyId(-1){name[0]=0;}
YsJoyReader::~YsJoyReader(){}
class YsJoyReader::SetUpInfo {};
int YsJoyReader::SetUp(int id,const SetUpInfo &)
{
    if(id!=0 || sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE)<0) return 0;
    joyId=id;
    std::strcpy(name,"PS Vita built-in controller");
    for(int i=0;i<4;++i){axis[i].exist=1;axis[i].value=32768;}
    for(unsigned i=0;i<sizeof(masks)/sizeof(masks[0]);++i) button[i].exist=1;
    hatSwitch[0].exist=1;
    Read();
    return 1;
}
void YsJoyReader::Read()
{
    static VitaPadHistory history; // Only the built-in controller (id 0).
    SceCtrlData samples[17]={};
    const int n=sceCtrlPeekBufferPositive(0,samples+1,16);
    const bool fresh=sceCtrlPeekBufferPositive(0,samples,1)>0;
    if(!fresh && n<=0)
    {
        history.last=0;
        for(int i=0;i<4;++i) axis[i].value=32768;
        for(auto &b:button) b.value=0;
        hatSwitch[0].value=0;
        return;
    }
    // The single read follows the same path as the working menu. History
    // supplies missed edges only; never take older analog values over live.
    const auto pad=fresh?history.read(samples,1+(n>0?n:0)):history.read(samples+1,n);
    const unsigned raw[]={pad.lx,pad.ly,pad.rx,pad.ry};
    for(int i=0;i<4;++i) axis[i].value=axisValue(raw[i]);
    for(unsigned i=0;i<sizeof(masks)/sizeof(masks[0]);++i) button[i].value=!!(pad.buttons&masks[i]);
    hatSwitch[0].value=hat(pad.buttons);
}
int YsJoyReader::WriteCalibInfoFile(FILE *fp) const
{
    if(!fp || std::fprintf(fp,"BGNJOY %d\n",joyId)<0) return 0;
    for(int i=0;i<4;++i)
        if(std::fprintf(fp,"AXSINF %d %d %d %d\n",i,axis[i].calibCenter,axis[i].calibMin,axis[i].calibMax)<0) return 0;
    return std::fprintf(fp,"ENDJOY\n")>=0;
}
int YsJoyReader::ReadCalibInfoFile(FILE *fp)
{
    if(!fp) return 0;
    char line[256];
    while(std::fgets(line,sizeof(line),fp))
    {
        int i,c,lo,hi;
        if(!std::strncmp(line,"ENDJOY",6)) return 1;
        if(std::sscanf(line,"AXSINF %d %d %d %d",&i,&c,&lo,&hi)==4 &&
           i>=0 && i<4 && lo>=0 && hi<=65535 && lo<c && c<hi)
        {axis[i].calibCenter=c;axis[i].calibMin=lo;axis[i].calibMax=hi;}
    }
    return 0;
}
int YsJoyReaderSetUpJoystick(int &n,YsJoyReader js[],int cap)
{
    n=0;
    if(js && cap>0){YsJoyReader::SetUpInfo info;if(js[0].SetUp(0,info)) n=1;}
    return n;
}
FILE *YsJoyReaderOpenJoystickCalibrationFile(const char mode[])
{
    if(!mode) return nullptr;
    if(mode[0]=='w') sceIoMkdir("ux0:data/YSFlightVita",0777);
    return std::fopen("ux0:data/YSFlightVita/joystick.cal",mode);
}

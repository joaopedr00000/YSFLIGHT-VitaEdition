// Native implementation of the captainys/public FsSimpleWindow platform API.
// This is an integration component, not a separate simulator.
#define FSSIMPLEWINDOW_DONT_INCLUDE_OPENGL_HEADERS
#include <fssimplewindow.h>
#include <vitaGL.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/cpu.h>
#include <psp2/power.h>
#include <psp2/kernel/sysmem.h>
#include <cstdio>
#include <malloc.h>
#include "vita_diagnostics.h"
#include "impact.h"

// Strong newlib override: memory reserved from the expanded USER_RW budget.
extern "C" { unsigned int _newlib_heap_size_user = 192u*1024u*1024u; }
extern "C" unsigned YsVitaVboLive();
extern "C" unsigned long long YsVitaVboLiveBytes(),YsVitaVboPeakBytes(),YsVitaVboUploads(),YsVitaVboDraws();
void YsVitaMemoryReport(const char *stage,bool graphics){
    SceKernelFreeMemorySizeInfo m={};m.size=sizeof(m);
    const int rc=sceKernelGetFreeMemorySize(&m);
    const auto h=mallinfo();
    VitaDiagnostics::Sample("MEMORY stage=%s rc=%d heap_budget=%u heap_used=%u heap_free=%u user_free=%u cdram_free=%u phycont_free=%u\n",stage,rc,_newlib_heap_size_user,(unsigned)h.uordblks,(unsigned)h.fordblks,(unsigned)m.size_user,(unsigned)m.size_cdram,(unsigned)m.size_phycont);
    if(graphics){
        VitaDiagnostics::Sample("VBO stage=%s live=%u bytes=%llu peak=%llu uploads=%llu draws=%llu\n",
            stage,YsVitaVboLive(),YsVitaVboLiveBytes(),YsVitaVboPeakBytes(),YsVitaVboUploads(),YsVitaVboDraws());
    }
}
#include <unistd.h>
#include <deque>
#include <algorithm>

namespace {
constexpr int W=960,H=544;
bool open=false,initialized=false,exposure=false,visible=true,polling=false;
int mx=W/2,my=H/2,lb=0;
unsigned buttons=0;
bool flightInput=false;
bool menuInput=false,pointerVisible=false,clickArmed=false;
unsigned long long pointerTime=0;
float remX=0,remY=0;
long long previous=0;
unsigned long long presented=0;
std::deque<int> keys,chars;
struct MouseEvent {int event,lb,x,y;};
std::deque<MouseEvent> mouse;
FsVec2i touches[1]={};
int touchCount=0;
SceTouchPanelInfo panel={};
struct Mapping {unsigned button;int key;};
const Mapping map[]={
    {SCE_CTRL_UP,FSKEY_UP},{SCE_CTRL_DOWN,FSKEY_DOWN},
    {SCE_CTRL_LEFT,FSKEY_LEFT},{SCE_CTRL_RIGHT,FSKEY_RIGHT},
    {SCE_CTRL_START,FSKEY_ESC},{SCE_CTRL_CROSS,FSKEY_ENTER},
    {SCE_CTRL_CIRCLE,FSKEY_BS},{SCE_CTRL_SELECT,FSKEY_TAB}
};
template<class T> void enqueue(std::deque<T> &q,T v)
{
    if(q.size()>=128) q.pop_front();
    q.push_back(v);
}
template<class T> T pop(std::deque<T> &q,T fallback)
{
    if(q.empty()) return fallback;
    T v=q.front();q.pop_front();return v;
}
int scale(int v,int lo,int hi,int span)
{
    if(hi<=lo) return 0;
    return std::max(0,std::min(span-1,(v-lo)*span/(hi-lo+1)));
}
}
const FsSimpleWindowInternal *FsGetSimpleWindowInternal(){return nullptr;}
void FsOpenWindow(const FsOpenWindowOption &)
{
    if(open) return;
    if(!initialized)
    {
        YsVitaMemoryReport("before_vitagl",false);
        // vglInitExtended returns whether a resolution fallback occurred, not success.
        if(!fsOpenGLContextCreationCallBack || !fsOpenGLContextCreationCallBack(fsOpenGLContextCreationCallBackParam)){
            // Headroom for the full cockpit and scenery in a single scene.
            // Keep the default vitaGL priority, with cleanup on user core 2.
            vglSetupGarbageCollector(0x10000100,SCE_KERNEL_CPU_MASK_USER_2);
            vglSetVDMBufferSize(2*SCE_GXM_DEFAULT_VDM_RING_BUFFER_SIZE);
            vglSetVertexBufferSize(2*SCE_GXM_DEFAULT_VERTEX_RING_BUFFER_SIZE);
            vglSetFragmentBufferSize(2*SCE_GXM_DEFAULT_FRAGMENT_RING_BUFFER_SIZE);
            vglSetUSSEBufferSize(2*SCE_GXM_DEFAULT_FRAGMENT_USSE_RING_BUFFER_SIZE);
            vglSetCircularPoolSize(48*1024*1024);
            vglInitExtended(8*1024*1024,W,H,64*1024*1024,SCE_GXM_MULTISAMPLE_NONE);
        }
        YsVitaMemoryReport("after_vitagl",true);
        VitaDiagnostics::Sample("CLOCKS cpu_mhz=%d gpu_mhz=%d bus_mhz=%d\n",
            scePowerGetArmClockFrequency(),scePowerGetGpuClockFrequency(),scePowerGetBusClockFrequency());
        vglWaitVblankStart(GL_TRUE);
        sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
        sceTouchGetPanelInfo(SCE_TOUCH_PORT_FRONT,&panel);

        initialized=true;
    }
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_START);
    open=true;exposure=true;
    if(fsOpenGLInitializationCallBack) fsOpenGLInitializationCallBack(fsOpenGLInitializationCallBackParam);
    if(fsAfterWindowCreationCallBack) fsAfterWindowCreationCallBack(fsAfterWindowCreationCallBackParam);
}
int FsCheckWindowOpen(){return open;}
void FsCloseWindow(){open=false;sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_STOP);}
void FsResizeWindow(int,int){} // fixed physical framebuffer
void FsMaximizeWindow(){}
void FsUnmaximizeWindow(){}
void FsMakeFullScreen(){}
void FsGetWindowSize(int &w,int &h){w=W;h=H;}
void FsGetWindowPosition(int &x,int &y){x=y=0;}
void FsSetWindowTitle(const char[]){}
void FsShowMouseCursor(int show){visible=show!=0;}
int FsIsMouseCursorVisible(){return visible;}
void FsPushKey(int key){if(key>0 && key<FSKEY_NUM_KEYCODE) enqueue(keys,key);}
void FsPushChar(int c){if(c>0) enqueue(chars,c);}
int FsInkey(){return pop(keys,0);}
int FsInkeyChar(){return pop(chars,0);}
void YsVitaSetFlightInput(bool active,bool menu){
    if(flightInput==active && menuInput==menu)return;
    flightInput=active;menuInput=menu;
    if(active || menu)YsVitaMemoryReport(active?"flight_entry":"menu_entry",true);
    keys.clear();mouse.clear();lb=touchCount>0;
    pointerTime=0;remX=remY=0;
    pointerVisible=menu;
    clickArmed=false;
    exposure=true;
    VitaDiagnostics::Sample("INPUT menu=%d flight=%d\n",int(menu),int(active));
}
bool YsVitaMenuPointer(int &x,int &y){
    x=mx;y=my;
    return menuInput && pointerVisible;
}
int FsGetKeyState(int key){
    if(menuInput){
        if(key==FSKEY_ENTER)return !!(buttons&SCE_CTRL_TRIANGLE);
        if(key==FSKEY_ESC)return !!(buttons&(SCE_CTRL_CIRCLE|SCE_CTRL_START));
        if(key==FSKEY_BS)return 0;
        if(key==FSKEY_SHIFT)return !!(buttons&SCE_CTRL_LTRIGGER);
    }
    for(const auto &m:map) if(m.key==key && (!flightInput || m.button==SCE_CTRL_START)) return !!(buttons&m.button);
    return 0;
}
static int pointerStep(int raw,float seconds,float &fraction){
    const int d=raw-128;
    const int mag=(d<0?-d:d)-24;
    if(mag<=0){fraction=0;return 0;}
    const float ratio=mag/104.f;
    fraction+=(d<0?-1.f:1.f)*(45.f+740.f*ratio*ratio)*seconds;
    int pixels=int(fraction);
    fraction-=pixels;
    return pixels;
}
void FsPollDevice()
{
    if(polling || !open) return;
    polling=true;
    SceCtrlData pad={};
    const bool validPad=sceCtrlPeekBufferPositive(0,&pad,1)>0;
    unsigned next=validPad?pad.buttons:buttons;
    const unsigned pressed=next&~buttons;
    for(const auto &m:map){
        if(menuInput && (m.button==SCE_CTRL_CROSS || m.button==SCE_CTRL_CIRCLE))continue;
        if((!flightInput || m.button==SCE_CTRL_START) && (pressed&m.button))FsPushKey(m.key);
    }
    if(menuInput){
        if(pressed&SCE_CTRL_CIRCLE)FsPushKey(FSKEY_ESC);
        if(pressed&SCE_CTRL_TRIANGLE)FsPushKey(FSKEY_ENTER);
        if(pressed&SCE_CTRL_SQUARE)FsPushKey(FSKEY_SPACE);
        if(pressed&(SCE_CTRL_LTRIGGER|SCE_CTRL_RTRIGGER))FsPushKey(FSKEY_TAB);
    }
    buttons=next;
    SceTouchData data={};
    const int oldX=mx,oldY=my,oldLb=lb;
    const int samples=sceTouchPeek(SCE_TOUCH_PORT_FRONT,&data,1);
    if(samples>0)touchCount=0;
    if(samples>0 && data.reportNum>0)
    {
        mx=scale(data.report[0].x,panel.minAaX,panel.maxAaX,W);
        my=scale(data.report[0].y,panel.minAaY,panel.maxAaY,H);
        touches[0].v[0]=mx;touches[0].v[1]=my;touchCount=1;
    }
    lb=touchCount>0;
    if(menuInput){
        const unsigned long long now=sceKernelGetProcessTimeWide();
        const float dt=pointerTime?std::min(50000ULL,now-pointerTime)*0.000001f:0.f;
        pointerTime=now;
        if(touchCount){
            pointerVisible=false;clickArmed=false;
        }else if(validPad){
            if(!(next&SCE_CTRL_CROSS))clickArmed=true;
            lb=clickArmed && (next&SCE_CTRL_CROSS);
            mx=std::max(0,std::min(W-1,mx+pointerStep(pad.lx,dt,remX)));
            my=std::max(0,std::min(H-1,my+pointerStep(pad.ly,dt,remY)));
            if(mx!=oldX || my!=oldY || lb)pointerVisible=true;
        }else lb=oldLb && pointerVisible;
        if(mx!=oldX || my!=oldY || lb!=oldLb || pressed)exposure=true;
    }
    if(oldLb!=lb) enqueue(mouse,MouseEvent{lb?FSMOUSEEVENT_LBUTTONDOWN:FSMOUSEEVENT_LBUTTONUP,lb,mx,my});
    else if(oldX!=mx || oldY!=my) enqueue(mouse,MouseEvent{FSMOUSEEVENT_MOVE,lb,mx,my});
    if(fsPollDeviceHook) fsPollDeviceHook(fsPollDeviceHookParam);
    polling=false;
}
void FsPushOnPaintEvent(){exposure=true;}
int FsCheckWindowExposure(){int e=exposure;exposure=false;return e;}
void FsGetMouseState(int &l,int &m,int &r,int &x,int &y){l=lb;m=r=0;x=mx;y=my;}
int FsGetMouseEvent(int &l,int &m,int &r,int &x,int &y)
{
    auto e=pop(mouse,MouseEvent{FSMOUSEEVENT_NONE,lb,mx,my});
    l=e.lb;m=r=0;x=e.x;y=e.y;return e.event;
}
void FsSetMousePosition(int x,int y){mx=std::max(0,std::min(W-1,x));my=std::max(0,std::min(H-1,y));}
int FsGetNumCurrentTouch(){return touchCount;}
const FsVec2i *FsGetCurrentTouch(){return touchCount?touches:nullptr;}
namespace VitaImpact {
static unsigned effects=0,seen=0,immediate=0;
void Mark(Effect effect){effects|=effect;}
bool UseImmediate(){
    // Bound extra GL1 storage across all passes to 96*96*104 bytes.
    // Larger volleys continue through the original VBO renderer.
    if(immediate>=96)return false;
    ++immediate;
    return true;
}
}
void FsSwapBuffers(){
    if(!open || (fsSwapBuffersHook && fsSwapBuffersHook(fsSwapBuffersHookParam)))return;
    static unsigned long long prev=0,start=0,worst=0,maxSwap=0;
    static unsigned count=0,slow=0,stalls=0;
    const auto first=VitaImpact::effects & ~VitaImpact::seen;
    if(first){
        VitaDiagnostics::Log("FX_SUBMIT frame=%llu first=%x active=%x impacts=%u\n",
            presented+1,first,VitaImpact::effects,VitaImpact::immediate);
    }
    const auto before=sceKernelGetProcessTimeWide();
    // The simulator draws its own dialogs. No SceCommonDialog is open.
    vglSwapBuffers(GL_FALSE);
    ++presented;
    if(first){
        // Fence only the first complete frame for each new effect, after
        // submission, so the log distinguishes CPU drawing from GPU completion.
        glFinish();
        VitaDiagnostics::Log("FX_COMPLETE frame=%llu first=%x\n",presented,first);
        VitaImpact::seen|=first;
    }
    VitaImpact::effects=VitaImpact::immediate=0;
    const unsigned long long now=sceKernelGetProcessTimeWide();
    if(prev){
        const auto dt=now-prev;
        ++count;
        slow+=dt>50000;
        stalls+=dt>100000;
        worst=std::max(worst,dt);
        maxSwap=std::max(maxSwap,now-before);
        if(now-start>=5000000){
            VitaDiagnostics::Sample("PACING frames=%u elapsed_us=%llu worst_us=%llu swap_max_us=%llu over50=%u over100=%u\n",
                count,now-start,worst,maxSwap,slow,stalls);
            count=slow=stalls=0;
            worst=maxSwap=0;
            start=now;
        }
    }else start=now;
    prev=now;
}
unsigned long long YsVitaPresentedFrames(){return presented;}
void FsSleep(int ms){while(ms>0){int chunk=std::min(ms,1000);sceKernelDelayThread(chunk*1000);ms-=chunk;}}
long long FsSubSecondTimer(){return sceKernelGetProcessTimeWide()/1000;}
long long FsPassedTime(){const auto now=FsSubSecondTimer();const auto elapsed=previous?now-previous:0;previous=now;return elapsed;}
void FsChangeToProgramDir(){chdir("app0:/");}
// Native keyboard/IME remains unsupported; explicitly advertise this.
int FsEnableIME(){return 0;}
void FsDisableIME(){}
int FsIsNativeTextInputAvailable(){return 0;}
int FsOpenNativeTextInput(int,int,int,int){return 0;}
void FsCloseNativeTextInput(){}
void FsSetNativeTextInputText(const wchar_t[]){}
int FsGetNativeTextInputTextLength(){return 0;}
void FsGetNativeTextInputText(wchar_t s[],int n){if(s && n>0) s[0]=0;}
int FsGetNativeTextInputEvent(){return FSNATIVETEXTEVENT_NONE;}

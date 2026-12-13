// Native implementation of the captainys/public FsSimpleWindow platform API.
// This is an integration component, not a separate simulator.
#define FSSIMPLEWINDOW_DONT_INCLUDE_OPENGL_HEADERS
#include <fssimplewindow.h>
#include <vitaGL.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <cstdio>
#include <malloc.h>

// Strong newlib override: memory reserved from the expanded USER_RW budget.
extern "C" { unsigned int _newlib_heap_size_user = 192u*1024u*1024u; }
void YsVitaMemoryReport(const char *stage,bool graphics){
    SceKernelFreeMemorySizeInfo m={};m.size=sizeof(m);
    const int rc=sceKernelGetFreeMemorySize(&m);
    const auto h=mallinfo();
    if(auto f=std::fopen("ux0:data/YSFlightVita/native.log","a")){
        std::fprintf(f,"MEMORY stage=%s rc=%d heap_budget=%u heap_used=%u heap_free=%u user_free=%u cdram_free=%u phycont_free=%u",stage,rc,_newlib_heap_size_user,(unsigned)h.uordblks,(unsigned)h.fordblks,(unsigned)m.size_user,(unsigned)m.size_cdram,(unsigned)m.size_phycont);
        if(graphics)std::fprintf(f," vgl_ram_free=%u vgl_vram_free=%u",(unsigned)vglMemFree(VGL_MEM_RAM),(unsigned)vglMemFree(VGL_MEM_VRAM));
        std::fputc('\n',f);std::fclose(f);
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
        if(!fsOpenGLContextCreationCallBack || !fsOpenGLContextCreationCallBack(fsOpenGLContextCreationCallBackParam))
            vglInitExtended(4*1024*1024,W,H,96*1024*1024,SCE_GXM_MULTISAMPLE_NONE);
        YsVitaMemoryReport("after_vitagl",true);
        vglWaitVblankStart(GL_TRUE);
        sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
        sceTouchGetPanelInfo(SCE_TOUCH_PORT_FRONT,&panel);
        sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_START);
        initialized=true;
    }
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
void YsVitaSetFlightInput(bool active){if(flightInput!=active){flightInput=active;keys.clear();}}
int FsGetKeyState(int key){for(const auto &m:map) if(m.key==key && (!flightInput || m.button==SCE_CTRL_START)) return !!(buttons&m.button);return 0;}
void FsPollDevice()
{
    if(polling || !open) return;
    polling=true;
    SceCtrlData pad={};
    unsigned next=sceCtrlPeekBufferPositive(0,&pad,1)>0?pad.buttons:0;
    for(const auto &m:map) if((!flightInput || m.button==SCE_CTRL_START) && (next&m.button) && !(buttons&m.button)) FsPushKey(m.key);
    buttons=next;
    SceTouchData data={};
    const int oldX=mx,oldY=my,oldLb=lb;
    touchCount=0;
    if(sceTouchPeek(SCE_TOUCH_PORT_FRONT,&data,1)>0 && data.reportNum>0)
    {
        mx=scale(data.report[0].x,panel.minAaX,panel.maxAaX,W);
        my=scale(data.report[0].y,panel.minAaY,panel.maxAaY,H);
        touches[0].v[0]=mx;touches[0].v[1]=my;touchCount=1;
    }
    lb=touchCount>0;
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
void FsSwapBuffers(){if(open && (!fsSwapBuffersHook || !fsSwapBuffersHook(fsSwapBuffersHookParam))){vglSwapBuffers(GL_FALSE);++presented;}}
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

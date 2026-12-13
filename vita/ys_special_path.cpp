// Native replacement for captainys/public's Linux special-path backend.
// Keep packaged resources read-only and put all mutable data under ux0:data.
#include <ysclass.h>
#include <ysspecialpath.h>
#include <psp2/io/stat.h>
namespace {
YSRESULT userPath(YsString &path){
    const char *root="ux0:data/YSFlightVita";
    SceIoStat st={};
    if(sceIoGetstat(root,&st)<0){
        sceIoMkdir(root,0777);
        if(sceIoGetstat(root,&st)<0) return YSERR;
    }
    if(!SCE_S_ISDIR(st.st_mode)) return YSERR;
    path.Set(root);
    return YSOK;
}
template<class F> YSRESULT widePath(YsWString &w,F f){
    YsString p;
    if(YSOK!=f(p)) return YSERR;
    w.SetUTF8String(p);
    return YSOK;
}
}
YSRESULT YsSpecialPath::GetProgramFileName(YsString &p){p.Set("app0:/eboot.bin");return YSOK;}
YSRESULT YsSpecialPath::GetProgramFileName(YsWString &p){return widePath(p,[](YsString &s){return GetProgramFileName(s);});}
YSRESULT YsSpecialPath::GetProgramBaseDir(YsString &p){p.Set("app0:/");return YSOK;}
YSRESULT YsSpecialPath::GetProgramBaseDir(YsWString &p){return widePath(p,[](YsString &s){return GetProgramBaseDir(s);});}
YSRESULT YsSpecialPath::GetUserDir(YsString &p){return userPath(p);}
YSRESULT YsSpecialPath::GetUserDir(YsWString &p){return widePath(p,userPath);}
YSRESULT YsSpecialPath::GetUserDocDir(YsString &p){return userPath(p);}
YSRESULT YsSpecialPath::GetUserDocDir(YsWString &p){return widePath(p,userPath);}
YSRESULT YsSpecialPath::GetUserAppDataDir(YsString &p){return userPath(p);}
YSRESULT YsSpecialPath::GetUserAppDataDir(YsWString &p){return widePath(p,userPath);}
YSRESULT YsSpecialPath::GetAllUsersDir(YsString &){return YSERR;}
YSRESULT YsSpecialPath::GetAllUsersDir(YsWString &){return YSERR;}

#pragma once
// No dependence on stdio append mode, current working directory or graceful exit.
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <cstdio>
#include <cstdarg>
#include <cstring>
namespace VitaDiagnostics {
constexpr const char *Path="ux0:/data/YSFlightVita/native-b034.log";
constexpr const char *Previous="ux0:/data/YSFlightVita/native-b034-previous.log";
inline void Write(const char *line,bool sync=true){
    const auto len=std::strlen(line);
    SceUID fd=sceIoOpen(Path,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_APPEND,0666);
    if(fd<0){std::fprintf(stderr,"YSFLIGHT LOG open rc=%x\n",(unsigned)fd);return;}
    size_t off=0;
    while(off<len){
        auto n=sceIoWrite(fd,line+off,len-off);
        if(n<=0){std::fprintf(stderr,"YSFLIGHT LOG write rc=%x\n",(unsigned)n);break;}
        off+=(size_t)n;
    }
    if(sync){
        int rc=sceIoSyncByFd(fd,0);
        if(rc<0)std::fprintf(stderr,"YSFLIGHT LOG sync rc=%x\n",(unsigned)rc);
    }
    sceIoClose(fd);
}
inline void Sample(const char *fmt,...){
    char buf[1024];va_list args;va_start(args,fmt);
    std::vsnprintf(buf,sizeof(buf),fmt,args);va_end(args);
    Write(buf,false);
}
inline void Log(const char *fmt,...){
    char buf[1024];va_list args;va_start(args,fmt);
    std::vsnprintf(buf,sizeof(buf),fmt,args);va_end(args);
    Write(buf);
}
inline void Start(){
    sceIoMkdir("ux0:/data",0777);
    sceIoMkdir("ux0:/data/YSFlightVita",0777);
    // Keep a previous session even when the user restarts after a GPU crash.
    SceIoStat st={};
    if(sceIoGetstat(Path,&st)>=0){
        sceIoRemove(Previous);
        if(sceIoRename(Path,Previous)<0)Log("LOG_ROTATE_FAILED: preserving existing session\n");
    }
    Log("YSFLIGHT ORIGINAL ARM START\nLOG_BACKEND critical_sync B034 YSFL00034\n");
}
}

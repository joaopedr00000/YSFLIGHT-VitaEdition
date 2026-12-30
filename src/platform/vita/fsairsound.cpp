// Native audio backend for original YSFLIGHT WAV assets.
// CPU-side mono PCM decode once, fixed-point resampling, dedicated Vita
// audio output thread. No disk access or heap allocation per audio block.
#include <ysclass.h>
#include <fsairsound.h>
#include <psp2/audioout.h>
#include <psp2/kernel/cpu.h>
#include <psp2/kernel/threadmgr.h>
#include <atomic>
#include <thread>
#include <mutex>
#include <array>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <cmath>

namespace {
constexpr unsigned Rate=48000, Block=512, MaxFile=2*1024*1024;
struct Sample { std::vector<int16_t> pcm; unsigned rate=0; };
uint32_t le32(const unsigned char *p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
unsigned le16(const unsigned char *p){return unsigned(p[0])|(unsigned(p[1])<<8);}
bool load(Sample &s,const char *name){
    char path[128];std::snprintf(path,sizeof(path),"app0:/sound/%s.wav",name);
    auto f=std::fopen(path,"rb");if(!f)return false;
    if(std::fseek(f,0,SEEK_END)!=0){std::fclose(f);return false;}
    long len=std::ftell(f);
    if(len<44||len>(long)MaxFile){std::fclose(f);return false;}
    std::rewind(f);std::vector<unsigned char> raw((size_t)len);
    bool ok=std::fread(raw.data(),1,raw.size(),f)==raw.size();std::fclose(f);
    if(!ok||std::memcmp(raw.data(),"RIFF",4)||std::memcmp(raw.data()+8,"WAVE",4))return false;
    unsigned format=0,channels=0,bits=0,rate=0;size_t off=0,bytes=0;
    for(size_t pos=12;pos+8<=raw.size();){
        size_t n=le32(raw.data()+pos+4),start=pos+8;
        if(n>raw.size()-start)return false;
        if(!std::memcmp(raw.data()+pos,"fmt ",4)&&n>=16){
            format=le16(raw.data()+start);channels=le16(raw.data()+start+2);
            rate=le32(raw.data()+start+4);bits=le16(raw.data()+start+14);
        }else if(!std::memcmp(raw.data()+pos,"data",4)){off=start;bytes=n;}
        pos=start+n+(n&1);
    }
    if(format!=1||channels!=1||(bits!=8&&bits!=16)||rate<4000||rate>48000||!off||bytes<bits/8)return false;
    s.rate=rate;s.pcm.resize(bytes/(bits/8));
    for(size_t i=0;i<s.pcm.size();++i){
        s.pcm[i]=bits==8?int16_t((int(raw[off+i])-128)*256):int16_t(le16(raw.data()+off+2*i));
    }
    return true;
}
struct Voice {
    const Sample *s=nullptr;uint64_t phase=0;uint32_t step=0;bool repeat=false;
    void set(const Sample *next,bool loop,bool restart=false){
        if(!restart&&s==next)return;
        s=(next&&!next->pcm.empty())?next:nullptr;phase=0;repeat=loop;
        step=s?(uint32_t)((uint64_t(s->rate)<<16)/Rate):0;
    }
    int next(){
        if(!s)return 0;
        size_t i=(size_t)(phase>>16),n=s->pcm.size();
        if(i>=n){if(!repeat){s=nullptr;return 0;}phase%=uint64_t(n)<<16;i=(size_t)(phase>>16);}
        size_t j=i+1<n?i+1:(repeat?0:i);
        int a=s->pcm[i],b=s->pcm[j];
        int result=a+(int)((int64_t(b-a)*(phase&65535))/65536);
        phase+=step;return result;
    }
};
const char *effects[FSSND_NUM_ONETIMETYPE]={
    nullptr,"damage","missile","bang","blast","touchdwn","hit","blast2",
    "retractldg","extendldg","bombsaway","rocket","notice","notice","notice"
};
const char *alarms[FSSND_NUM_ALARMTYPE]={nullptr,"stallhorn","warning","gearhorn"};
struct Audio {
    std::array<Sample,10> jet,prop;
    std::array<Sample,FSSND_NUM_ONETIMETYPE> fx;
    std::array<Sample,FSSND_NUM_ALARMTYPE> alarm;
    Sample burner,gun;
    std::atomic<bool> running{false},master{true},environment{true},oneTime{true};
    std::atomic<int> engine{0},level{0},machine{0},warning{0};
    std::atomic<unsigned> reset{0};
    std::mutex qMutex;
    std::array<int,32> events{};
    unsigned read=0,write=0;
    std::thread worker;
    unsigned loaded=0;
    void log(const char *tag,long a,long b=0){
        if(auto f=std::fopen("ux0:data/YSFlightVita/audio-b034.log","a")){
            std::fprintf(f,"%s a=%ld b=%ld\n",tag,a,b);std::fclose(f);
        }
    }
    void enqueue(int e){
        std::lock_guard<std::mutex> lock(qMutex);
        const unsigned next=(write+1)%events.size();
        if(next==read)read=(read+1)%events.size();
        events[write]=e;write=next;
    }
    void clear(){
        engine=0;machine=0;warning=0;++reset;
        std::lock_guard<std::mutex> lock(qMutex);read=write=0;
    }
    void start(){
        if(running)return;
        if(worker.joinable())worker.join();
        loaded=0;char name[20];
        for(unsigned i=0;i<10;++i){
            std::snprintf(name,sizeof(name),"engine%u",i);loaded+=load(jet[i],name);
            std::snprintf(name,sizeof(name),"prop%u",i);loaded+=load(prop[i],name);
        }
        loaded+=load(burner,"burner");loaded+=load(gun,"gun");
        for(unsigned i=1;i<fx.size();++i)loaded+=load(fx[i],effects[i]);
        for(unsigned i=1;i<alarm.size();++i)loaded+=load(alarm[i],alarms[i]);
        if(!loaded){log("AUDIO_NO_ASSETS",0);return;}
        running=true;
        try{worker=std::thread([this]{mix();});}
        catch(...){running=false;log("AUDIO_THREAD_FAIL",0);}
    }
    void stop(){
        running=false;
        if(worker.joinable())worker.join();
        clear();
    }
    ~Audio(){stop();}
    void mix(){
        const auto tid=sceKernelGetThreadId();
        const int rcAffinity=sceKernelChangeThreadCpuAffinityMask(tid,SCE_KERNEL_CPU_MASK_USER_1);
        log("AUDIO_AFFINITY",rcAffinity,sceKernelGetThreadCpuAffinityMask(tid));
        int port=sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN,Block,Rate,SCE_AUDIO_OUT_MODE_STEREO);
        log("AUDIO_PORT",port,loaded);
        if(port<0){running=false;return;}
        Voice motor,gunVoice,alarmVoice;std::array<Voice,4> shots{};
        unsigned seen=reset.load(),cursor=0;long blocks=0,nonzero=0;
        alignas(64) std::array<int16_t,Block*2> pcm{};
        while(running){
            unsigned r=reset.load();
            if(r!=seen){motor={};gunVoice={};alarmVoice={};for(auto &v:shots)v={};seen=r;}
            const bool enabled=master.load(),env=enabled&&environment.load(),ones=enabled&&oneTime.load();
            const int type=engine.load(),l=std::max(0,std::min(9,level.load()));
            const Sample *s=nullptr;
            if(env){
                if(type==FSSND_ENGINE_JETNORMAL)s=&jet[l];
                else if(type==FSSND_ENGINE_JETAFTERBURNER)s=&burner;
                else if(type==FSSND_ENGINE_PROPELLER||type==FSSND_ENGINE_TURBOPROP||type==FSSND_ENGINE_HELICOPTER)s=&prop[l];
            }
            motor.set(s,true);
            gunVoice.set(env&&machine.load()==FSSND_MACHINEGUN_MACHINEGUN?&gun:nullptr,true);
            const int a=warning.load();
            alarmVoice.set(env&&a>0&&a<(int)alarm.size()?&alarm[a]:nullptr,true);
            {
                std::lock_guard<std::mutex> lock(qMutex);
                while(read!=write){
                    int e=events[read];read=(read+1)%events.size();
                    if(ones&&e>0&&e<(int)fx.size()){
                        shots[cursor].set(&fx[e],false,true);cursor=(cursor+1)%shots.size();
                    }
                }
            }
            if(!ones)for(auto &v:shots)v={};
            bool audible=false;
            for(unsigned i=0;i<Block;++i){
                int v=motor.next()/3+gunVoice.next()/3+alarmVoice.next()/2;
                for(auto &shot:shots)v+=shot.next()/3;
                v=std::max(-32768,std::min(32767,v));
                pcm[2*i]=pcm[2*i+1]=(int16_t)v;audible|=v!=0;
            }
            int rc=sceAudioOutOutput(port,pcm.data());
            if(rc<0){log("AUDIO_OUTPUT_FAIL",rc,blocks);break;}
            ++blocks;if(audible)++nonzero;
            if(blocks==10||blocks%2000==0)log("AUDIO_BLOCKS",blocks,nonzero);
        }
        sceAudioOutReleasePort(port);running=false;
    }
};
Audio audio;
}
void FsSoundInitialize(){audio.start();}
void FsSoundTerminate(){audio.stop();}
void FsSoundSetMasterSwitch(YSBOOL sw){audio.master=sw==YSTRUE;}
void FsSoundSetEnvironmentalSwitch(YSBOOL sw){audio.environment=sw==YSTRUE;}
void FsSoundSetOneTimeSwitch(YSBOOL sw){audio.oneTime=sw==YSTRUE;}
void FsSoundStopAll(){audio.clear();}
void FsSoundSetVehicleName(const char []){}
void FsSoundSetEngine(FSSND_ENGINETYPE t,int,const double p){audio.engine=t;audio.level=std::isfinite(p)?(int)(std::max(0.0,std::min(1.0,p))*9.999):0;}
void FsSoundSetMachineGun(FSSND_MACHINEGUNTYPE t){audio.machine=t;}
void FsSoundSetAlarm(FSSND_ALARMTYPE t){audio.warning=t;}
void FsSoundSetOneTime(FSSND_ONETIMETYPE t){if(audio.running&&audio.master&&audio.oneTime)audio.enqueue(t);}
void FsSoundKeepPlaying(){}
void FsVoiceStopAll(){}
void FsVoiceSpeak(int,const FsVoicePhrase []){} // Desktop speech plug-in has no native backend yet.
void FsVoiceKeepSpeaking(){}

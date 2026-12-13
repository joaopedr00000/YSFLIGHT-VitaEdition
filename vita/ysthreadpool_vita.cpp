/* ////////////////////////////////////////////////////////////

File Name: ysthreadpool.cpp
Copyright (c) 2017 Soji Yamakawa.  All rights reserved.
http://www.ysflight.com

Redistribution and use in source and binary forms, with or without modification, 
are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, 
   this list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice, 
   this list of conditions and the following disclaimer in the documentation 
   and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" 
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, 
THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR 
PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS 
BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR 
CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE 
GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) 
HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT 
LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT 
OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

//////////////////////////////////////////////////////////// */


#include "ysthreadpool.h"
#include <psp2/kernel/threadmgr.h>
#include <atomic>
#include <algorithm>
#include <cstdio>
#include <exception>
#include <memory>
// One persistent native pool for all simulation/particle users. The caller
// participates, nested work runs inline, and only useful workers are woken.
namespace {
struct Pool {
    std::mutex m, errorMutex;
    std::condition_variable wake,done;
    std::vector<std::thread> threads;
    std::atomic_flag busy=ATOMIC_FLAG_INIT;
    std::atomic<long long> next{0};
    std::atomic<unsigned> inFlight{0},peak{0};
    std::atomic<unsigned long long> claims[4]{};
    const std::function<void()> *tasks=nullptr;
    long long count=0;
    unsigned workers=0,wanted=0,remaining=0;
    unsigned long long epoch=0,batches=0;
    bool stopping=false,ready=false;
    std::exception_ptr error;
    Pool(){
        for(unsigned i=0;i<3;++i){
            ready=false;
            try{threads.emplace_back([this,i]{worker(i);});}
            catch(...){break;}
            std::unique_lock<std::mutex> lock(m);
            done.wait(lock,[&]{return ready;});
            if(workers!=i+1)break;
        }
        log("POOL_INIT");
    }
    ~Pool(){
        {std::lock_guard<std::mutex> lock(m);stopping=true;}
        wake.notify_all();
        for(auto &t:threads)if(t.joinable())t.join();
    }
    void log(const char *tag){
        if(auto f=std::fopen("ux0:data/YSFlightVita/native.log","a")){
            std::fprintf(f,"%s lanes=%u batches=%llu main=%llu w1=%llu w2=%llu w3=%llu overlap=%u\n",tag,workers+1,batches,claims[0].load(),claims[1].load(),claims[2].load(),claims[3].load(),peak.load());
            std::fclose(f);
        }
    }
    void execute(unsigned id){
        for(;;){
            const auto k=next.fetch_add(1,std::memory_order_relaxed);
            if(k>=count)break;
            claims[id].fetch_add(1,std::memory_order_relaxed);
            unsigned cur=inFlight.fetch_add(1)+1,old=peak.load();
            while(cur>old&&!peak.compare_exchange_weak(old,cur)){}
            try{tasks[k]();}
            catch(...){std::lock_guard<std::mutex> lock(errorMutex);if(!error)error=std::current_exception();}
            inFlight.fetch_sub(1);
        }
    }
    void worker(unsigned id){
        const int mask=0x20000<<id;
        const auto tid=sceKernelGetThreadId();
        int rc=sceKernelChangeThreadCpuAffinityMask(tid,mask);
        int actual=sceKernelGetThreadCpuAffinityMask(tid);
        // Core 3 is optional; never assume CapUnlocker is installed.
        const bool accepted=id<2 || (rc>=0 && actual==mask);
        {
            std::lock_guard<std::mutex> lock(m);
            if(auto f=std::fopen("ux0:data/YSFlightVita/native.log","a")){
                std::fprintf(f,"POOL_AFFINITY lane=%u request=%x rc=%d actual=%x accepted=%d\n",id+1,mask,rc,actual,(int)accepted);
                std::fclose(f);
            }
            if(accepted)++workers;
            ready=true;
        }
        done.notify_all();
        if(!accepted)return;
        std::unique_lock<std::mutex> lock(m);
        unsigned long long seen=0;
        for(;;){
            wake.wait(lock,[&]{return stopping||epoch!=seen;});
            if(stopping)return;
            seen=epoch;
            if(id>=wanted)continue;
            lock.unlock();
            execute(id+1);
            lock.lock();
            if(--remaining==0)done.notify_one();
        }
    }
    void run(long long n,const std::function<void()> *a){
        if(n<=0)return;
        if(n==1||workers==0||busy.test_and_set(std::memory_order_acquire)){
            for(long long i=0;i<n;++i)a[i]();
            return;
        }
        struct Release{std::atomic_flag &b;~Release(){b.clear(std::memory_order_release);}} release{busy};
        {
            std::lock_guard<std::mutex> lock(m);
            tasks=a;count=n;next.store(0);error=nullptr;
            wanted=(unsigned)std::min<long long>(workers,n-1);
            remaining=wanted;++epoch;
        }
        wake.notify_all();
        execute(0);
        {
            std::unique_lock<std::mutex> lock(m);
            done.wait(lock,[&]{return remaining==0;});
            tasks=nullptr;
        }
        ++batches;
        if(batches<=3||batches%120==0)log("POOL_BATCH");
        if(error)std::rethrow_exception(error);
    }
};
Pool &shared(){static Pool p;return p;}
}
YsThreadPool::YsThreadPool(int n):nTask(0),nTaskDone(0),taskArray(nullptr),nThread(n),threadArray(nullptr){}
YsThreadPool::~YsThreadPool(){}
void YsThreadPool::Run(long long n,const std::function<void()> a[]){shared().run(n,a);}
long long YsThreadPool::GetN() const{return shared().workers+1;}
long long YsThreadPool::size() const{return GetN();}

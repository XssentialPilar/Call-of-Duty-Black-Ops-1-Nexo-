#include "../src/hook_x86/transport.h"
#include <cstdio>
#include <thread>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <vector>
using namespace spatial24;
static std::atomic<unsigned> allocations{};
static thread_local bool inside=false;
void* operator new(size_t n) {
    if(inside)++allocations;
    if(auto p=std::malloc(n?n:1))return p;
    throw std::bad_alloc{};
}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete(void* p,size_t)noexcept{std::free(p);}
void* operator new[](size_t n){return ::operator new(n);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete[](void* p,size_t)noexcept{std::free(p);}
int main(int argc,char** argv){
    // Two independently mapped views, single producer and single consumer.
    // Sample the dispatch delay, not the unknown DAC or driver latency.
    const unsigned seconds=argc>1?unsigned(std::atoi(argv[1])):60;
    if(!seconds || seconds>180)return 1;
    const unsigned n=seconds*Rate/Quantum;
    auto handle=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Ring),nullptr);
    if(!handle)return 2;
    auto a=MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,sizeof(Ring));
    auto b=MapViewOfFile(handle,FILE_MAP_ALL_ACCESS,0,0,sizeof(Ring));
    if(!a||!b)return 3;
    Bridge producer;
    producer.ring=new(a)Ring;
    producer.ring->init();
    auto& r=*static_cast<Ring*>(b);
    auto v=std::make_unique<Captured[]>(128);
    for(unsigned i=0;i<128;++i){
        v[i].ready=true;v[i].m.channels=1;v[i].m.id=i+1;
        for(unsigned j=0;j<Quantum;++j)v[i].planes[0][j]=float(i+j)/512;
    }
    std::vector<double> delays(n);
    using Clock=std::chrono::steady_clock;
    std::vector<Clock::time_point> stamps(n);
    std::atomic<bool> go{},finished{};
    unsigned empty=0,corrupt=0,consumed=0;
    std::thread consumer([&]{
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
        r.online.store(1);go.store(true);
        while(consumed<n){
            auto p=r.read();
            if(!p){
                if(finished.load()&&!r.read())break;
                for(int j=0;j<32;++j)_mm_pause();
                continue;
            }
            const auto now=Clock::now();
            inside=true;
            if(p->serial!=consumed||p->count!=128||p->frames!=Quantum)++corrupt;
            for(unsigned i=0;i<128;++i){
                if(p->voice[i].id!=i+1||p->pcm[i][0][255]!=float(i+255)/512)++corrupt;
            }
            r.heartbeat.fetch_add(1);r.release();
            inside=false;
            const double lag=std::chrono::duration<double,std::milli>(now-stamps[consumed]).count();
            delays[consumed++]=lag;
            if(lag>=1000.*Quantum/Rate)++empty;
        }
    });
    while(!go.load())std::this_thread::yield();
    const auto start=Clock::now();
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
    for(unsigned i=0;i<n;++i){
        const auto due=start+std::chrono::nanoseconds(1000000000ull*Quantum*i/Rate);
        while(Clock::now()<due)_mm_pause();
        stamps[i]=Clock::now();
        inside=true;
        producer.submit(v.get(),128,Quantum,1.f);
        inside=false;
        if(r.overruns.load())break;
    }
    finished.store(true);consumer.join();
    std::sort(delays.begin(),delays.end());
    std::printf("IPC %us stereo-capable 128 mono voices at 48k, %u/%u packets. C++ new=%u overruns=%u missed-consumer-deadlines=%u corrupt=%u p50=%.4f p99=%.4f max=%.4f ms\n",
        seconds,consumed,n,allocations.load(),r.overruns.load(),empty,corrupt,delays[n/2],delays[99*n/100],delays.back());
    bool ok=consumed==n&&!corrupt&&!r.overruns.load()&&!allocations.load()&&delays.back()<6.&&!empty;
    UnmapViewOfFile(a);UnmapViewOfFile(b);CloseHandle(handle);return ok?0:4;
}
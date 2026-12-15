#pragma once
#include <atomic>
#include <cstdint>
namespace bo1flow {
using Tick=long long;
inline unsigned period(unsigned hz) {
    return hz>=24 && hz<=1000 ? (1000000u+hz-1)/hz : 16667u;
}
inline unsigned budget(unsigned us,unsigned divisor) {
    unsigned slice=us/divisor;
    return slice<250?250:slice>2000?2000:slice;
}
// Only a measured slow DISCARD can qualify for an extra geometry buffer.
// Predict from the last eight discards. Idle buffers expire independently.
struct Pressure {
    unsigned want=0,samples=0,history=0,peak=0,late=0;
    Tick lastLate=0,lastAttempt=0;
    void sample(unsigned us,unsigned frameUs,Tick now){
        const auto target=budget(frameUs,10);
        if(us>peak)peak=us;
        ++samples;
        history=((history<<1)|(us>target))&255;
        if(us<=target)return;
        ++late;
        lastLate=now;
        unsigned n=0;
        for(unsigned h=history;h;h>>=1)n+=h&1;
        want=n>=3?2:1;
    }
    int action(unsigned count,Tick now,Tick freq,bool low){
        if(low || now-lastLate>=3*freq){want=history=0;}
        if(count>want)return -1;
        if(count==want || now-lastLate>freq/2 || (lastAttempt && now-lastAttempt<freq/4))return 0;
        lastAttempt=now;
        return 1;
    }
};
// Request advice only. The render thread owns the measurements, and
// gameplay streaming reads one published integer per query.
struct Upload {
    unsigned estimate=0,over=0,peak=0;
    unsigned step(unsigned micros,unsigned frameUs){
        if(micros>peak)peak=micros;
        const unsigned cap=budget(frameUs,8);
        if(micros>cap)++over;
        estimate=micros>estimate?micros:(7*estimate+micros)/8;
        return estimate?cap/estimate+1:10;
    }
};
inline std::atomic<unsigned> frameUs{16667}, advice{10};
inline std::atomic<bool> active{false};
inline Upload upload;
inline std::atomic<unsigned> delayed{0},slowUploads{0},uploaded{0};
}

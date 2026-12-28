#pragma once
#include "../common/shared_memory_ipc.hpp"
#include "bo1_dynamics.h"

namespace spatial24 {
// Speaker playback in the daemon has no XAudio2 submix. Follow the bank's
// two native buses, including its exact EQ taps and authored bypass flags.
// Raw tracks, object streams and calibration signals remain pre-master.
struct NativeMix {
    struct Biquad {
        float x1,x2,y1,y2;
        void run(const float *c,float *frames,unsigned n) noexcept {
            for(unsigned i=0;i<n;++i){
                const float x=frames[i];
                const float y=c[1]*x1+c[0]*x+c[2]*x2-c[3]*y1-c[4]*y2;
                x2=x1;x1=x;y2=y1;
                frames[i]=y1=std::isfinite(y)?y:0.f;
            }
            if(std::abs(y1)<5.96e-12f)y1=0.f;
            if(std::abs(y2)<5.96e-12f)y2=0.f;
        }
    };
    struct Dynamics {
        float lookahead[960]{},yfilter{},gfilter{},g{};
        unsigned offset{};
        bool running{};
        void run(const NativeStage &p,const NexoMix::BusCurve &curve,float *a,unsigned n) noexcept {
            if(!(p.enabled>.0000152879f)){
                if(running)*this={};
                return;
            }
            running=true;
            if(p.pre!=1.f)for(unsigned i=0;i<n;++i)a[i]*=p.pre;
            curve.process(*this,a,n,nullptr);
            if(p.post!=1.f)for(unsigned i=0;i<n;++i)a[i]*=p.post;
        }
    };
    struct State { Biquad filter[4]; Dynamics effects,main; };
    State state[MaxPins]{};
    unsigned latency{};
    bool dirty{};
    void reset() noexcept {
        std::memset(state,0,sizeof(state));
        dirty=false;
        latency=0;
    }
    void process(const NativeProfile &p,unsigned channels,unsigned frames,
                 float (*planes)[Quantum],const float (*direct)[Quantum]) noexcept {
        const auto curve=[](const NativeStage &s){
            return NexoMix::BusCurve(float(Rate),s.knee,s.ratio,s.attack,s.release);
        };
        if(channels>MaxPins || frames>Quantum)return;
        dirty=true;
        auto first=curve(p.effects),last=curve(p.main);
        latency=480u*((p.effects.enabled>.0000152879f)+(p.main.enabled>.0000152879f));
        for(unsigned k=0;k<channels;++k){
            auto& s=state[k];
            float *a=planes[k];
            s.effects.run(p.effects,first,a,frames);
            for(unsigned i=0;i<frames;++i)a[i]=(a[i]+direct[k][i])*p.gain;
            for(unsigned i=0;i<4;++i){
                if(p.bands&(1u<<i))s.filter[i].run(p.band[i],a,frames);
                else s.filter[i]={};
            }
            s.main.run(p.main,last,a,frames);
        }
    }
};
}

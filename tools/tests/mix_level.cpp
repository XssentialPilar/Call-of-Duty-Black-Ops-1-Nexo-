#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <vector>
#include "bo1_dynamics.h"
#include "bo1_profiles.h"
#include "../../engine/overlay/src/spatial24/src/dsp/native_mix.h"

static void dynamics(){
    using NexoMix::BusCurve;
    struct State {
        float lookahead[960]{};
        unsigned offset{};
        float yfilter{},gfilter{},g{};
    };
    constexpr unsigned n=9600;
    const BusCurve unity(48000,.1f,1.f,0.f,.1f);
    const BusCurve comp(48000,.25f,2.f,0.f,.1f);
    assert(comp.attack==1.f && comp.release>0 && comp.release<1);
    assert(comp.target(0)==2.f && comp.target(.25f)==2.f);
    assert(std::fabs(comp.target(.5f)-std::sqrt(2.f))<.000001f);
    assert(comp.target(1)==1.f);
    assert(BusCurve(48000,.03f,100.f,0.f,.1f).target(0)==4.f);
    for(float t:{.03f,.25f,1.f})for(float r:{.1f,1.f,2.f,10.f,100.f}){
        BusCurve profile(48000,t,r,.01f,.1f);
        for(unsigned i=0;i<=2000;i++){
            const float x=float(i)/1000;
            const double required=(std::min)(4.,std::pow(double((std::max)(x,t)),1./r-1.));
            assert(std::fabs(profile.target(x)-required)<.00001);
        }
    }
    std::vector<float> tone(n);
    for(unsigned i=0;i<n;++i)tone[i]=float(std::sin(i*.1)*.6);
    auto one=tone,two=tone;
    State a,b;
    unity.process(a,tone.data(),n,nullptr);
    for(unsigned i=0;i<n;++i)assert(tone[i]==(i<480?0.f:one[i-480]));
    a={};
    comp.process(a,one.data(),n,nullptr);
    for(unsigned i=0;i<n;){
        const auto size=(std::min)(1u+(17*i)%489,n-i);
        comp.process(b,two.data()+i,size,nullptr);
        i+=size;
    }
    assert(one==two);
    // A zero-time attack must reduce gain on a loud signal, then release
    // once the quiet signal returns. No detector reset between buffers.
    std::fill_n(one.data(),n,1.f);
    comp.process(a,one.data(),n,nullptr);
    assert(std::fabs(one.back()-1.f)<.0001f);
    std::fill_n(one.data(),n,.1f);
    comp.process(a,one.data(),n,nullptr);
    assert(std::fabs(one.back()-.2f)<.0001f);
}

static void profiles(){
    constexpr const char *expected[]={"tv_quiet","tv_loud","surround_quiet","surround_loud","headphone_quiet","headphone_loud"};
    for(int i=0;i<6;i++)assert(!std::strcmp(expected[i],NexoMix::preset(i/2,i%2)));
    assert(!std::strcmp("tv_quiet",NexoMix::preset(-1,999)));
    using namespace spatial24;
    auto stage=std::make_unique<NativeMix>();
    static float fx[MaxPins][Quantum]{},voice[MaxPins][Quantum]{};
    NativeProfile profile{};
    for(unsigned channels:{1u,2u,6u,8u,16u,24u,64u,128u}){
        for(unsigned c=0;c<channels;c++)for(unsigned n=0;n<Quantum;n++){
            fx[c][n]=float(c+n)/256.f;
            voice[c][n]=-.0625f;
        }
        stage->process(profile,channels,Quantum,fx,voice);
        assert(stage->latency==0);
        for(unsigned c=0;c<channels;c++)for(unsigned n=0;n<Quantum;n++)
            assert(fx[c][n]==float(c+n)/256.f-.0625f); // preserves >1.0 float samples, no clipping
    }
    profile.gain=.5f;
    profile.effects={1.f,1.f,.25f,.1f,1.f,0.f,.1f};
    profile.main={1.f,1.f,.5f,.1f,1.f,0.f,.1f};
    for(unsigned b=0;b<5;b++){
        std::fill_n(fx[0],Quantum,.5f);std::fill_n(voice[0],Quantum,.25f);
        stage->process(profile,1,Quantum,fx,voice);
        assert(stage->latency==960);
        for(unsigned n=0;n<Quantum;n++){
            const unsigned sample=b*Quantum+n;
            const float expectedLevel=((sample>=480?.25f:0.f)+(sample>=960?.125f:0.f))*.25f;
            assert(fx[0][n]==expectedLevel);
        }
    }
    // Change profile while a delayed block is pending. Old audio must not
    // leak into the next unauthored block or reappear on reactivation.
    profile={};profile.bands=1;profile.band[0][0]=.75f;
    stage->process(profile,1,Quantum,fx,voice);
    assert(fx[0][0]==(.09375f+.25f)*.75f && !stage->latency);
    stage->reset();
    profile.bands=0;profile.effects={1.f,1.f,1.f,.1f,1.f,0.f,.1f};
    for(unsigned b=0;b<5;b++){
        std::fill_n(fx[0],Quantum,0.f);std::fill_n(voice[0],Quantum,0.f);
        stage->process(profile,1,Quantum,fx,voice);
        for(float x:fx[0])assert(x==0.f);
    }
}

int main(){
    dynamics();
    profiles();
    std::puts("PASS native bank 6 profiles, bus isolation, 1-128 channels, bypass, reset");
}

#pragma once
#include "field.h"
#include <vector>
#undef small
namespace spatial24 {
struct LR4 {
    struct State{double z1{},z2{};};
    State s[4]{};
    double b0{},a1{},a2{},hp{};
    void set(float fc) noexcept {
        const double w=std::tan(3.141592653589793*fc/48000.);
        hp=1./(1.+1.414213562373095*w+w*w);
        b0=w*w*hp;a1=2.*(w*w-1.)*hp;
        a2=(1.-1.414213562373095*w+w*w)*hp;
        for(auto& z:s)z={};
    }
    double process(double x,bool high) noexcept {
        const double b=high?hp:b0;
        for(int j=0;j<2;++j){
            auto &z=s[(high?2:0)+j];
            const double y=b*x+z.z1;
            z.z1=(high?-2.:2.)*b*x-a1*y+z.z2;
            z.z2=b*x-a2*y;
            x=y;
        }
        return x;
    }
};
struct Bass {
    LR4 lr[MaxPins]{};
    float weights[MaxPins][8]{},trim[MaxPins]{},fraction[MaxPins]{};
    unsigned length[MaxPins]{},cursor=0,n=0,num=0,idx[8]{},span=0;
    bool small[MaxPins]{};
    std::vector<float> store;
    float subGain=1.f;
    void prepare(const Field& f,const Settings& settings){
        n=f.d.count;num=f.subs;cursor=0;span=0;subGain=settings.lfeGain;
        for(unsigned s=0;s<num;++s)idx[s]=f.sub[s];
        for(unsigned i=0;i<n;++i){
            const auto& sp=f.d.speakers[i];
            small[i]=num && !sp.lfe && sp.small;
            lr[i].set(settings.crossover);
            f.submap(sp.az,weights[i]);
            trim[i]=std::pow(10.f,sp.trim_db*.05f)*(sp.invert?-1.f:1.f);
            float d=std::clamp(sp.delay_ms,0.f,200.f)*48.f;
            length[i]=unsigned(d);fraction[i]=d-length[i];span=(std::max)(span,unsigned(std::ceil(d)));
        }
        if(span)span+=2;
        store.assign(span*n,0.f);
    }
    void tick(float *x) noexcept {
        float subs[8]{};
        for(unsigned i=0;i<n;++i)if(small[i]){
            const float lo=float(lr[i].process(x[i],false));
            x[i]=float(lr[i].process(x[i],true));
            for(unsigned s=0;s<num;++s)subs[s]+=weights[i][s]*lo;
        }
        for(unsigned s=0;s<num;++s)x[idx[s]]=x[idx[s]]*subGain+subs[s];
        for(unsigned i=0;i<n;++i){
            float a=x[i]*trim[i];
            if(span){
                float* line=store.data()+i*span;
                line[cursor]=a;
                const unsigned k=(cursor+span-length[i])%span;
                a=line[k]+(line[k?k-1:span-1]-line[k])*fraction[i];
            }
            x[i]=a;
        }
        if(span && ++cursor==span)cursor=0;
    }
};
}

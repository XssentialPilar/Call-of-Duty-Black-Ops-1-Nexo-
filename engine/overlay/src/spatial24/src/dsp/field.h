#pragma once
#include "../common/settings.h"
#include "panner.h"
#include <cstdio>
#include <array>
#include <immintrin.h>
namespace spatial24 {
inline constexpr float rad=.01745329251994f;
inline void norm(float *a,unsigned n,float target=1.f) noexcept {
    float e=0;
    for(unsigned i=0;i<n;++i)e+=a[i]*a[i];
    if(e>1e-16f){
        const float g=target/std::sqrt(e);
        for(unsigned i=0;i<n;++i)a[i]*=g;
    }
}
struct Field {
    Layout d{};
    Panner p;
    Algo algo{};
    bool centerUI{},monoSubs{};
    float elevation{},rolloff{};
    float front[3][MaxPins]{};
    unsigned sub[8]{},subs{};
    bool init(const Layout &layout,const Settings& cfg){
        if(!layout.count||layout.count>MaxPins)return false;
        d=layout;subs=0;
        for(unsigned j=0;j<d.count;++j)if(d.speakers[j].lfe){
            if(subs==8)return false;
            sub[subs++]=j;
        }
        algo=cfg.algo;elevation=cfg.elevation;rolloff=cfg.rolloff;
        monoSubs=cfg.monoSubs;centerUI=cfg.centerUI;
        if(!p.prepare(d,cfg.order))return false;
        const char* labels[]={"FL","FR","FC"};
        for(unsigned k=0;k<3;++k){
            p.gains(k==0?-30.f:k==1?30.f:0,0,false,front[k]);
            if(!d.order)for(unsigned j=0;j<d.count;++j)
                if(!strcmp(labels[k],d.speakers[j].label)){
                    std::fill_n(front[k],MaxPins,0.f);front[k][j]=1.f;break;
                }
        }
        return true;
    }
    void submap(float az,float* out)const noexcept {
        for(unsigned k=0;k<subs;++k){
            const auto a=(az-d.speakers[sub[k]].az)*rad;
            out[k]=monoSubs||subs==1?1.f:.01f+.99f*std::pow(.5f+.5f*std::cos(a),subs<3?1.f:2.f);
        }
        norm(out,subs);
    }
    void map(const Meta& m,unsigned input,float *out)const noexcept {
        std::fill_n(out,MaxPins,0.f);
        const unsigned n=d.count;
        const float az=-m.aed.az,el=std::clamp(m.aed.el*elevation,-90.f,90.f);
        if(m.bus==WORLD_3D){
            if(algo==Algo::DBAP && !d.order){
                const float r=m.aed.metres>0?m.aed.metres:2.f;
                for(unsigned i=0;i<n;++i){
                    auto& s=d.speakers[i];if(s.lfe)continue;
                    const float dot=std::cos(el*rad)*std::cos(s.el*rad)*std::cos((az-s.az)*rad)+std::sin(el*rad)*std::sin(s.el*rad);
                    const float r2=s.radius_m;
                    out[i]=std::pow((std::max)(.01f,r*r+r2*r2-2.f*r*r2*dot+.01f),-rolloff/12.0412f);
                }
                norm(out,n);
            }else{
                p.gains(az,el,algo==Algo::AllRAD,out);
                if(!d.order && !m.fallback && algo==Algo::VBAP){
                    const float width=std::clamp(16.f/(1.f+m.aed.metres)+65.f*m.spread,0.f,85.f);
                    if(width>.8f){
                        float side[MaxPins]{};
                        for(float offset:{-width,width}){
                            p.gains(az+offset,el,false,side);
                            for(unsigned i=0;i<n;++i)out[i]+=.5f*side[i];
                        }
                        norm(out,n);
                    }
                }
            }
            const float k=m.gain[input]*(m.channels==2?.70710678f:1.f);
            for(unsigned j=0;j<n;++j)out[j]*=k;
        }else if(m.bus!=LFE_DIRECT){
            const bool centre=m.channels==1&&(m.bus==DIALOGUE_CENTER || (m.bus==UI_2D&&centerUI));
            for(unsigned j=0;j<n;++j)
                out[j]=centre?m.gain[input]*front[2][j]:
                    (m.front[input]*front[0][j]+m.front[2+input]*front[1][j])*(d.count==1?.5f:1.f);
        }
        float a[8]{};
        submap(az,a);
        for(unsigned k=0;k<subs;++k)out[sub[k]]=a[k]*m.lfe[input];
    }
};
// 6 ms linear ramp. A source identity change resets previous coefficients.
struct Smooth {
    float now=0,target=0,step=0;
    unsigned left=0;
    void aim(float v) noexcept {
        if(target!=v){target=v;left=288;step=(v-now)*(1.f/288.f);}
    }
    void add(const float* src,float* dst,unsigned n) noexcept {
        if(!left && !now)return;
        unsigned i=0;
        for(;i<n&&left;++i){
            now+=step;if(!--left)now=target;
            dst[i]+=now*src[i];
        }
        const auto g=_mm_set1_ps(now);
        for(;i+4<=n;i+=4)
            _mm_storeu_ps(dst+i,_mm_add_ps(_mm_loadu_ps(dst+i),_mm_mul_ps(_mm_loadu_ps(src+i),g)));
        for(;i<n;++i)dst[i]+=now*src[i];
    }
};
}

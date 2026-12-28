#pragma once
#include "../common/shared_memory_ipc.hpp"
#include "../layouts/layouts.h"
#include <emmintrin.h>
#include <memory>
#include <new>

namespace spatial24 {

// 2.5D WFS. Position and level come from the same AED snapshot as the
// other renderers. Distances are metres, azimuth positive to the left.
// The input is mono, already distance-attenuated by the engine.
struct Wfs {
private:
    static constexpr unsigned History=8192,Mask=History-1,Phases=1024,Ramp=288;
    static constexpr float Propagation=float(Rate)/343.f,Rad=.01745329252f;
    static_assert(Rate==48000 && Capacity==MaxPins);
    struct Vec {float x,y,z;};
    static Vec unit(float az,float el) noexcept {
        const float r=std::cos(el*Rad);
        return {r*std::cos(az*Rad),r*std::sin(az*Rad),std::sin(el*Rad)};
    }
    static Vec mul(Vec v,float a) noexcept {return {a*v.x,a*v.y,a*v.z};}
    static float dot(Vec v,Vec w) noexcept {return v.x*w.x+v.y*w.y+v.z*w.z;}
    struct SpeakerData { Vec position,normal;float radius;unsigned pin; };
    struct Tap {
        float gain,delay,targetGain,targetDelay,dGain,dDelay;
        unsigned remaining;
        void aim(float g,float d,bool fresh) noexcept {
            if(fresh || (gain==0.f && targetGain==0.f))delay=d;
            if(g==targetGain && d==targetDelay)return;
            targetGain=g;targetDelay=d;remaining=Ramp;
            dGain=(g-gain)/float(Ramp);
            dDelay=(d-delay)/float(Ramp);
        }
    };
    struct Voice {
        float samples[History+8],memory[5];
        Tap tap[Capacity];
        std::uint32_t id,pos;
        bool valid;
    };
    struct Filter {float pole,zero,scale;};
    struct Kernel {float a,b,c,d;};
    struct State {
        unsigned count;
        float outer;
        SpeakerData speakers[Capacity];
        Filter filter[5];
        Kernel lagrange[Phases+1];
        Voice voice[MaxVoices];
    };
    std::unique_ptr<State> state;

    // Band-limited half derivative, +3 dB/octave in the passband. Interleave
    // first-order zero/pole pairs in log frequency, bounded at Nyquist.
    static void tables(State &s) noexcept {
        for(unsigned i=0;i<5;++i){
            auto warp=[i](double offset){
                const double hz=25.*std::pow(640.,(double(i)+offset)/5.);
                const double k=std::tan(3.141592653589793*hz/Rate);
                return float((1.-k)/(1.+k));
            };
            const float z=warp(.25),p=warp(.75);
            s.filter[i]={p,z,(1.f+p)/(1.f+z)};
        }
        for(unsigned i=0;i<=Phases;++i){
            const float x=float(i)/float(Phases);
            s.lagrange[i]={-x*(x-1)*(x-2)/6,(x+1)*(x-1)*(x-2)/2,
                           -(x+1)*x*(x-2)/2,(x+1)*x*(x-1)/6};
        }
    }
    static float sample(const State &s,const Voice &v,unsigned pos,float delay) noexcept {
        const unsigned d=unsigned(delay);
        const unsigned phase=unsigned((delay-float(d))*Phases+.5f);
        const Kernel &k=s.lagrange[phase];
        const unsigned p=pos-d;
        return k.a*v.samples[(p+1)&Mask]+k.b*v.samples[p&Mask]+
               k.c*v.samples[(p-1)&Mask]+k.d*v.samples[(p-2)&Mask];
    }
    // Four-point Lagrange over four consecutive frames. Eight mirrored
    // samples after the ring let each unaligned read cross the end safely.
    static void render(const State &s,const Voice &v,Tap &t,float *out,unsigned frames) noexcept {
        unsigned i=0;
        const unsigned moving=(std::min)(frames,t.remaining);
        const auto offsets=_mm_set_ps(4.f,3.f,2.f,1.f);
        const auto gainSteps=_mm_mul_ps(offsets,_mm_set1_ps(t.dGain));
        const auto delaySteps=_mm_mul_ps(offsets,_mm_set1_ps(t.dDelay));
        while(i<moving){
            const float first=t.delay+t.dDelay,last=t.delay+4.f*t.dDelay;
            if(i+4<=moving && unsigned(first)==unsigned(last)){
                const unsigned d=unsigned(first);
                const float* p=v.samples+((v.pos+i-d-2)&Mask);
                const auto a=_mm_loadu_ps(p+3),b=_mm_loadu_ps(p+2);
                const auto c=_mm_loadu_ps(p+1),e=_mm_loadu_ps(p);
                const auto f=_mm_add_ps(_mm_set1_ps(t.delay-float(d)),delaySteps);
                const auto m=_mm_sub_ps(c,b);
                const auto h=_mm_mul_ps(_mm_sub_ps(_mm_sub_ps(a,b),_mm_sub_ps(b,c)),_mm_set1_ps(.5f));
                const auto k=_mm_mul_ps(_mm_add_ps(_mm_sub_ps(e,a),_mm_mul_ps(_mm_set1_ps(-3.f),m)),
                                        _mm_set1_ps(1.f/6.f));
                const auto j=_mm_sub_ps(_mm_sub_ps(m,h),k);
                const auto gain=_mm_add_ps(_mm_set1_ps(t.gain),gainSteps);
                auto y=_mm_add_ps(_mm_mul_ps(f,k),h);
                y=_mm_add_ps(_mm_mul_ps(f,y),j);
                y=_mm_add_ps(_mm_mul_ps(f,y),b);
                _mm_storeu_ps(out+i,_mm_add_ps(_mm_loadu_ps(out+i),_mm_mul_ps(y,gain)));
                t.delay=last;t.gain+=4.f*t.dGain;i+=4;
            }else{
                t.gain+=t.dGain;t.delay=first;
                out[i]+=t.gain*sample(s,v,v.pos+i,t.delay);++i;
            }
        }
        t.remaining-=moving;
        if(!t.remaining){t.gain=t.targetGain;t.delay=t.targetDelay;}
        if(i==frames || t.gain==0.f)return;
        const unsigned d=unsigned(t.delay);
        const Kernel& k=s.lagrange[unsigned((t.delay-float(d))*Phases+.5f)];
        const auto a=_mm_set1_ps(t.gain*k.a),b=_mm_set1_ps(t.gain*k.b);
        const auto c=_mm_set1_ps(t.gain*k.c),e=_mm_set1_ps(t.gain*k.d);
        for(;i+4<=frames;i+=4){
            const float* p=v.samples+((v.pos+i-d-2)&Mask);
            const auto x=_mm_add_ps(_mm_mul_ps(a,_mm_loadu_ps(p+3)),_mm_mul_ps(b,_mm_loadu_ps(p+2)));
            const auto y=_mm_add_ps(_mm_mul_ps(c,_mm_loadu_ps(p+1)),_mm_mul_ps(e,_mm_loadu_ps(p)));
            _mm_storeu_ps(out+i,_mm_add_ps(_mm_loadu_ps(out+i),_mm_add_ps(x,y)));
        }
        for(;i<frames;++i)out[i]+=t.gain*sample(s,v,v.pos+i,t.delay);
    }
    static void aim(const State &s,Voice &v,const AED &aed,bool fresh) noexcept {
        const Vec dir=unit(aed.az,std::clamp(aed.el,-90.f,90.f));
        // Exterior sources use the point-source driving function with
        // listener-centred reference (SFS 9.10). Inside the aperture place
        // a virtual source just outside it, avoiding a singular focal point.
        const bool plane=aed.metres<=0.f || aed.metres>=1000.f;
        const float radius=(std::max)(aed.metres,s.outer*1.12f);
        const Vec source=mul(dir,radius);
        float delay[Capacity],gain[Capacity],sum=0.f,first=1.e20f;
        for(unsigned j=0;j<s.count;++j){
            const auto &sp=s.speakers[j];
            const Vec r={source.x-sp.position.x,source.y-sp.position.y,source.z-sp.position.z};
            const float ds=plane?1.f:std::sqrt(dot(r,r));
            const float d=plane?-dot(dir,sp.position):ds;
            delay[j]=d;if(d<first)first=d;
            const float cosine=(std::max)(0.f,dot(plane?dir:r,sp.normal)/ds);
            const float x=(std::min)(1.f,cosine*4.f);
            const float taper=x*x*(3.f-2.f*x);
            const float g=taper*cosine*std::sqrt(plane?sp.radius:sp.radius/(ds*(sp.radius+ds)));
            gain[j]=g;sum+=g*g;
        }
        // A horizontal perimeter has no directional solution at the poles.
        if(sum<1.e-15f){std::fill_n(gain,s.count,1.f);sum=float(s.count);}
        const float scale=1.f/std::sqrt(sum);
        for(unsigned j=0;j<s.count;++j)
            v.tap[j].aim(gain[j]*scale,2.f+(delay[j]-first)*Propagation,fresh);
    }

public:
    bool prepare(const Layout& d) noexcept {
        state.reset();
        if(!d.count || d.count>Capacity || d.order)return false;
        auto next=std::unique_ptr<State>(new(std::nothrow) State);
        if(!next)return false;
        State &s=*next;
        std::memset(&s,0,sizeof(s));
        for(unsigned i=0;i<d.count;++i){
            const auto &sp=d.speakers[i];
            if(sp.lfe)continue;
            // Bound the worst relative delay plus one full input block.
            if(!(sp.radius_m>=.1f && sp.radius_m<=27.f) || !std::isfinite(sp.az)
                || !(sp.el>=-90.f && sp.el<=90.f))return false;
            const Vec direction=unit(-sp.az,sp.el);
            Vec normal=direction;
            if(!std::strncmp(sp.label,"WFS",3)){
                if(std::fabs(direction.x)>std::fabs(direction.y))
                    normal={std::copysign(1.f,direction.x),0,0};
                else normal={0,std::copysign(1.f,direction.y),0};
            }
            s.speakers[s.count++]={mul(direction,sp.radius_m),normal,sp.radius_m,i};
            s.outer=(std::max)(s.outer,sp.radius_m);
        }
        if(s.count<2)return false;
        tables(s);
        state=std::move(next);
        return true;
    }
    void add(unsigned index,const Meta& m,const float* mono,float* planes,
             unsigned stride,unsigned frames) noexcept {
        if(!state || index>=MaxVoices || !mono || !planes || !frames || frames>512 ||
           stride<frames || !std::isfinite(m.aed.az) || !std::isfinite(m.aed.el) ||
           !std::isfinite(m.aed.metres))return;
        State &s=*state;
        Voice &v=s.voice[index];
        const bool fresh=!v.valid || v.id!=m.id;
        if(fresh){
            std::memset(&v,0,sizeof(v));v.id=m.id;v.valid=true;
        }
        aim(s,v,m.aed,fresh);
        for(unsigned i=0;i<frames;++i){
            float x=std::isfinite(mono[i])?mono[i]:0.f;
            for(unsigned k=0;k<5;++k){
                const auto f=s.filter[k];
                const float t=f.scale*x;
                x=t+v.memory[k];
                const float mem=x*f.pole-t*f.zero;
                v.memory[k]=std::fabs(mem)<1.e-25f?0.f:mem;
            }
            v.samples[(v.pos+i)&Mask]=x;
        }
        std::memcpy(v.samples+History,v.samples,8*sizeof(float));
        for(unsigned j=0;j<s.count;++j){
            Tap &t=v.tap[j];
            if(t.gain==0.f && t.targetGain==0.f)continue;
            render(s,v,t,planes+s.speakers[j].pin*stride,frames);
        }
        v.pos=(v.pos+frames)&Mask;
    }
};

} // namespace spatial24

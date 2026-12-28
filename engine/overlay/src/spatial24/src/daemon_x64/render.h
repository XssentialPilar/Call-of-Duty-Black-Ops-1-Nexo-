#pragma once
#include "../dsp/bass_management.h"
#include "../dsp/wfs.h"
#include "../dsp/native_mix.h"
#include <memory>
namespace spatial24 {
struct Calibrator {
    unsigned which=0,t=0,seed=151,sweep=Rate*8;
    float z[3]{};
    float noise() noexcept {
        seed=1664525u*seed+1013904223u;
        const float x=(int(seed>>8)-8388608)/8388608.f;
        z[0]=.99765f*z[0]+.099046f*x;
        z[1]=.963f*z[1]+.2965164f*x;
        z[2]=.57f*z[2]+1.0526913f*x;
        return .008f*(z[0]+z[1]+z[2]+.1848f*x);
    }
    void generate(const Field& f,unsigned mode,float* planes,unsigned n) noexcept {
        if(which!=mode){which=mode;t=0;}
        const unsigned c=f.d.count;
        const float tau=6.28318530718f;
        if(mode==2){
            float a[MaxPins]{},b[MaxPins]{};
            auto at=[&](unsigned s,float* out){
                const float u=(s%sweep)/float(sweep);
                f.p.gains(1440.f*u-180.f,120.f*u-30.f,f.algo==Algo::AllRAD,out);
            };
            at(t,a);at(t+n,b);
            for(unsigned i=0;i<n;++i,++t){
                const float r=float(i)/n;
                const float fade=(std::min)(1.f,float((std::min)(t%sweep,sweep-t%sweep))/1200.f);
                const float v=fade*(.034f*std::sin(tau*440.f*((t%Rate)/48000.f))+.35f*noise());
                for(unsigned j=0;j<c;++j)planes[j*Quantum+i]=v*(a[j]+(b[j]-a[j])*r);
            }
        }else for(unsigned i=0;i<n;++i,++t){
            const unsigned p=t%Rate;
            const float fade=(std::min)(1.f,float((std::min)(p,Rate-p))/900.f);
            const unsigned k=t/Rate;
            if(mode==1){
                const auto ch=k%c;
                planes[Quantum*ch+i]=fade*(f.d.speakers[ch].lfe?.025f*std::sin(tau*50*p/Rate):noise());
            }else if(mode==3 && f.subs){
                const float x=.02f*fade*std::sin(tau*80*p/Rate);
                unsigned j=(k/3)%f.subs;
                if(k%3!=0)planes[i]=x;
                planes[Quantum*f.sub[j]+i]=k%3==2?-x:x;
            }
        }
    }
};
struct SpecialStereo {
    unsigned type=0,pos=0;
    float cross[2]{},delay[2][17]{};
    void tick(float *s) noexcept {
        if(!type)return;
        const float l=s[0],r=s[1];
        if(type==1){
            // Opposite-ear low-pass component, 700 Hz / -4.5 dB.
            for(unsigned i=0;i<2;++i)cross[i]+=.087557f*(s[i]-cross[i]);
            s[0]=.75f*l+.25f*cross[1];s[1]=.75f*r+.25f*cross[0];
        }else if(type==2){
            // First-order crosstalk cancellation for a symmetric stereo pair.
            s[0]=l-.3f*delay[1][pos];s[1]=r-.3f*delay[0][pos];
            delay[0][pos]=l;delay[1][pos]=r;pos=(pos+1)%17;
        }
    }
};
struct Render {
    struct VoiceState {
        unsigned id{},tail{};bool active=false,seen=false;
        Smooth gain[2][MaxPins]{};
        Meta m{};
    };
    VoiceState states[MaxVoices]{};
    Field field;
    Bass bass;
    Wfs wfs;
    Calibrator cal;
    SpecialStereo stereo;
    unsigned pin[MaxPins]{};
    alignas(64) float planes[MaxPins][Quantum]{};
    unsigned n{};
    bool matrix{},listening{};
    NativeMix mix;
    alignas(64) float direct[MaxPins][Quantum]{};
    bool prepare(const Layout& layout,const Settings& cfg,const unsigned* map){
        n=layout.count;
        if(!n||n>MaxPins)return false;
        std::copy_n(map,n,pin);
        if(!field.init(layout,cfg))return false;
        if(cfg.algo==Algo::WFS && !wfs.prepare(layout))return false;
        bass.prepare(field,cfg);
        if(cfg.layoutName==L"2.0_Crossfeed_BS2B")stereo.type=1;
        if(cfg.layoutName==L"2.0_Transaural_XTC")stereo.type=2;
        matrix=cfg.layoutName==L"2.0_Matrix_PLIIx";
        return true;
    }
    unsigned assign(unsigned id) noexcept {
        unsigned selected=MaxVoices;
        for(unsigned i=0;i<MaxVoices;++i){
            auto& v=states[i];
            if(v.active && v.id==id && !v.seen)return i;
            if(!v.active && selected==MaxVoices)selected=i;
        }
        if(selected==MaxVoices)
            for(unsigned i=0;i<MaxVoices;++i)if(!states[i].seen){selected=i;break;}
        if(selected!=MaxVoices){
            auto& v=states[selected];v={};v.active=true;v.id=id;
        }
        return selected;
    }
    void process(const Packet& b,float* out,unsigned calibration) noexcept {
        const unsigned frames=b.frames;
        for(unsigned c=0;c<n;++c)std::fill_n(planes[c],frames,0.f);
        const bool useBank=listening && !calibration;
        if(useBank)for(unsigned j=0;j<n;++j)std::fill_n(direct[j],frames,0.f);
        if(calibration)cal.generate(field,calibration,&planes[0][0],frames);
        else{
            cal.which=0;
            for(unsigned i=0;i<b.count;++i){
                const auto& m=b.voice[i];const auto slot=assign(m.id);
                if(slot==MaxVoices)continue;
                auto &v=states[slot];v.seen=true;v.m=m;
                auto *bus=useBank && b.direct[i]?direct:planes;
                if(field.algo==Algo::WFS&&m.bus==WORLD_3D){
                    alignas(32) float mono[Quantum]{};
                    for(unsigned k=0;k<m.channels;++k){
                        const float g=m.gain[k]*(m.channels==2?.70710678f:1.f);
                        for(unsigned f=0;f<frames;++f)mono[f]+=b.pcm[i][k][f]*g;
                    }
                    wfs.add(slot,m,mono,&bus[0][0],Quantum,frames);
                    v.tail=8192;continue;
                }
                for(unsigned k=0;k<m.channels;++k){
                    float target[MaxPins]{};
                    field.map(m,k,target);
                    if(matrix && m.bus==WORLD_3D){
                        // Lt/Rt-compatible difference signal for rear sources.
                        float rear=(std::max)(0.f,-std::cos(m.aed.az*rad));
                        target[0]=target[0]*(1.f-rear)+.70710678f*rear*m.gain[k];
                        target[1]=target[1]*(1.f-rear)-.70710678f*rear*m.gain[k];
                    }
                    for(unsigned j=0;j<n;++j){
                        auto &r=v.gain[k][j];r.aim(target[j]);
                        r.add(b.pcm[i][k],bus[j],frames);
                    }
                }
            }
        }
        for(unsigned i=0;i<MaxVoices;++i){
            auto& v=states[i];
            if(v.active&&!v.seen){
                if(v.tail&&!calibration){
                    float zero[Quantum]{};
                    wfs.add(i,v.m,zero,&planes[0][0],Quantum,frames);
                    v.tail-=((std::min)(v.tail,frames));
                }else v.active=false;
            }
            v.seen=false;
        }
        if(useBank)mix.process(b.profile,n,frames,planes,direct);
        else if(mix.dirty)mix.reset();
        float row[MaxPins];
        for(unsigned i=0;i<frames;++i){
            for(unsigned j=0;j<n;++j)row[j]=planes[j][i];
            if(calibration!=1)bass.tick(row);
            if(n==2)stereo.tick(row);
            for(unsigned j=0;j<n;++j)out[i*n+pin[j]]=row[j];
        }
    }
};
}

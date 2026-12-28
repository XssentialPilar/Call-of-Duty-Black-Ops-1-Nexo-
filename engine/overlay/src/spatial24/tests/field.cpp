#include "../src/daemon_x64/render.h"
#include "../src/backends/recorder.h"
#include <complex>
#include <cstdio>
#include <cstdlib>
using namespace spatial24;
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"FAIL line %d\n",__LINE__);return 1;} } while(0)
int wmain(int argc,wchar_t** argv){
    double worst=0.;
    for(float cut:{60.f,80.f,120.f})for(double freq:{20.,40.,60.,80.,100.,160.,320.,500.,1900.,10000.,21000.}){
        LR4 f{};f.set(cut);
        std::complex<double> response{};
        for(unsigned s=0;s<12000;++s)
            response+=(f.process(s==0,false)+f.process(s==0,true))*std::polar(1.,-6.283185307179586*freq*s/Rate);
        worst=std::max(worst,std::abs(20*std::log10(std::abs(response))));
    }
    CHECK(worst<.1);
    std::printf("LR4 60/80/120 Hz max magnitude error %.9f dB\n",worst);
    for(auto key:{"22.2_ITU_SystemH","15.1.8","16.2.6","Dolby_Atmos_Cinema_64ch","WFS_Perimeter_128ch"}){
        Settings cfg;Layout d{};unsigned pins[MaxPins]{};
        CHECK(preset(key,d)&&cfg.finalize(d,pins));
        auto r=std::make_unique<Render>();
        for(unsigned j=0;j<d.count;++j)pins[j]=d.count-1-j;
        CHECK(r->prepare(d,cfg,pins));
        auto b=std::make_unique<Packet>();b->frames=128;
        float row[128*MaxPins]{};
        for(unsigned j=0;j<d.count;++j){
            r->cal.which=1;r->cal.t=j*Rate+1500;
            r->process(*b,row,1);
            for(unsigned k=0;k<d.count;++k){
                float peak=0;
                for(unsigned t=0;t<128;++t)peak=std::max(peak,std::fabs(row[t*d.count+k]));
                CHECK((k==pins[j])==(peak>0));
            }
        }
        std::printf("Verified every physical output after remap %s\n",key);
    }
    auto q=std::make_unique<Packet>();q->frames=256;q->count=1;
    q->voice[0].channels=1;q->voice[0].gain[0]=1.f;q->voice[0].aed={90,40,3};
    q->voice[0].bus=WORLD_3D;q->voice[0].id=17;
    std::fill_n(q->pcm[0][0],256,.2f);
    for(auto method:{Algo::DBAP,Algo::AllRAD,Algo::VBAP}){
        auto r=std::make_unique<Render>();
        Settings s;Layout d{};unsigned pins[MaxPins]{};
        s.algo=method;s.order=7;
        CHECK(preset("7.1.4",d)&&s.finalize(d,pins)&&r->prepare(d,s,pins));
        float out[256*12]{};r->process(*q,out,0);
        float peak=0;
        for(float v:out){CHECK(std::isfinite(v));peak=std::max(peak,std::abs(v));}
        CHECK(peak>.005f);
    }
    if(argc==1)return 0;
    const char* name=argc>2?"22.2_ITU_SystemH":"Dolby_Atmos_Cinema_64ch";
    Settings s;Layout d{};unsigned pins[MaxPins]{};
    s.algo=Algo::AllRAD;s.order=7;
    CHECK(preset(name,d)&&s.finalize(d,pins));
    auto r=std::make_unique<Render>();CHECK(r->prepare(d,s,pins));
    Recorder rec;CHECK(rec.start(argv[1],d.count,Rate));
    float out[Quantum*64]{};unsigned total=Rate*8+Quantum;
    for(unsigned j=0;j<total;j+=Quantum){
        q->frames=std::min(Quantum,total-j);q->count=0;
        r->process(*q,out,j<Rate*8?2:0);
        while(!rec.push(out,q->frames)){CHECK(rec.good());Sleep(1);}
    }
    rec.stop();CHECK(rec.good()&&rec.framesWritten()==total);
    std::printf("RF64 %u ch, 48000/32f, %u frames\n",d.count,total);
}

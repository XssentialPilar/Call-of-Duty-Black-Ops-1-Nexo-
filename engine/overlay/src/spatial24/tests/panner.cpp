#include "../src/dsp/panner.h"
#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace spatial24;
namespace {
const char *active="";
unsigned calls=0;
float worstEnergy=0.f;
double worstOrthogonality=0.;

void check(bool good,const char *message,int az=0,int el=0) {
    if(good)return;
    std::fprintf(stderr,"%s: %s at %d,%d\n",active,message,az,el);
    std::exit(1);
}
double energy(const float *p,unsigned n){
    double e=0.;
    for(unsigned i=0;i<n;++i)e+=double(p[i])*p[i];
    return e;
}

void catalog(){
    static constexpr unsigned counts[]={
         1,2,2,3,3,4,4,4,5,5,6,7,7,8,8,10,10,10,11,12,12,12,12,
         14,14,14,14,16,16,16,18,18,18,20,20,20,22,22,24,24,24,24,24,4,9,16,
         2,2,2,5,5,6,8,6,7,8,9,11,6,6,8,17,12,12,11,12,13,14,16,24,
         26,26,28,28,30,32,32,35,38,32,24,32,43,48,64,64,128,25,36,49,64,
         8,13,20,24,33,44,
         3,5,7,9,11,13,15,17,19,21,23,25,27,29,31,33,35,37,39,41,43,45,47,49,51,53,55,57,59,61,63
    };
    static_assert(sizeof(counts)/sizeof(counts[0])==presetCount);
    static_assert(sizeof(Panner)<=32);
    Panner p;
    Layout layout{};
    float current[Capacity],start[Capacity];
    for(unsigned k=0;k<presetCount;++k){
        active=presetNames[k];
        for(unsigned j=0;j<k;++j)check(std::strcmp(active,presetNames[j])!=0,"duplicate name");
        check(preset(active,layout),"unknown preset");
        check(layout.count==counts[k],"count");
        check(p.prepare(layout),"prepare");
        for(unsigned i=0;i<layout.count;++i){
            const Speaker &s=layout.speakers[i];
            check(*s.label && std::isfinite(s.radius_m) && s.radius_m>0.f,"invalid speaker");
            for(unsigned j=0;j<i;++j)
                check(std::strcmp(s.label,layout.speakers[j].label)!=0,"duplicate label");
            if(!s.lfe && !layout.order){
                p.gains(s.az,s.el,false,current);
                check(current[i]>.9999f,"speaker anchor",int(i));
            }
        }
        for(unsigned mode=0;mode<2;++mode){
            for(int el=-45;el<=90;el+=3){
                p.gains(0.f,float(el),mode!=0,start);
                for(int az=0;az<=360;az+=3){
                    p.gains(float(az),float(el),mode!=0,current);++calls;
                    for(unsigned i=0;i<Capacity;++i){
                        check(std::isfinite(current[i]),"nonfinite",az,el);
                        if(i>=layout.count || layout.speakers[i].lfe)
                            check(current[i]==0.f,"LFE or tail leak",az,el);
                        if(az==360)check(std::fabs(start[i]-current[i])<.0001f,"seam",az,el);
                    }
                    const double e=energy(current,layout.count);
                    if(layout.vertical){
                        check(e>=layout.vertical+1.-.0001 && e<=layout.order+1.+.0001,"MOA energy",az,el);
                    }else{
                        const float error=float(std::fabs(e/(layout.order+1.)-1.));
                        if(error>worstEnergy)worstEnergy=error;
                        check(error<.0001f,"energy",az,el);
                    }
                }
            }
        }
    }
}

void harmonics(){
    constexpr const char *names[]={"FOA_4ch","2OA_9ch","3OA_16ch","4OA_25ch","5OA_36ch","6OA_49ch","7OA_64ch"};
    constexpr double z[]={.1834346424956498,.5255324099163290,.7966664774136267,.9602898564975363};
    constexpr double weight[]={.3626837833783620,.3137066458778873,.2223810344533745,.1012285362903763};
    Layout l{};
    Panner p;
    float g[Capacity]{};
    for(unsigned order=1;order<=7;++order){
        active=names[order-1];
        check(preset(active,l) && p.prepare(l),"prepare");
        double gram[64][64]{};
        // Independent sphere quadrature. The ACN/SN3D covariance has
        // diagonal 1/(2l+1) under the uniform probability measure.
        for(unsigned i=0;i<8;++i)for(unsigned j=0;j<64;++j){
            const float el=float(std::asin(i<4?z[i]:-z[i-4])*57.29577951308232);
            p.gains(float(j)*5.625f,el,true,g);
            for(unsigned a=0;a<l.count;++a)for(unsigned b=0;b<l.count;++b)
                gram[a][b]+=weight[i%4]*double(g[a])*g[b]/128.;
        }
        for(unsigned a=0;a<l.count;++a)for(unsigned b=0;b<l.count;++b){
            const unsigned degree=unsigned(std::sqrt(double(a)));
            const double error=std::fabs(gram[a][b]-(a==b?1./(2*degree+1):0.));
            if(error>worstOrthogonality)worstOrthogonality=error;
            check(error<1.e-6,"orthogonality",int(a),int(b));
        }
        p.gains(90,0,false,g);check(g[0]==1.f && g[1]<-.99999f,"right sign");
        p.gains(0,90,false,g);check(g[2]>.99999f,"up");
        p.gains(0,0,false,g);check(g[3]>.99999f,"forward");
        for(unsigned i=0;i<500;++i){
            const float az=float(std::fmod(i*137.50776405,360.));
            const float el=float(std::asin((double(i)+.5)/250.-1.)*57.29577951308232);
            p.gains(az,el,true,g);
            for(unsigned a=0;a<l.count;++a)g[a]/=std::sqrt(float(order+1));
            check(std::fabs(energy(g,l.count)-1.)<.00001,"normalized AmbiX energy");
        }
        check(preset("22.2_ITU_SystemH",l) && p.prepare(l,order),"AllRAD order");
        for(unsigned i=0;i<500;++i){
            p.gains(float(i)*137.5f,float(i)*.36f-90.f,true,g);
            check(std::fabs(energy(g,l.count)-1.)<.00001,"decoded energy");
            check(g[3]==0.f && g[9]==0.f,"decoder LFE");
        }
    }
}
void contract(){
    active="contract";
    Layout l{};
    Panner p;
    float g[Capacity]{};
    check(!preset(nullptr,l) && !preset("5.1.2222",l),"bad preset");
    check(preset("22.2_ITU_SystemH",l),"UHD");
    constexpr const char *labels[]={"FL","FR","FC","LFE1","BL","BR","FLC","FRC","BC","LFE2","SL","SR",
        "TFL","TFR","TFC","TC","TBL","TBR","TSL","TSR","TBC","BFC","BFL","BFR"};
    for(unsigned i=0;i<24;++i)check(std::strcmp(labels[i],l.speakers[i].label)==0,"UHD order");
    check(p.prepare(l),"valid layout");
    p.gains(std::numeric_limits<float>::quiet_NaN(),0.f,false,g);
    check(energy(g,Capacity)==0.,"nonfinite input");
    check(!p.prepare(l,0) && !p.prepare(l,8),"order outside range");
    check(preset("2.0_Stereo",l),"stereo");
    l.speakers[0].az=-35.f;l.speakers[0].el=25.f;
    l.speakers[1].az=145.f;l.speakers[1].el=-25.f;
    check(p.prepare(l),"tilted pair");
    for(unsigned i=0;i<2;++i){
        p.gains(l.speakers[i].az,l.speakers[i].el,false,g);
        check(g[i]>.9999f,"tilted pair anchor");
    }
    l.count=Capacity+1;check(!p.prepare(l),"capacity");
    l.count=2;l.speakers[1]=l.speakers[0];check(!p.prepare(l),"duplicate angles");
    l.count=1;l.speakers[0].lfe=true;check(!p.prepare(l),"all sub");
    l.order=3;check(!p.prepare(l),"wrong ACN count");
    p.gains(0,0,false,g);check(energy(g,Capacity)==0.,"failed prepare must silence");
}
} // namespace

int main(){
    contract();harmonics();catalog();
    std::printf("PASS %u presets, %u gains, SN3D orders 1..7, max energy error %.8g, orthogonality %.8g\n",
                presetCount,calls,double(worstEnergy),worstOrthogonality);
}

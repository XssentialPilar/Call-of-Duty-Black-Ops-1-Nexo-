#include "../src/dsp/wfs.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace spatial24;
namespace {
constexpr unsigned stride=520;
float planes[Capacity][stride]{};
float mono[512]{};
void check(bool condition,const char *reason){
    if(!condition){std::fprintf(stderr,"WFS: %s\n",reason);std::exit(1);}
}
void clear(){std::memset(planes,0,sizeof(planes));}
double energy(const float *g,unsigned n){
    double e=0;
    for(unsigned i=0;i<n;++i)e+=double(g[i])*g[i];
    return e;
}
double sine(Wfs &w,Meta &m,float hz){
    ++m.id;
    for(unsigned b=0;b<8;++b){
        clear();
        for(unsigned i=0;i<512;++i)mono[i]=std::sin(6.28318530718f*hz*float(i+b*512)/float(Rate));
        w.add(0,m,mono,planes[0],stride,512);
    }
    return energy(planes[0],Capacity*stride);
}
void sweep(const char *name){
    Layout d{};Wfs w;
    check(preset(name,d) && w.prepare(d),"prepare");
    Meta m{};m.id=55;m.aed={90,0,6};
    std::fill_n(mono,512,0.f);
    for(unsigned i=0;i<2;++i){clear();w.add(255,m,mono,planes[0],stride,512);}
    mono[0]=1.f;w.add(255,m,mono,planes[0],stride,512);
    double left=0.,right=0.;
    unsigned earliest=512,latest=0;
    for(unsigned i=0;i<d.count;++i){
        double e=energy(planes[i],512);
        if(d.speakers[i].az>0)right+=e;else left+=e;
        for(unsigned j=0;j<512;++j)if(std::fabs(planes[i][j])>1.e-5f){
            if(j<earliest)earliest=j;
            if(j>latest)latest=j;
            break;
        }
    }
    check(left>.001 && right<1.e-8,"hemisphere orientation");
    check(earliest>=1 && earliest<=4 && latest>earliest+15,"propagation delay");
    clear();++m.id;mono[0]=0.f;
    w.add(255,m,mono,planes[0],stride,512);
    check(energy(planes[0],Capacity*stride)==0.,"identity reset");
    m.aed={0,0,8};
    const double db=10.*std::log10(sine(w,m,2000.f)/sine(w,m,500.f));
    check(db>5.4 && db<6.7,"half derivative slope");
    for(unsigned n=0;n<220;++n){
        m.aed={float(n)*15.f,float(int(n%181)-90),float(n%9)};
        clear();
        w.add(255,m,mono,planes[0],stride,256);
        for(unsigned i=0;i<d.count;++i){
            check(energy(planes[i],256)<1.e4,"finite output");
            check(energy(planes[i]+256,stride-256)==0.,"stride overrun");
        }
    }
    // Compare SIMD rendering to single-frame Lagrange at moving delays.
    // One-sample blocks exercise every ring boundary and the scalar tail.
    static float scalar[Capacity][stride]{};
    float maxDifference=0.f;
    for(unsigned b=0;b<20;++b){
        m.aed={12.f+.125f*float(b),0,7.f};
        clear();std::memset(scalar,0,sizeof(scalar));
        for(unsigned i=0;i<511;++i)mono[i]=std::sin(.24f*float(b*511+i));
        w.add(1,m,mono,planes[0],stride,511);
        for(unsigned i=0;i<511;++i)w.add(2,m,mono+i,scalar[0]+i,stride,1);
        for(unsigned i=0;i<d.count;++i)for(unsigned j=0;j<511;++j)
            maxDifference=(std::max)(maxDifference,std::fabs(scalar[i][j]-planes[i][j]));
    }
    check(maxDifference<.002f,"SIMD/scalar mismatch");
    std::printf("%s: %.3f dB/2 octaves, arrival %u..%u frames\n",name,db,earliest,latest);
}
}
int main(){
    sweep("WFS_Perimeter_64ch");sweep("WFS_Perimeter_128ch");
    Wfs w;Layout d{};Meta m{};m.aed={0,0,4};
    check(preset("7OA_64ch",d) && !w.prepare(d),"ACN rejection");
    check(preset("5.1",d) && w.prepare(d),"custom layout");
    clear();w.add(0,m,mono,planes[0],stride,512);
    check(energy(planes[3],stride)==0.,"LFE excluded");
    check(energy(planes[0],6*stride)>0.,"directional contribution");
    clear();planes[0][0]=1.f;
    w.add(0,m,mono,planes[0],stride,513);
    w.add(256,m,mono,planes[0],stride,512);
    w.add(0,m,mono,planes[0],128,512);
    m.aed.az=std::numeric_limits<float>::quiet_NaN();
    w.add(0,m,mono,planes[0],stride,512);
    check(energy(planes[0],Capacity*stride)==1.,"invalid input");
    d.speakers[0].radius_m=100.f;
    check(!w.prepare(d),"oversized radius");
    std::puts("PASS WFS");
}

#pragma once
#include <cmath>
#include <initializer_list>

// The source XAPO sees the resampled, planar 48 kHz signal. One state per
// playback and channel, shared by the original sends and the object renderer.
namespace NexoShots {
enum class Role : unsigned char { none, local, world, shared };
struct Section {
    double b0,b1,b2,a1,a2;
    struct Memory { double z1,z2; };
    // Constant-Q peaking EQ. Normalize with a0 here, never on the audio thread.
    static Section bell(double hz,double q,double gain) noexcept {
        const double a=std::pow(10.,gain/40.),w=6.283185307179586*hz/48000.;
        const double alpha=std::sin(w)/(2*q),d=1./(1.+alpha/a),c=-2.*std::cos(w)*d;
        return {(1.+alpha*a)*d,c,(1.-alpha*a)*d,c,(1.-alpha/a)*d};
    }
    double apply(double x,Memory &s)const noexcept {
        double y=x*b0+s.z1;
        s.z1=x*b1-y*a1+s.z2;
        s.z2=x*b2-y*a2;
        return y;
    }
};
struct Curve {
    Section sub,body,box;
    // Preserve the attack and remove excess low-mid energy. Neither a
    // crossover nor an LFE copy. All modes retain BO1's own mix dynamics.
    Curve(double low,double bass,double mid) noexcept :
        sub(Section::bell(54.,.93,low)),body(Section::bell(112.,1.05,bass)),
        box(Section::bell(305.,.85,mid)){}
};
struct Filter {
    const Curve *curve=nullptr;
    struct Channel { Section::Memory sub,body,box; };
    Channel channel[2]{};
    void reset(Role role) noexcept {
        static const Curve first(1.85,1.30,-1.2),world(.85,1.,-.85),shared(1.2,1.1,-1.);
        curve=role==Role::local?&first:role==Role::world?&world:role==Role::shared?&shared:nullptr;
        channel[0]=channel[1]={};
    }
    void process(float *planar,unsigned channels,unsigned frames,unsigned rate) noexcept {
        if(!curve || !planar || channels>2 || rate!=48000)return;
        for(unsigned c=0;c<channels;c++){
            Channel &s=channel[c];
            for(unsigned i=0;i<frames;i++){
                double v=*planar;
                v=curve->sub.apply(v,s.sub);
                v=curve->body.apply(v,s.body);
                *planar++=float(curve->box.apply(v,s.box));
            }
            for(auto *m:{&s.sub,&s.body,&s.box}){
                if(std::abs(m->z1)<1e-24)m->z1=0;
                if(std::abs(m->z2)<1e-24)m->z2=0;
            }
        }
    }
};
}

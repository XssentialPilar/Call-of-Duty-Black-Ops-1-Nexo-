#pragma once

#include "../layouts/layouts.h"
#include <cmath>
#include <memory>

namespace spatial24 {

// BO1 passes clockwise azimuth. AmbiX uses a right-handed basis with
// X forward, Y left and Z up. Keep the conversion at a single boundary.
namespace pan_detail {
constexpr float rad=0.01745329251994329577f;
struct Vec { float x,y,z; };
inline Vec direction(float az,float el) noexcept {
    const float a=az*rad, b=el*rad, r=std::cos(b);
    return {r*std::cos(a),-r*std::sin(a),std::sin(b)};
}
inline Vec add(Vec a,Vec b) noexcept {return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec sub(Vec a,Vec b) noexcept {return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Vec scale(Vec a,float k) noexcept {return {a.x*k,a.y*k,a.z*k};}
inline float dot(Vec a,Vec b) noexcept {return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vec cross(Vec a,Vec b) noexcept {
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
inline bool unit(Vec& a) noexcept {
    const float n=dot(a,a);
    if(!(n>1.e-12f))return false;
    a=scale(a,1.f/std::sqrt(n));
    return true;
}

// Real spherical harmonics in ACN order with SN3D normalization. Each
// degree has unit total squared magnitude, including the omnidirectional W.
inline void encodeLow(Vec v,unsigned order,float *y) noexcept {
    const float x=v.x,l=v.y,z=v.z,xx=x*x,ll=l*l,zz=z*z;
    y[0]=1.f;
    y[1]=l; y[2]=z; y[3]=x;
    if(order<2)return;
    y[4]=1.732050808f*x*l;
    y[5]=1.732050808f*l*z;
    y[6]=.5f*(3.f*zz-1.f);
    y[7]=1.732050808f*x*z;
    y[8]=.866025404f*(xx-ll);
    if(order<3)return;
    y[9]=.790569415f*l*(3.f*xx-ll);
    y[10]=3.872983346f*x*l*z;
    y[11]=.612372436f*l*(5.f*zz-1.f);
    y[12]=.5f*z*(5.f*zz-3.f);
    y[13]=.612372436f*x*(5.f*zz-1.f);
    y[14]=1.936491673f*z*(xx-ll);
    y[15]=.790569415f*x*(xx-3.f*ll);
}

// Recurrence coefficients for the fully real SN3D basis. Compute the
// constants once so the per-source paths require no Legendre functions.
struct Legendre {
    float a[8][8]{},b[8][8]{},diagonal[8]{};
    static constexpr double root(double v){
        if(v==0)return 0;
        double x=1.;
        for(unsigned step=0;step<12;++step)x=.5*(x+v/x);
        return x;
    }
    constexpr Legendre(){
        diagonal[1]=1.f;
        for(unsigned m=0;m<8;++m){
            if(m>=2)diagonal[m]=float(root(double(2*m-1)/double(2*m)));
            for(unsigned l=m+1;l<8;++l){
                const double n=double(l*l-m*m);
                a[l][m]=float(double(2*l-1)/root(n));
                b[l][m]=float(root(double((l-1)*(l-1)-m*m)/n));
            }
        }
    }
};
inline constexpr Legendre coefficients{};
inline void encode(Vec v,unsigned order,float *y) noexcept {
    if(order<=3){encodeLow(v,order,y);return;}
    float re=1.f,im=0.f;
    for(unsigned m=0;m<=order;++m){
        if(m){
            const float t=re;
            re=coefficients.diagonal[m]*(re*v.x-im*v.y);
            im=coefficients.diagonal[m]*(im*v.x+t*v.y);
        }
        float previous=0.f,current=1.f;
        for(unsigned l=m;l<=order;++l){
            const unsigned acn=l*l+l;
            if(m)y[acn-m]=im*current;
            y[acn+m]=re*current;
            if(l==order)break;
            const float next=coefficients.a[l+1][m]*v.z*current-coefficients.b[l+1][m]*previous;
            previous=current;current=next;
        }
    }
}
inline void encodeReduced(Vec v,float az,unsigned order,unsigned vertical,float *y) noexcept {
    // 2D uses unit circular harmonics. Mixed order keeps the full lower
    // degrees followed by the two outer ACNs of each higher degree.
    unsigned cursor=1;
    y[0]=1.f;
    float re=1.f,im=0.f;
    if(vertical){
        encode(v,vertical,y);
        cursor=(vertical+1)*(vertical+1);
    }else v=direction(az,0);
    constexpr float extra[]={.9682458366f,.9718253158f}; // m=8,9
    for(unsigned m=1;m<=order;++m){
        float k=1.f;
        if(vertical)k=m<8?coefficients.diagonal[m]:extra[m-8];
        const float t=re;
        re=k*(re*v.x-im*v.y);
        im=k*(im*v.x+t*v.y);
        if(m<=vertical)continue;
        y[cursor++]=im;y[cursor++]=re;
    }
}

struct PannerState {
private:
    using Vec=pan_detail::Vec;
    // Add at most six closure points before computing the spherical hull.
    // Each distinct polygon face needs at most one additional centre.
    static constexpr unsigned HullLimit=Capacity+6;
    struct Node {Vec direction; float out[Capacity];};
    struct Base {unsigned a,b,c; Vec ra,rb,rc;};
    Node nodes[HullLimit*2]{};
    Base bases[HullLimit*4]{};
    float decoder[Capacity][64]{};
    unsigned points{},real{},triangles{},outputs{},rawOrder{};
    unsigned decoderOrder{},vertical{};
    bool ready{},horizontal{};

    bool normalize(float *g) const noexcept {
        float energy=0.f;
        for(unsigned i=0;i<outputs;++i)energy+=g[i]*g[i];
        if(!(energy>1.e-12f))return false;
        const float k=1.f/std::sqrt(energy);
        for(unsigned i=0;i<outputs;++i)g[i]*=k;
        return true;
    }

    // Close a missing hemisphere with an imaginary loudspeaker. Redistribute
    // its amplitude to the nearest real boundary, never to either LFE.
    void closeHemisphere(Vec v,bool force=false) noexcept {
        using namespace pan_detail;
        float best=-2.f;
        for(unsigned i=0;i<real;++i){
            const float d=dot(nodes[i].direction,v);
            if(d>best)best=d;
        }
        if(!force && best>1.e-5f)return;
        for(unsigned i=0;i<points;++i)if(dot(nodes[i].direction,v)>.999999f)return;
        Node &p=nodes[points++];
        p={};p.direction=v;
        for(unsigned i=0;i<real;++i){
            if(dot(nodes[i].direction,v)<best-1.e-5f)continue;
            for(unsigned j=0;j<outputs;++j)p.out[j]+=nodes[i].out[j];
        }
        normalize(p.out);
    }
    // A tilted coplanar array can project onto both signs of every axis
    // without enclosing the listener. A supporting great circle through
    // two independent directions detects the missing half-space.
    bool spansSphere() const noexcept {
        using namespace pan_detail;
        bool independent=false;
        for(unsigned i=0;i<points;++i)for(unsigned j=i+1;j<points;++j){
            auto normal=cross(nodes[i].direction,nodes[j].direction);
            if(!unit(normal))continue;
            independent=true;
            bool positive=false,negative=false;
            for(unsigned k=0;k<points && !(positive && negative);++k){
                const float d=dot(normal,nodes[k].direction);
                positive|=d>1.e-5f;negative|=d< -1.e-5f;
            }
            if(!positive || !negative)return false;
        }
        return independent;
    }
    bool triangle(unsigned a,unsigned b,unsigned c) noexcept {
        using namespace pan_detail;
        const auto x=nodes[a].direction,y=nodes[b].direction,z=nodes[c].direction;
        const Vec r=cross(y,z);
        const float det=dot(x,r);
        if(std::fabs(det)<1.e-6f || triangles>=HullLimit*4)return false;
        bases[triangles++]={a,b,c,scale(r,1.f/det),scale(cross(z,x),1.f/det),scale(cross(x,y),1.f/det)};
        return true;
    }
    bool hull() noexcept {
        using namespace pan_detail;
        constexpr float tolerance=1.e-5f;
        const unsigned n=points;
        // A supporting plane of the convex hull defines one VBAP facet.
        // Enumerate each plane once, including coplanar rings of speakers.
        for(unsigned a=0;a<n;++a)for(unsigned b=a+1;b<n;++b)for(unsigned c=b+1;c<n;++c){
            const auto x=nodes[a].direction;
            auto normal=cross(sub(nodes[b].direction,x),sub(nodes[c].direction,x));
            if(!unit(normal))continue;
            if(dot(normal,x)<0.f)normal=scale(normal,-1.f);
            if(dot(normal,x)<tolerance)continue;
            unsigned face[HullLimit],size=0;
            bool support=true;
            for(unsigned i=0;i<n;++i){
                const float t=dot(normal,sub(nodes[i].direction,x));
                if(t>tolerance){support=false;break;}
                if(t>=-tolerance)face[size++]=i;
            }
            if(!support || size<3 || face[0]!=a || face[1]!=b || face[2]!=c)continue;
            if(size==3){
                if(!triangle(a,b,c))return false;
                continue;
            }
            // Split polygons about their centre. Choosing a diagonal by
            // channel index instead would bias one side on symmetric arrays.
            if(points>=HullLimit*2)return false;
            const unsigned center=points++;
            auto &p=nodes[center];p={};
            for(unsigned i=0;i<size;++i){
                const Node &s=nodes[face[i]];
                p.direction=add(p.direction,s.direction);
                for(unsigned j=0;j<outputs;++j)p.out[j]+=s.out[j];
            }
            if(!unit(p.direction) || !normalize(p.out))return false;
            for(unsigned i=0;i<size;++i)for(unsigned j=i+1;j<size;++j){
                const auto origin=nodes[face[i]].direction;
                const auto edge=cross(normal,sub(nodes[face[j]].direction,origin));
                bool plus=false,minus=false;
                for(unsigned k=0;k<size;++k){
                    const float t=dot(edge,sub(nodes[face[k]].direction,origin));
                    plus|=t>tolerance;minus|=t< -tolerance;
                }
                if(plus!=minus && !triangle(center,face[i],face[j]))return false;
            }
        }
        return triangles!=0;
    }
    void vbap(Vec v,float *g) const noexcept {
        using namespace pan_detail;
        if(real==1){
            for(unsigned i=0;i<outputs;++i)g[i]=nodes[0].out[i];
            return;
        }
        // In a non-overlapping hull a valid triplet has nonnegative gains.
        // Clamp only rounding noise along the shared edges.
        for(unsigned i=0;i<triangles;++i){
            const Base &b=bases[i];
            float a=dot(b.ra,v),l=dot(b.rb,v),c=dot(b.rc,v);
            if(a< -1.e-5f || l< -1.e-5f || c< -1.e-5f)continue;
            if(a<0)a=0;
            if(l<0)l=0;
            if(c<0)c=0;
            for(unsigned j=0;j<outputs;++j)
                g[j]=a*nodes[b.a].out[j]+l*nodes[b.b].out[j]+c*nodes[b.c].out[j];
            if(normalize(g))return;
        }
        // Unusual partial custom arrays may not enclose the origin.
        unsigned nearest=0;
        for(unsigned i=1;i<real;++i)
            if(dot(nodes[i].direction,v)>dot(nodes[nearest].direction,v))nearest=i;
        for(unsigned j=0;j<outputs;++j)g[j]=nodes[nearest].out[j];
    }

    void buildDecoder() noexcept {
        using namespace pan_detail;
        // AllRAD order 1..7. Use a deterministic virtual sphere of 1024
        // directions, Gauss-Legendre in z and uniform in azimuth. This is
        // D = G_vbap * D_virtual, not an inverse of the physical array.
        constexpr double z[8]={
            .09501250983763744,.28160355077925891,.45801677765722739,.61787624440264375,
            .75540440835500303,.86563120238783174,.94457502307323258,.98940093499164993};
        constexpr double weight[8]={
            .18945061045506850,.18260341504492359,.16915651939500254,.14959598881657673,
            .12462897125553387,.09515851168249278,.06225352393864789,.02715245941175409};
        // Max-rE roots are the largest zeros of P_(N+1). The dual
        // of the SN3D basis contributes the factor (2l+1).
        constexpr double roots[]={0.,.57735026918962576,.77459666924148338,.86113631159405258,
            .90617984593866399,.93246951420315203,.94910791234275852,.96028985649753623};
        const unsigned channels=(decoderOrder+1)*(decoderOrder+1);
        const double r=roots[decoderOrder];
        double degree[64]{},prev=0.,current=1.;
        for(unsigned l=0;l<=decoderOrder;++l){
            for(unsigned k=l*l;k<(l+1)*(l+1);++k)degree[k]=(2*l+1)*current;
            const double next=((2*l+1)*r*current-l*prev)/(l+1);
            prev=current;current=next;
        }
        double matrix[Capacity][64]{};
        for(unsigned band=0;band<16;++band){
            const unsigned t=band%8;
            const float height=float(band<8?z[t]:-z[t]);
            const float radius=std::sqrt(1.f-height*height);
            for(unsigned j=0;j<64;++j){
                const float angle=2.f*3.141592653589793f*float(j)/64.f;
                const Vec v={radius*std::cos(angle),radius*std::sin(angle),height};
                float p[Capacity]{},y[64];
                vbap(v,p);encode(v,decoderOrder,y);
                for(unsigned i=0;i<outputs;++i){
                    if(p[i]==0.f)continue;
                    const double coefficient=weight[t]*double(p[i])/128.;
                    for(unsigned k=0;k<channels;++k)matrix[i][k]+=coefficient*double(y[k]);
                }
            }
        }
        for(unsigned i=0;i<outputs;++i)for(unsigned k=0;k<channels;++k)
            decoder[i][k]=float(matrix[i][k]*degree[k]);
    }

public:
    // Construct off the audio thread. Once prepared the object is immutable
    // and independent of the caller's Layout lifetime.
    bool prepare(const Layout &layout,unsigned order) noexcept {
        using namespace pan_detail;
        ready=false;points=real=triangles=0;
        outputs=layout.count;rawOrder=layout.order;
        decoderOrder=order;vertical=layout.vertical;horizontal=layout.horizontal;
        if(!outputs || outputs>Capacity || !order || order>7)return false;
        if(rawOrder){
            if(horizontal){
                ready=!vertical && rawOrder<=31 && outputs==2*rawOrder+1;
            }else if(vertical){
                ready=vertical<=7 && vertical<rawOrder && rawOrder<=9 &&
                    outputs==(vertical+1)*(vertical+1)+2*(rawOrder-vertical);
            }else ready=rawOrder<=7 && outputs==(rawOrder+1)*(rawOrder+1);
            return ready;
        }
        if(horizontal || vertical)return false;
        for(unsigned i=0;i<outputs;++i){
            const Speaker &s=layout.speakers[i];
            if(!std::isfinite(s.az) || !std::isfinite(s.el) || s.el< -90.f || s.el>90.f)return false;
            if(s.lfe)continue;
            Node &p=nodes[points];
            p={};p.direction=direction(s.az,s.el);p.out[i]=1.f;
            for(unsigned j=0;j<points;++j){
                auto delta=sub(nodes[j].direction,p.direction);
                if(dot(delta,delta)<1.e-8f)return false;
            }
            ++points;
        }
        real=points;
        if(!real)return false;
        if(real>1){
            constexpr Vec axes[]={{0,0,1},{0,0,-1},{1,0,0},{-1,0,0},{0,1,0},{0,-1,0}};
            for(Vec axis:axes)closeHemisphere(axis);
            if(!spansSphere())for(Vec axis:axes)closeHemisphere(axis,true);
            if(!hull())return false;
        }
        buildDecoder();
        ready=true;
        return true;
    }

    // az is clockwise positive. For speaker outputs gains are unit energy
    // with silent LFEs. Raw AmbiX deliberately retains the SN3D coefficient
    // scale. No dynamic storage, blocking or rebuilds in this path.
    void gains(float az,float elevation,bool allrad,float *result) const noexcept {
        using namespace pan_detail;
        if(!result)return;
        if(!ready || !std::isfinite(az) || !std::isfinite(elevation))return;
        if(elevation>90.f)elevation=90.f;
        if(elevation< -90.f)elevation=-90.f;
        const auto v=direction(az,elevation);
        if(rawOrder){
            if(horizontal || vertical)encodeReduced(v,az,rawOrder,vertical,result);
            else encode(v,rawOrder,result);
            return;
        }
        if(allrad){
            const unsigned channels=(decoderOrder+1)*(decoderOrder+1);
            float y[64];
            encode(v,decoderOrder,y);
            for(unsigned i=0;i<outputs;++i)
                for(unsigned k=0;k<channels;++k)result[i]+=decoder[i][k]*y[k];
            if(normalize(result))return;
        }
        vbap(v,result);
    }
};
} // namespace pan_detail

struct Panner {
private:
    std::shared_ptr<const pan_detail::PannerState> state;
public:
    // No large stack object. Allocate and prepare once off the rendering
    // thread, then publish the finished instance at a block boundary.
    bool prepare(const Layout &layout,unsigned order=3) noexcept {
        state.reset();
        try{
            auto next=std::make_shared<pan_detail::PannerState>();
            if(!next->prepare(layout,order))return false;
            state=std::move(next);
            return true;
        }catch(const std::bad_alloc&){return false;}
    }
    void gains(float az,float elevation,bool allrad,float *result) const noexcept {
        if(!result)return;
        for(unsigned i=0;i<Capacity;++i)result[i]=0.f;
        if(const auto *p=state.get())p->gains(az,elevation,allrad,result);
    }
};

} // namespace spatial24

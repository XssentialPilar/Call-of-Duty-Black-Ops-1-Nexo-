#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <new>

// CPU filter for the small, static player badges only. All colours used
// during reconstruction and edge blending are premultiplied BGRA, 0..255.
// This is a local SMAA-style filter. No screen reads or frame history.
namespace BadgeAA {
struct Pixel {
    unsigned char b,g,r,a;
};
struct Sample {
    float b,g,r,a;
    void add(Sample p,float w) {
        b+=p.b*w; g+=p.g*w; r+=p.r*w; a+=p.a*w;
    }
    float luma() const { return .0722f*b+.7152f*g+.2126f*r; }
};
inline unsigned char toChannel(float x) {
    return static_cast<unsigned char>(x<0 ? 0 : x>255 ? 255 : x+.5f);
}

// Each target pixel integrates the exact area of its footprint. Integer
// boundaries keep mirrored pixels equal even for odd target dimensions.
inline void integrate(const Pixel *src,int pitch,int source,int n,Sample *dst) {
    const float normalize=1.f/float(source*source);
    for(int y=0;y<n;++y) {
        const int t=y*source,b=t+source;
        for(int x=0;x<n;++x) {
            const int l=x*source,r=l+source;
            Sample s{};
            for(int sy=t/n;sy*n<b;++sy) {
                const auto *row=reinterpret_cast<const Pixel*>(
                    reinterpret_cast<const unsigned char*>(src)+sy*pitch);
                const int h=(std::min)(b,(sy+1)*n)-(std::max)(t,sy*n);
                for(int sx=l/n;sx*n<r;++sx) {
                    const int w=(std::min)(r,(sx+1)*n)-(std::max)(l,sx*n);
                    const Pixel p=row[sx];
                    const float alpha=p.a*float(w*h);
                    s.add({p.b/255.f,p.g/255.f,p.r/255.f,1.f},alpha);
                }
            }
            dst[y*n+x].add(s,normalize);
        }
    }
}

struct Edge { float delta[2]{}; };
struct Blend { float weight[2][2]{}; };

// Estimate signed coverage at a pixel along a step. Each end of the run
// may turn toward the lighter or darker side. Integrate the two triangles
// separately when the step crosses the middle of the pixel (diagonals).
inline float area(float a,float b) {
    if(a<=0 && b<=0) return 0;
    if(a>=0 && b>=0) return .5f*(a+b);
    const float positive=(std::max)(a,b);
    return .5f*positive*positive/std::fabs(a-b);
}
inline int smooth(const Sample *in,int n,Pixel *dst,int pitch,Edge *edges,Blend *blends) {
    const int stride[2]={1,n};
    // 1. Compare both the silhouette and luminance inside the badge.
    // The sign distinguishes opposite sides of narrow strokes.
    for(int i=0;i<n*n;++i) for(int axis=0;axis<2;++axis) {
        if((axis ? i/n : i%n)==n-1) continue;
        const auto &a=in[i], &b=in[i+stride[axis]];
        const float alpha=b.a-a.a, lum=b.luma()-a.luma();
        const float d=std::fabs(alpha)>std::fabs(lum) ? alpha : lum;
        if(std::fabs(d)>=14.f) edges[i].delta[axis]=d;
    }
    // 2. Suppress low-contrast edges beside a stronger parallel line.
    // Follow a continuous edge up to six pixels in either direction and
    // detect the one-pixel steps at its endpoints. A straight line or a
    // right-angle corner without a continuation receives zero weight.
    for(int y=1;y<n-1;++y) for(int x=1;x<n-1;++x) {
        const int i=y*n+x;
        for(int axis=0;axis<2;++axis) {
            const int step=stride[axis], along=stride[1-axis];
            const float d=edges[i].delta[axis];
            if(!d || 2*std::fabs(d)<(std::max)(std::fabs(edges[i-step].delta[axis]),
                                              std::fabs(edges[i+step].delta[axis]))) continue;
            auto matches=[&](int k) { return edges[k].delta[axis]*d>.4f*d*d; };
            int len[2]={};
            float turn[2]={};
            for(int side=0;side<2;++side) {
                const int sign=side ? 1 : -1;
                const int pos=axis ? x : y;
                const int limit=(std::min)(6,side ? n-1-pos : pos);
                for(int j=1;j<=limit;++j) {
                    const int at=i+sign*j*along;
                    if(matches(at)) { ++len[side]; continue; }
                    const bool left=matches(at-step),right=matches(at+step);
                    if(left!=right) turn[side]=right ? .5f : -.5f;
                    break;
                }
            }
            if(turn[0]==0 && turn[1]==0) continue;
            const float slope=(turn[1]-turn[0])/(1+len[0]+len[1]);
            const float a=turn[0]+slope*len[0], b=a+slope;
            // Area filtering has already covered most subpixel steps.
            // Make a small residual correction without widening the rim.
            blends[i].weight[axis][1]=.34f*area(-a,-b);
            blends[i+step].weight[axis][0]=.34f*area(a,b);
        }
    }
    // 3. Resolve the dominant direction from the untouched input, never
    // from a previously blended pixel. Leave all flat areas intact.
    int changed=0;
    for(int y=0;y<n;++y) {
        auto *out=reinterpret_cast<Pixel*>(reinterpret_cast<unsigned char*>(dst)+y*pitch);
        for(int x=0;x<n;++x) {
            const int i=y*n+x;
            const auto &w=blends[i].weight;
            const int axis=w[0][0]+w[0][1]>=w[1][0]+w[1][1] ? 0 : 1;
            const float lo=w[axis][0],hi=w[axis][1];
            Sample p{};
            p.add(in[i],1-lo-hi);
            if(lo) p.add(in[i-stride[axis]],lo);
            if(hi) p.add(in[i+stride[axis]],hi);
            changed+=lo+hi>0;
            const float inv=p.a>.5f ? 255.f/p.a : 0;
            out[x]={toChannel(p.b*inv),toChannel(p.g*inv),toChannel(p.r*inv),toChannel(p.a)};
        }
    }
    return changed;
}
// Allocate once per badge before locking any D3D surface. Each pass
// accumulates into freshly zeroed samples and edge weights.
class Pass {
    std::vector<Sample> samples;
    std::vector<Edge> edges;
    std::vector<Blend> blends;
    int side=0;
public:
    bool prepare(int n) try {
        if(n<2 || n>1024) return false;
        samples.assign(n*n,Sample{});
        edges.assign(n*n,Edge{});
        blends.assign(n*n,Blend{});
        side=n;
        return true;
    } catch(const std::bad_alloc &) {
        side=0;
        return false;
    }
    int apply(const Pixel *src,int srcPitch,int source,Pixel *dst,int dstPitch) {
        const int n=side;
        side=0;
        if(!src || !dst || source<2 || source>1024 || n<2 || n>source ||
           srcPitch<4*source || dstPitch<4*n) return -1;
        integrate(src,srcPitch,source,n,samples.data());
        return smooth(samples.data(),n,dst,dstPitch,edges.data(),blends.data());
    }
};
inline int render(const Pixel *src,int srcPitch,int source,Pixel *dst,int dstPitch,int n) {
    Pass pass;
    return n<=source && pass.prepare(n) ? pass.apply(src,srcPitch,source,dst,dstPitch) : -1;
}

// Work in real framebuffer pixels after the game's aspect/viewport transform.
// Keep the centre of the assigned row, with at least one pixel of separation.
inline int align(float &x,float &y,float &w,float &h) {
    if(!(h>=2.f && h<32768.f && w>0.f && w<32768.f)) return 0;
    const int rows=int(std::floor(h*16.f/15.f+.001f));
    const int size=(std::min)(int(std::floor(h+.5f)),rows-1);
    if(size<2) return 0;
    x=std::floor(x+.5f*(w-size)+.5f);
    y=std::floor(y+.5f*(h-size)+.5f);
    w=h=float(size);
    return size;
}
}

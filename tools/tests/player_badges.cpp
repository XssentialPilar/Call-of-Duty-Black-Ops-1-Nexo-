#ifdef NDEBUG
#error Run with assertions enabled
#endif
#include "../../engine/overlay/src/gfx_d3d/bo1_badge_aa.h"
#include "../../engine/overlay/src/ui/bo1_lobby_metrics.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using BadgeAA::Pixel;

static void placement() {
    using namespace LobbyMetrics;
    static_assert(nameInset+nameWidth<listWidth && nameBaseline<rowHeight*.5f);
    static_assert(promptInset+46.f*promptScale<actionInset && actionBaseline<actionHeight);
    static_assert(nameY(0,nameScale)==7.35f && nameY(0,nameScale*.5f)==3.675f);
    int cases=0;
    for(int height=480;height<=4320;++height) {
        const float scale=height/480.f;
        for(float aspect : {1.25f, 4.f/3, 1.6f, 16.f/9, 21.f/9, 32.f/9}) for(bool zombies : {false,true}) {
            const int width=int(height*aspect+.5f);
            const float edge=(std::min)(380.f,width/(2*scale)-(zombies?12.f:26.f));
            const float strip=zombies?listWidth:mpListWidth;
            const float x0=listX(edge,strip);
            const float anchor=width*.5f+(x0-badgeOffset)*scale;
            assert(x0+strip<=edge && x0-badgeOffset-badgeSize*.5f>(zombies?-84.f:-80.f));
            float prev=0;
            for(int seat=0;seat<4;++seat) {
                const float top=rowY(zombies?57.f:56.f,seat);
                const float center=(top+rowHeight*.5f)*scale;
                assert(nameY(top+rowHeight*.5f,nameScale,!zombies)<top+rowHeight);
                assert(center==((zombies?65:64)+16*seat)*scale);
                float w=badgeSize*scale, h=w, x=anchor-w*.5f, y=center-h*.5f;
                const int n=BadgeAA::align(x,y,w,h);
                assert(w==n && h==n && n>0 && x>=0 && x+w<=width);
                assert(std::floor(x)==x && std::floor(y)==y);
                assert(std::fabs(y+h*.5f-center)<=.501f);
                assert(std::fabs(x+w*.5f-anchor)<=.501f);
                assert(y-prev>=1);
                prev=y+h;
            }
            ++cases;
        }
    }
    std::printf("PASS %d four-seat placements\n",cases);
}

int main() {
    placement();
    constexpr int srcN=128, stride=srcN+2;
    const Pixel solid{32,66,201,255}, clear{240,32,0,0}, sentinel{11,12,13,14};
    std::vector<Pixel> src(stride*srcN,solid), dst(stride*srcN,sentinel);
    auto filter=[&](int n){
        return BadgeAA::render(src.data(),stride*4,srcN,dst.data(),stride*4,n);
    };
    assert(filter(0)==-1 && filter(srcN+1)==-1);
    assert(filter(25)==0);
    for(int y=0;y<25;++y) {
        assert(std::memcmp(&dst[y*stride+25],&sentinel,4)==0);
        for(int x=0;x<25;++x) assert(std::memcmp(&dst[y*stride+x],&solid,4)==0);
    }
    // A straight boundary should stay crisp. Transparent RGB must not bleed.
    for(int y=0;y<srcN;++y) for(int x=0;x<srcN/2;++x) src[y*stride+x]=clear;
    assert(filter(25)==0);
    const auto p=dst[12];
    assert(p.a>=127 && p.a<=128 && p.b==32 && p.g==66 && p.r==201);
    for(int y=0;y<srcN;++y) for(int x=0;x<srcN;++x)
        src[y*stride+x]=(x-64)*(x-64)+(y-64)*(y-64)<60*60 ? solid : clear;
    for(int n : {15, 19, 23, 25, 34, 38, 45, 68, 90, 128}) {
        const int changed=filter(n);
        assert(changed>0 && changed<n*n/2);
        assert(dst[(n/2)*stride+n/2].a==255 && dst[0].a==0);
        for(int y=0;y<n;++y) for(int x=0;x<n;++x) {
            const auto s=dst[y*stride+x];
            if(s.a) assert(s.b==32 && s.g==66 && s.r==201);
        }
    }
    // Diagonal strokes inside a fully opaque digit need luma detection.
    for(int y=0;y<srcN;++y) for(int x=0;x<srcN;++x)
        src[y*stride+x]=x<y ? Pixel{0,0,0,255} : Pixel{255,255,255,255};
    assert(filter(64)>0);
    for(int y=0;y<64;++y) for(int x=0;x<64;++x) assert(dst[y*stride+x].a==255);
    std::puts("PASS alpha, luminance, diagonal, flat, padding and invalid input");
}

// g++ -std=c++17 -O2 -Iengine/overlay/src/sound tools/tests/audio_output.cpp
#include <bo1_output.h>
#include <cassert>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <array>

using namespace NexoOutput;
static bool close(float a,float b){return std::abs(a-b)<.00003f;}
int main(){
    const auto stereo=layout(2,3);
    const auto five=layout(6,0x60f);
    const auto seven=layout(8,0x63f);
    const auto quad=layout(4,0x33);
    const auto height=layout(12,0x2d63f);
    const auto uhd=layout(24,0);
    assert(stereo.bed==2 && five.bed==6 && seven.bed==8 && quad.bed==6);
    assert(height.extended && height.find(TFL)==8 && height.find(TBR)==11);
    assert(uhd.uhd && uhd.find(LFE2)==9 && uhd.find(TC)==15 && uhd.find(BFR)==23);
    assert(layout(25,0).count==0 && layout(0,0).count==0);
    assert(layout(2,0xc).find(FL)==0);
    float lr[]={1,0,0,1};
    std::array<float,MaxChannels*2+1> a;
    for(unsigned n=1;n<=24;++n){
        a.fill(-3.f);
        const auto d=layout(n,0);
        route(d,lr,2,2,a.data());
        assert(a[n*2]==-3.f);
        if(n==1){assert(a[0]==.5f && a[1]==.5f);continue;}
        assert(a[0]==1.f && a[3]==1.f && a[1]==0.f && a[2]==0.f);
        for(unsigned i=4;i<n*2;++i)assert(a[i]==0.f);
    }
    float bank[]={.5f,.6f,.1f,.2f,.3f,.4f,.7f,.8f};
    route(seven,bank,8,1,a.data());
    for(unsigned i=0;i<8;++i)assert(a[i]==bank[i]);
    route(five,bank,8,1,a.data());
    assert(close(a[4],.70710678f) && close(a[5],1.2f*.70710678f));
    route(quad,bank,6,1,a.data());
    assert(close(a[0],.5f+.1f*.70710678f) && a[2]==.3f && a[3]==.4f);
    const auto surround=layout(7,0);
    assert(surround.find(BC)>=0 && surround.find(SL)>=0);
    // Distinguish channels at each test position. Only the authored bass
    // reaches the two LFE slots, regardless of directional placement.
    unsigned count=0;
    for(auto d:{height,uhd}){
        for(unsigned slot=0;slot<d.count;++slot){
            if(bass(d.slot[slot]))continue;
            a.fill(-3.f);
            route(d,bank,8,1,a.data(),&d.axis[slot]);
            assert(a[d.count]==-3.f);
            assert(std::max_element(a.begin(),a.begin()+d.count)==a.begin()+slot);
            ++count;
        }
        const auto axis=d.axis[d.find(TC)<0?d.find(TFR):d.find(TC)];
        route(d,bank,8,1,a.data(),&axis,1);
        assert(a[0]==bank[0] && a[d.find(TFR)]==0.f);
        for(int x=-8;x<=8;++x)for(int y=-8;y<=8;++y)for(int z=-8;z<=8;++z){
            const Vec pos{float(x),float(y),float(z)};
            for(float diffuse:{0.f,.5f,1.f}){
                route(d,bank,8,1,a.data(),&pos,diffuse);
                float power=0,original=0;
                for(float value:bank)original+=value*value;
                for(unsigned i=0;i<d.count;++i){
                    assert(std::isfinite(a[i]));
                    if(bass(d.slot[i]))assert(close(a[i],bank[3]*(d.uhd?.70710678f:1.f)));
                    power+=a[i]*a[i];
                }
                assert(close(power,original));++count;
            }
        }
    }
    unsigned masks=0;
    for(unsigned mask=3;mask<0x40000;mask+=4){
        unsigned n=0;
        for(unsigned bits=mask;bits;bits>>=1)n+=bits&1;
        auto d=layout(n,mask);
        float wet[MaxChannels*4+1]{};
        wet[n*4]=-3.f;
        reverb(d,wet);
        assert(wet[n*4]==-3.f);
        unsigned idx=0;
        for(unsigned p=0;p<18;++p)if(mask&(1u<<p))assert(d.slot[idx++]==Position(p));
        for(unsigned i=0;i<n;++i)if(bass(d.slot[i]))
            for(unsigned j=0;j<4;++j)assert(wet[i*4+j]==0.f);
        ++masks;
    }
    assert(movieTrackGain(0,1)==0 && movieTrackGain(-.1f,2)==0);
    assert(movieTrackGain(1.f,2)==14602 && movieTrackGain(1.f,1)==23166);
    assert(movieTrackGain(1.f,1)==movieTrackGain(100.f,1));
    std::printf("PASS %u masks, %u directional and diffuse cases, stereo, 5.1, 7.1, height, 22.2, Bink\n",masks,count);
}

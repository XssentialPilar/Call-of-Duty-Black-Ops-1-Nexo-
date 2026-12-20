#pragma once
#include <cstdint>
namespace bo1pad {
namespace signal {
using Tick=std::uint32_t;
// Differences are bounded to a few hundred milliseconds, even over tick wrap.
inline bool future(Tick end,Tick now){return std::int32_t(end-now)>0;}
struct Motors {
    unsigned short low=0,high=0;
    Tick end=0;
};
struct Mixer {
    enum Track { Damage, Action, Motion, Shake, LeftShot, RightShot, Tracks };
    Motors voice[Tracks]{}, sent{};
    bool running=false;
    void add(Track track,Tick now,unsigned short lo,unsigned short hi,Tick ms){
        voice[track]={lo,hi,now+ms};
    }
    // SDL replaces both motors on every call. Retain independent deadlines
    // and program a hardware timeout at the first possible change.
    template<class Send> void tick(Tick now,Send send) {
        Motors out{};
        for(auto &v:voice) {
            if(!v.low && !v.high)continue;
            if(!future(v.end,now)){v={};continue;}
            if((!out.low && !out.high) || future(out.end,v.end))out.end=v.end;
            if(out.low<v.low)out.low=v.low;
            if(out.high<v.high)out.high=v.high;
        }
        if(!out.low && !out.high) {
            if(running)send(0,0,0);
            sent={};running=false;return;
        }
        if(!running || out.low!=sent.low || out.high!=sent.high || out.end!=sent.end)
            send(out.low,out.high,out.end-now);
        sent=out;running=true;
    }
};
// Render one envelope per actual fire event. Never synthesize repeat shots.
struct Shot { unsigned short low,high; Tick duration; unsigned char force; };
inline Shot recoil(int cls,int mode,int interval,bool left,bool last,bool braced) {
    const bool burst=mode>=2 && mode<=4;
    const int cycle=interval<30?30:interval>1000?1000:interval;
    int energy=cls==3?43500:cls==6?48000:cls==1?36800:cls==2?24200:cls==4?27500:32200;
    if(mode==1)energy+=2200;
    if(last)energy+=1500;
    if(braced)energy=energy*9/10;
    int length=cycle*(burst?46:mode==1?68:57)/100;
    int limit=(cls==3 || cls==6)?118:mode==1?92:74;
    length=length<18?18:length>limit?limit:length;
    const int cross=energy*(cls==3 || cls==6?62:42)/100;
    const int force=energy/520+(burst?5:mode==1?12:0);
    return {static_cast<unsigned short>(left?energy:cross),
            static_cast<unsigned short>(left?cross:energy),Tick(length),
            static_cast<unsigned char>(force>108?108:force)};
}
struct Lamp {
    Tick hitEnd=0;
    bool hit=false;
    enum State { Off, Idle, Paused, Down, Impact, Critical, Normal } state=Off;
    unsigned color(int seat,int hp,bool damage,bool paused,bool foreground,Tick now) {
        if(!foreground || paused || hp<=0)hit=false;
        else if(damage){hit=true;hitEnd=now+260;}
        else if(hit && !future(hitEnd,now))hit=false;
        state=!foreground?Off:paused?Paused:hp<0?Idle:hp==0?Down:hit?Impact:hp<30?Critical:Normal;
        constexpr unsigned players[]={0x175dff,0xf05616,0x11c581,0xa044de};
        switch(state){
            case Off:return 0;
            case Idle:return 0x15518c;
            case Paused:return 0xe88516;
            case Down:return 0x480210;
            case Impact:return 0xff2420;
            case Critical:{
                const unsigned phase=(now/100u)%16u;
                return ((100u+18u*(phase<8u?phase:16u-phase))<<16)|0x0810u;
            }
            default:return players[seat&3];
        }
    }
};
}
}

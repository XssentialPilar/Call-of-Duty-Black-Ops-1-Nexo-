#ifdef NDEBUG
#error This test requires assertions
#endif
#include "../../engine/overlay/src/client/bo1_guest_keys.h"
#include "../../engine/overlay/src/ui/bo1_feedback.h"
#include <cassert>
#include <initializer_list>
#include <cstring>
#include <cstdio>
using namespace bo1guest;
unsigned parse(const char *p){return action(p,p+std::strcspn(p," \t;"));}
// Compare each channel against independent 64-bit deadlines while the
// production 32-bit clock wraps. Include stalls and multiple samples per tick.
static void stressFeedback() {
    using namespace bo1pad::signal;
    struct Voice { unsigned lo=0,hi=0; std::uint64_t expiry=0; };
    Voice expected[4][Mixer::Tracks]{}, output[4]{};
    Mixer pads[4]{};
    Lamp lamps[4]{};
    const unsigned colors[]={0x175dff,0xf05616,0x11c581,0xa044de};
    unsigned seed=17;
    auto randomValue=[&]() {seed=1664525u*seed+1013904223u;return seed>>8;};
    std::uint64_t now=0xfffff000ull;
    for(int step=0;step<10000;++step) {
        now+=step%137 ? randomValue()%9 : 420;
        int seat=randomValue()%4;
        auto track=static_cast<Mixer::Track>(randomValue()%Mixer::Tracks);
        unsigned short lo=randomValue()%65536,hi=1+randomValue()%65535;
        unsigned duration=1+randomValue()%260;
        pads[seat].add(track,Tick(now),lo,hi,duration);
        expected[seat][track]={lo,hi,now+duration};
        for(int k=0;k<4;++k) {
            unsigned calls=0;
            auto send=[&](unsigned low,unsigned high,unsigned ms) {
                ++calls;output[k]={low,high,now+ms};
            };
            pads[k].tick(Tick(now),send);
            pads[k].tick(Tick(now),send);
            assert(calls<=1);
            Voice target{};
            for(const auto &v:expected[k]) if(v.expiry>now) {
                if(v.lo>target.lo)target.lo=v.lo;
                if(v.hi>target.hi)target.hi=v.hi;
                if(!target.expiry || v.expiry<target.expiry)target.expiry=v.expiry;
            }
            assert(output[k].lo==target.lo && output[k].hi==target.hi);
            assert(!target.expiry || output[k].expiry==target.expiry);
            const bool hit=k==seat;
            assert(lamps[k].color(k,100,hit,false,true,Tick(now))==(hit?0xff2420:colors[k]));
            assert(lamps[k].color(k,100,false,false,false,Tick(now))==0);
        }
    }
    for(auto &pad:pads) {
        pad.tick(Tick(now+1000),[](unsigned lo,unsigned hi,unsigned ms){assert(!lo && !hi && !ms);});
        assert(!pad.running);
    }
}

int main() {
    stressFeedback();
    assert(parse("+actionslot 1")==first);
    assert(parse("+actionslot\t2 ;foo")==first*2);
    assert(parse("+ActionSlot 3")==first*4);
    assert(parse("+actionslot  4")==first*8);
    for(auto text:{"+actionslot","+actionslot 0","+actionslot 5","+actionslot 10",
                   "+actionslot 1foo","+actionslot 2 3","-actionslot 1","-scores","scores"})
        assert(!parse(text));
    assert(parse("+SCORES")==scores && parse("togglescores")==toggle);
    Controls a,b;
    assert(!a.update(first,first,true,true,false));
    assert(!b.update(0,0,true,true,true));
    assert(a.update(0,0,true,true,true)==first);
    assert(!a.update(first,0,true,true,true));
    assert(!a.update(first,first,true,true,false));
    assert(!a.update(first,0,false,true,true));
    assert(!a.update(0,0,true,true,true));
    assert(!a.update(scores,scores,true,false,true) && a.visible && !b.visible);
    assert(!a.update(scores|up|first,up|first,true,true,true) && a.visible);
    assert(!a.update(first,0,true,true,true) && !a.visible);
    assert(!b.update(toggle,toggle,true,true,true) && b.visible);
    assert(!b.update(0,0,true,true,true) && b.visible);
    assert(!b.update(toggle,toggle,true,true,true) && !b.visible);
    b.update(toggle,toggle,true,true,true);
    b.update(toggle,0,false,false,true);
    assert(!b.visible && !b.latched);
    using namespace bo1pad::signal;
    Mixer m;
    int calls=0;unsigned l=0,h=0,d=0;
    auto send=[&](unsigned lo,unsigned hi,unsigned ms){++calls;l=lo;h=hi;d=ms;};
    m.tick(0,send);assert(!calls);
    const Tick t=0xfffffff0u;
    m.add(Mixer::Damage,t,44000,25000,145);
    m.tick(t,send);assert(calls==1 && l==44000 && h==25000 && d==145);
    m.add(Mixer::Action,t+10,19500,33000,76);
    m.tick(t+10,send);assert(calls==2 && l==44000 && h==33000 && d==76);
    for(Tick i=11;i<86;i++)m.tick(t+i,send);
    assert(calls==2);
    m.tick(t+86,send);assert(calls==3 && l==44000 && h==25000 && d==59);
    m.tick(t+145,send);assert(calls==4 && !l && !h && !d);
    m.tick(t+150,send);assert(calls==4);
    Lamp lamp;
    assert(lamp.color(1,90,false,false,true,t)==0xf05616);
    assert(lamp.color(1,80,true,false,true,t)==0xff2420);
    assert(lamp.color(1,80,false,false,true,t+259)==0xff2420);
    assert(lamp.color(1,80,false,false,true,t+260)==0xf05616);
    assert(lamp.color(1,5,true,true,true,2)==0xe88516);
    assert(lamp.color(1,5,false,false,true,3)!=lamp.color(1,5,false,false,true,103));
    assert(lamp.color(2,0,true,false,true,4)==0x480210);
    assert(lamp.color(2,100,false,false,false,5)==0);
    assert(lamp.color(2,-1,true,false,true,6)==0x15518c);
    std::puts("PASS guest input, score isolation, motor deadlines, light states and clock wrap");
}

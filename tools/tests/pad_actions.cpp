// Compile independently, without launching BO1 or changing controller state.
#include "../../engine/overlay/src/win32/bo1_pad_edges.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace bo1pad::actions;

int main() {
    int presses=0, repeats=0, releases=0;
    Port ports[4]{};
    for(unsigned tick=0;tick<10002;++tick){
        for(auto &port:ports)for(unsigned i=0;i<16;++i){
            auto &b=port.buttons[i];
            const bool analog=i==4 || i==5;
            const bool navigation=i==0 || i==6 || i==7 || i>=12;
            float v=tick<=10000 ? 1.f : 0.f;
            auto e=b.sample(tick,Editor,v,analog,!tick,navigation,false);
            assert(e!=Pressure);
            if(e==Down)++presses;
            if(e==Repeat){assert(navigation && tick>=400 && tick%100==0);++repeats;}
            if(e==Up)++releases;
        }
    }
    assert(presses==64 && releases==64 && repeats==4*7*97);
    for(auto &port:ports) {
        for(auto &t:port.buttons) {
            // Hysteresis on the normalized trigger after its hardware deadzone.
            for(float v:{.02f,.04f,.14f})assert(t.sample(0,Menu,v,true,true,false,false)==None);
            assert(t.sample(1,Menu,.15f,true,false,false,false)==Down);
            for(float v:{.12f,.14f,.15f,.05f,.25f,.96f})assert(t.sample(2,Menu,v,true,false,false,false)==None);
            assert(t.sample(3,Menu,.04f,true,false,false,false)==Up);
            assert(t.sample(4,Menu,.0f,true,false,false,false)==None);
            // A held trigger can't fire when an editor closes or confirm when it opens.
            for(auto mode:{Play,Editor,Menu}){
                auto next=mode==Play ? Editor : Play;
                assert(t.sample(10,mode,1,true,true,false,false)==Down);
                assert(t.blockAxis(false,false)==(mode!=Play));
                assert(t.sample(11,mode,.5f,true,false,false,false)==(mode==Play?Pressure:None));
                assert(t.sample(12,next,1,true,false,false,false)==Up);
                assert(t.blockAxis(false,false));
                for(int i=0;i<500;++i)assert(t.sample(13+i,next,1,true,true,false,false)==None);
                assert(t.sample(600,next,0,true,false,false,false)==None);
                assert(!t.blockAxis(false,false));
            }
            // Focus restoration / port change with a button down.
            assert(t.sample(600,Editor,1,false,true,true,true)==None);
            assert(t.sample(2800,Editor,1,false,false,true,false)==None);
            assert(t.sample(2810,Editor,0,false,false,true,false)==None);
            // Timestamp wrap and a stalled frame never generate a burst.
            assert(t.sample(0xfffffff0u,Editor,1,false,true,true,false)==Down);
            assert(t.sample(383,Editor,1,false,false,true,false)==None);
            assert(t.sample(384,Editor,1,false,false,true,false)==Repeat);
            assert(t.sample(10000,Editor,1,false,false,true,false)==Repeat);
            assert(t.sample(10001,Editor,1,false,false,true,false)==None);
            assert(t.sample(10002,Editor,0,false,false,true,false)==Up);
        }
        port.neutral=true;
        float x=1,y=0;
        port.stick(x,y);
        assert(!x && !y && port.neutral);
        port.stick(x,y);
        assert(!port.neutral);
        x=.9f;
        port.stick(x,y);
        assert(x==.9f);
    }
    std::printf("PASS four ports / 640128 samples: %d downs, %d ups, %d scheduled repeats, no repeated Shift/Done. Focus, hysteresis, held transitions and clock wrap passed.\n",presses,releases,repeats);
}

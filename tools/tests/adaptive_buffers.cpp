
#include "../../engine/overlay/src/gfx_d3d/bo1_flow.h"
#include <cassert>
#include <cstdio>
#ifdef NDEBUG
#error Assertions required
#endif
int main(){
    using namespace bo1flow;
    assert(period(180)==5556 && period(60)==16667);
    const unsigned frame=period(180);
    const unsigned limit=budget(frame,10);
    assert(limit==555 && budget(frame,8)==694);
    Pressure p;
    for(int t=1;t<1000;++t){
        p.sample(limit,frame,t);
        assert(p.action(0,t,1000,false)==0);
    }
    assert(p.late==0);
    p.sample(limit+1,frame,1000);
    assert(p.action(0,1000,1000,false)==1);
    p.sample(800,frame,1100);
    p.sample(900,frame,1190);
    assert(p.action(1,1190,1000,false)==0);
    assert(p.action(1,1300,1000,false)==1);
    assert(p.action(2,1600,1000,false)==0);
    assert(p.action(2,4200,1000,false)==-1);
    assert(p.action(1,4210,1000,false)==-1);
    assert(p.action(0,4220,1000,false)==0);
    p.sample(5000,frame,5200);
    assert(p.action(0,5200,1000,true)==0);
    assert(p.action(0,5201,1000,false)==0);
    assert(p.action(1,5250,1000,true)==-1);
    Upload u;
    assert(u.step(100,frame)>4);
    assert(u.step(1200,frame)==1 && u.over==1);
    assert(u.step(20,frame)==1);
    for(int i=0;i<40;++i)u.step(10,frame);
    assert(u.estimate<100 && u.over==1);
    std::puts("Adaptive buffers OK: threshold, hysteresis, bounded growth, retirement, memory pressure and upload recovery");
}

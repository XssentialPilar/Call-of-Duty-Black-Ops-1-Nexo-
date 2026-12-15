#ifdef NDEBUG
#error Test requires assertions
#endif
#include "../../engine/overlay/src/gfx_d3d/bo1_d3d9_queries.h"
#include <cassert>
#include <cstdio>
int main(){
    bo1dx::Poll scene[bo1dx::count];
    int reads=0,flush=0,status=1;
    long long now=100;
    auto query=[&](bool force){++reads;if(force)++flush;return status;};
    auto clock=[&](){return now;};
    auto pending=[&](unsigned slot){return scene[slot].pending(query,clock,10);};
    assert(!pending(0) && !reads);
    scene[0].issue();
    assert(pending(0) && reads==2 && flush==1);
    for(int i=0;i<100;++i)assert(pending(0));
    assert(flush==1);
    now+=10;
    assert(pending(0) && flush==2);
    scene[bo1dx::composite].issue();
    assert(!pending(1) && pending(bo1dx::composite) && flush==3);
    status=0;
    assert(!pending(0));
    const int done=reads;
    assert(!pending(0) && reads==done);
    scene[0].issue();
    assert(scene[0].pending([&](bool){ scene[0].issue();return 0; },clock,10));
    status=1;
    assert(pending(0));
    status=-1;
    assert(!pending(0)); // device lost must not spin
    scene[0].issue();
    status=0;
    assert(!pending(0));
    assert(!pending(bo1dx::composite));
    std::puts("D3D9 events OK: independent buffers, delayed completion, bounded flush, reuse and device loss");
}

// Standalone, no D3D device, game data or engine required.
#include "../../engine/overlay/src/gfx_d3d/smaa/view_policy.h"
#include <climits>
#include <cstdio>

int main() {
    using namespace NexoSmaa;
    unsigned checks=0;
#define CHECK(x) do { ++checks; if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while (false)
    FrameOptions buffers[2]{};
    CHECK(buffers[0].slotAt(0,0)==-1);
    for (int q=0;q<=4;++q) {
        auto &a=buffers[0];
        a.begin(531,q,.25f);
        for (int i=0;i<4;++i) a.slots[i]=3-i;
        buffers[1].begin(532,4-q,.75f);
        for (unsigned i=0;i<4;++i) {
            CHECK(a.slotAt(531,i)==3-int(i));
            CHECK(a.effective(false)==q);
            CHECK(a.sharpness==.25f);
            CHECK(a.effective(true)==0);
            CHECK(buffers[1].slotAt(532,i)==-1);
        }
        CHECK(a.slotAt(532,0)==-1);
        CHECK(a.slotAt(531,4)==-1);
        a.begin(533,q,.5f);
        CHECK(a.slotAt(533,1)==-1);
    }
    buffers[0].begin(0,-1,2.f);
    CHECK(buffers[0].effective(false)==0 && buffers[0].sharpness==0);
    buffers[0].begin(0,5,-1.f);
    CHECK(buffers[0].effective(false)==0 && buffers[0].sharpness==0);

    int worlds[2]{};
    for (int slot=0;slot<4;++slot) {
        HistoryStamp h{10,1000,&worlds[0],slot,true};
        CHECK(h.reusable(11,1000,&worlds[0],slot,false));
        CHECK(h.reusable(11,1250,&worlds[0],slot,false));
        CHECK(!h.reusable(11,1251,&worlds[0],slot,false));
        CHECK(!h.reusable(11,999,&worlds[0],slot,false));
        CHECK(!h.reusable(10,1001,&worlds[0],slot,false));
        CHECK(!h.reusable(12,1001,&worlds[0],slot,false));
        CHECK(!h.reusable(11,1001,&worlds[0],slot,true));
        CHECK(!h.reusable(11,1001,&worlds[1],slot,false));
        CHECK(!h.reusable(11,1001,&worlds[0],slot^1,false));
        CHECK(!h.reusable(11,1001,&worlds[0],slot|8,false)); // killcam
        CHECK(!h.reusable(11,1001,&worlds[0],slot|(1<<4),false)); // followed player
        CHECK(!h.reusable(11,1001,&worlds[0],slot|(1<<12),false)); // another life
        CHECK(!h.stale(11,2,2));
        CHECK(h.stale(11,2,4));
        CHECK(h.stale(13,2,2));
        h.frame=UINT_MAX;
        h.time=UINT_MAX-4;
        CHECK(h.reusable(0,5,&worlds[0],slot,false));
        CHECK(!h.stale(0,4,4));
        h={};
        CHECK(!h.reusable(1,0,nullptr,-1,false));
    }
    std::printf("%u SMAA frame and temporal-history checks passed\n",checks);
}

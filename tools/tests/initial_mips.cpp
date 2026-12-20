// Build with clang++ -std=c++17 tools/tests/initial_mips.cpp
#include "../../engine/overlay/src/gfx_d3d/bo1_effects.h"
#include <cassert>
#include <initializer_list>
using namespace bo1fx;
int main() {
    const int sizes[]={349600,87456,21920,5536,1440,416,160,96};
    for(int fmt:{12,13}) {
        assert(initialBytes(349552,fmt,16,512,512,1,2,sizes,false)==21872);
        assert(initialBytes(349552,fmt,16,512,512,1,2,sizes,true)==349552);
        assert(initialBytes(349552,fmt,16,512,512,1,0,sizes,false)==349552);
        assert(initialBytes(349552,fmt,16,512,512,1,8,sizes,false)==349552);
        assert(initialBytes(349552,fmt,16,512,512,2,2,sizes,false)==349552);
        assert(initialBytes(349552,fmt,16,512,256,1,2,sizes,false)==349552);
        assert(initialBytes(349552,fmt,16,512,513,1,2,sizes,false)==349552);
        assert(initialBytes(349552,fmt,20,512,512,1,2,sizes,false)==349552);
        assert(initialBytes(349552,fmt,0,512,512,1,2,sizes,false)==349552);
        assert(initialBytes(4096,fmt,16,512,512,1,2,sizes,false)==4096);
    }
    int wide[]={174848,43776,11008,2816,768,256,128,96};
    assert(initialBytes(174800,13,16,512,256,1,1,wide,false)==43728);
    int dxt1[]={174824,43752,10984,0,0,0,0,0};
    assert(initialBytes(174776,11,16,512,512,1,2,dxt1,false)==10936);
    dxt1[2]--;
    assert(initialBytes(174776,11,16,512,512,1,2,dxt1,false)==174776);
    assert(initialBytes(174800,7,16,512,256,1,1,wide,false)==174800);
    assert(effect("fxt_exp_glow")==Blast && effect("fxt_fire_anim_lick")==Blast);
    assert(effect("blood_spatter01_nml")==Blood);
    assert(effect("~-gimpact_concrete01_col#0")==Impact);
    assert(effect("fxt_debris_plume_smoke")==Particles);
    assert(effect("crossbow_explosive_icon")==Other && effect(nullptr)==Other);
}

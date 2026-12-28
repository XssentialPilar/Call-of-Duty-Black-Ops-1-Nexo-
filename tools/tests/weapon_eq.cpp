#include "../../engine/overlay/src/sound/bo1_weapon_eq.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace NexoShots;
static void check(bool ok){if(!ok)std::abort();}
static double measure(Role r,double hz){
    Filter f;
    f.reset(r);
    std::array<float,960> block{};
    double input=0,output=0;
    for(unsigned t=0;t<200;t++){
        for(unsigned j=0;j<480;j++){
            block[j]=float(.25*std::sin(6.283185307179586*hz*(480*t+j)/48000.));
            if(t>=100)input+=double(block[j])*block[j];
        }
        f.process(block.data(),2,480,48000);
        for(unsigned j=0;j<480;j++){
            check(block[480+j]==0 && std::isfinite(block[j]));
            if(t>=100)output+=double(block[j])*block[j];
        }
    }
    // No state from a previous gunshot should leak into a new alias.
    f.reset(Role::world);block.fill(0);f.process(block.data(),2,480,48000);
    for(float x:block)check(x==0);
    block[0]=.25f;
    f.process(block.data(),1,480,44100);check(block[0]==.25f && block[1]==0);
    return 10.*std::log10(output/input);
}
int main(){
    for(Role r:{Role::none,Role::local,Role::world,Role::shared}){
        double sub=measure(r,54),bass=measure(r,112),box=measure(r,305),high=measure(r,5000);
        std::printf("role=%d 54=%+.3f 112=%+.3f 305=%+.3f 5k=%+.3f dB\n",int(r),sub,bass,box,high);
        if(r==Role::none)check(!sub && !bass && !box && !high);
        else check(sub>.8 && sub<2.4 && bass>.8 && bass<2.4 && box<-.4 && std::abs(high)<.01);
    }
    check(measure(Role::local,54)>measure(Role::world,54));
    return 0;
}

#ifdef NDEBUG
#error Run with assertions enabled
#endif
#include "../../engine/overlay/src/ui/bo1_feedback.h"
#include "../../engine/overlay/src/client/bo1_survivors.h"
#include "../../engine/overlay/src/gfx_d3d/bo1_stream_window.h"
#include "../../engine/overlay/src/server_mp/bo1_tactics.h"
#include <cassert>
#include <initializer_list>
#include <cstring>
#include <cstdio>

int main(){
    using namespace bo1pad::signal;
    using namespace Survivors;
    assert(!strcmp(roleName("c_jap_takeo_body"),"Takeo Masaki"));
    assert(!strcmp(roleName("c_usa_pent_nixon_fb_zt"),"Richard Nixon"));
    assert(!strcmp(roleName("c_usa_pent_mcnamara_fb_zt"),"Robert McNamara"));
    assert(!strcmp(roleName("c_rus_nikolai_body"),"Nikolai Belinski"));
    assert(!strcmp(roleName("c_ger_richtofen_body"),"Edward Richtofen"));
    assert(!roleName("") && !roleName(nullptr) && !roleName("c_usa_unknown"));
    float eye[]={0,0,60},target[]={120,0,40},peer[]={60,0,0};
    assert(crosses(eye,target,peer,65) && !crosses(eye,target,peer,20));
    peer[1]=30;assert(!crosses(eye,target,peer,65));
    peer[0]=200;peer[1]=0;assert(!crosses(eye,target,peer,65));
    for(int level=0;level<4;++level){
        assert(knife(49*49,.99f,100,100,150,1,true,level));
        assert(!knife(49*49,.99f,100,151,150,1,true,level));
        assert(!knife(43*43,.99f,100,90,150,2,true,level));
        assert(!knife(43*43,.99f,15,90,150,1,true,level));
        assert(!knife(56*56,.99f,100,90,150,1,true,level));
        assert(!knife(40*40,.69f,100,90,150,1,true,level));
        assert(knife(40*40,.98f,100,450,150,1,false,level));
        assert(!canShoot(20000,1,true,true,900,level));
        assert(!canShoot(20000,1,false,false,900,level));
        assert(!canShoot(20000,1,true,false,89,level));
        assert(canShoot(20000,1,true,false,420-110*level,level));
        assert(!canShoot(20000,.78f,true,false,900,level));
        assert(threatCost(45000,45000,45000,1,false,level)>threatCost(45000,45000,45000,0,false,level));
        assert(threatCost(45000,45000,100,2,false,level)<threatCost(45000,45000,45000,0,false,level));
    }
    assert(!canShoot(20000,1,true,false,90,0) && canShoot(20000,1,true,false,90,3));
    puts("PASS survivor names, melee, shot timing, cover, line of fire");
    const char *skill[]={"easy","normal","hard","fu"};
    for(int i=0;i<4;++i)assert(!strcmp(Survivors::difficulty(i),skill[i]));
    assert(!strcmp(Survivors::difficulty(4),"normal"));
    for(int c=0;c<13;++c)for(int m=0;m<7;++m)for(int cycle:{0,30,60,95,155,310,500,1200}){
        Shot r=recoil(c,m,cycle,false,false,false), l=recoil(c,m,cycle,true,false,false);
        assert(r.low==l.high && r.high==l.low && r.high>r.low);
        assert(r.duration>=18 && r.duration<=118 && (!cycle || r.duration<unsigned(cycle)));
        assert(r.force>0 && r.force<=108 && r.force==l.force);
        assert(recoil(c,m,cycle,false,false,true).high<r.high);
        assert(recoil(c,m,cycle,false,true,false).high>r.high);
    }
    Mixer mix;
    const Tick t=0xfffffff8;
    auto a=recoil(4,1,150,true,false,false), b=recoil(2,0,62,false,false,false);
    mix.add(Mixer::LeftShot,t,a.low,a.high,a.duration);
    mix.add(Mixer::RightShot,t,b.low,b.high,b.duration);
    int calls=0;
    const auto send=[&](unsigned short lo,unsigned short hi,Tick ms){
        if(calls==0)assert(lo==a.low && hi==b.high && ms==b.duration);
        if(calls==1)assert(lo==a.low && hi==a.high && ms==a.duration-b.duration);
        if(calls==2)assert(!lo && !hi && !ms);
        ++calls;
    };
    mix.tick(t,send);mix.tick(t+1,send);
    mix.tick(t+b.duration,send);mix.tick(t+a.duration,send);
    assert(calls==3 && !mix.running);
    for(int n=1;n<=4;++n){
        BO1StreamWindow w;w.begin(n,10000,true);
        assert(w.limit==1 && w.full(1,10,1) && !w.full(0,0,20000000));
        w.begin(n,10000,false);
        assert(w.distance(0)==0 && w.full(w.limit,0,1) && w.full(1,w.bytes,1));
    }
    puts("PASS 728 weapon combinations, left/right overlap, expiry, four skills, stream limits");
}

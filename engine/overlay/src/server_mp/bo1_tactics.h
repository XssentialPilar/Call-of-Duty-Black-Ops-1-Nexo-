#pragma once
#include <cstring>

namespace Survivors {
// Costs use squared game units. Stay on the current target unless a more
// urgent threat appears. A nearby attacker overrides squad distribution.
inline float threatCost(float d,float toLeader,float toPatient,int assigned,bool current,int rank){
    float cost=d;
    if(d<95*95)return cost*.22f;
    if(toPatient<160*160)cost*=.25f;
    else if(toLeader<175*175)cost*=.55f;
    else cost*=1.f+assigned*(.30f+.48f*rank);
    if(current)cost*=.68f;
    return cost;
}
inline bool knife(float d,float aim,int hp,int enemyHp,int damage,int crowd,bool loaded,int rank){
    if(d>54*54 || aim<.77f || hp<=1 || enemyHp<=0 || crowd>1)return false;
    if(!loaded)return d<48*48;
    if(hp<40 || damage<=0 || enemyHp>damage)return false;
    return aim>=.90f-.035f*rank;
}
inline bool canShoot(float d,float aim,bool visual,bool blocked,int elapsed,int rank){
    if(!visual || blocked || elapsed<420-110*rank)return false;
    const float reach=510.f+rank*175.f;
    if(d>reach*reach)return false;
    return aim>=(d<90*90?.84f:d<250*250?.966f:.989f);
}
// Segment, not an infinite ray. A teammate behind the target cannot block it.
inline bool crosses(const float *from,const float *to,const float *ally,float height){
    float delta[3],t=0,length=0;
    for(int i=0;i<3;++i){
        delta[i]=to[i]-from[i];t+=delta[i]*(ally[i]-from[i]);length+=delta[i]*delta[i];
    }
    if(t<=0 || t>=length)return false;
    t/=length;
    float x=from[0]+delta[0]*t-ally[0],y=from[1]+delta[1]*t-ally[1];
    float z=from[2]+delta[2]*t-ally[2];
    return x*x+y*y<15*15 && z>=-2.f && z<=height+2.f;
}
inline const char *roleName(const char *model){
    if(!model || !*model)return nullptr;
    // Match the model chosen by the map. The slot and the costume are not IDs.
    static const struct {const char *token,*name;} cast[]={
        {"dempsey","Tank Dempsey"},{"nikolai","Nikolai Belinski"},
        {"takeo","Takeo Masaki"},{"richtof","Edward Richtofen"},
        {"kennedy","John F. Kennedy"},{"jfk","John F. Kennedy"},{"castro","Fidel Castro"},
        {"mcnamara","Robert McNamara"},{"nixon","Richard Nixon"},
        {"gellar","Sarah Michelle Gellar"},{"trejo","Danny Trejo"},
        {"rooker","Michael Rooker"},{"englund","Robert Englund"}
    };
    for(const auto &part:cast)if(std::strstr(model,part.token))return part.name;
    return nullptr;
}
}

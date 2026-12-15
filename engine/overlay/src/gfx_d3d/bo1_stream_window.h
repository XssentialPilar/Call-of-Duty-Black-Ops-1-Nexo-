#pragma once
// Immutable from the first enqueue until the sort fence of this query.
// Distances are world units squared; ordinary rendering and HUD are unaffected.
struct BO1StreamWindow {
    unsigned views=0,limit=10,bytes=0;
    float radiusScale=1,invRange=0,extra=0;
    void begin(unsigned players,float maxSq,bool constrained) {
        views=players;
        radiusScale=players==2 ? .92f : players==3 ? .88f : players==4 ? .84f : 1.f;
        const float radiusSq=maxSq*radiusScale*radiusScale;
        invRange=radiusSq>1 ? 1.f/radiusSq : 0.f;
        extra=1.f/(radiusScale*radiusScale)-1.f;
        limit=!players ? 10 : constrained ? 1 : players==1 ? 5 : players==2 ? 4 : 3;
        bytes=!players ? 0 : constrained ? 1024*1024 : players>2 ? 3*1024*1024 : 5*1024*1024;
    }
    float radiusSquared(float radiusSq) const {
        return radiusSq*radiusScale*radiusScale;
    }
    float distance(float squared) const {
        if(extra==0.f || squared*invRange<=.0625f)return squared;
        const float u=(squared*invRange-.0625f)*(1.f/.9375f);
        const float t=u<1.f?u:1.f;
        return squared*(1.f+extra*t*t*(3.f-2.f*t));
    }
    bool full(unsigned issued,unsigned long long total,unsigned next) const {
        // Always allow one large texture. Outstanding I/O completes normally.
        return issued>=limit || (issued && bytes && total+next>bytes);
    }
};

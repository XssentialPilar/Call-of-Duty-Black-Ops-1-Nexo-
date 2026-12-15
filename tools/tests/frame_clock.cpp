#ifdef NDEBUG
#error Test requires assertions
#endif
#include "../../engine/overlay/src/qcommon/bo1_frame_clock.h"
#include <cassert>
#include <cstdio>
int main(){
    const int rates[]={24,30,40,45,50,59,60,75,90,100,120,144,165,180,240,360,480,540,1000};
    const long long clocks[]={3579545,10000000,14318180,2499987654LL};
    for(long long f:clocks)for(int rate:rates)for(int m=0;m<2;++m){
        const bool sync=m!=0;
        BO1Cadence p;
        long long t=7000000000000LL;
        const auto start=t,step=f/rate;
        assert(!p.remaining(t,f,rate,sync));
        for(int i=1;i<=rate*60;++i){
            p.advance(t,f,rate,sync);
            assert(p.deadline==start+i*f/rate);
            assert(p.remaining(t,f,rate,sync)>=step);
            assert(!p.remaining(t,f,rate,!sync));
            assert(!p.remaining(t,f,rate+1,sync));
            t=p.deadline;
        }
        assert(t-start==60*f);
        const auto late=t+547*f/1000;
        assert(!p.remaining(late,f,rate,sync));
        p.advance(late,f,rate,sync);
        assert(p.deadline==late+step);
        assert(!p.remaining(start,f,rate,sync));
        p.advance(start,f,rate,sync);
        assert(p.deadline==start+step);
        p.advance(start,f,0,false);
        assert(!p.remaining(start,f,0,false));
        p.advance(t,f,rate,sync);
        assert(bool(p.remaining(p.deadline-step/20,f,rate,sync))==!sync);
        assert(!p.remaining(p.deadline,f,rate,sync));
    }
#ifdef _WIN32
    const auto& q=BO1Clock::get();
    assert(q.hz>0);
    assert(q.millis(q.origin+q.hz)==1000u);
    assert(q.millis(q.origin+q.hz*86400)==86400000u);
    assert(unsigned(3u-0xfffffffeu)==5);
#endif
    std::puts("Clock OK: 19 rates x 4 frequencies x 2 modes, 60 s each, plus stalls and transitions");
}

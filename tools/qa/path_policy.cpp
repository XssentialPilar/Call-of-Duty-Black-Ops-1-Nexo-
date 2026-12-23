// Deterministic decisions using production code. No transport, sleep or wall clock.
#include "bo1_path_policy.h"
#include <cstdio>
#include <cstdlib>

using namespace NexoLan::Ice::Paths;
static void check(bool ok,const char *what){
    if(!ok){std::fprintf(stderr,"FAIL %s\n",what);std::exit(1);}
}

static void sample(Quality &q,Time t,unsigned rtt){
    const ID id=q.lastReply+1;
    q.ping(id,t-rtt,45);
    check(q.pong(id,t),"valid sample");
}
static void ready(Policy &p,Path path,unsigned rtt,Time t){
    p.available[path]=true;
    for(int i=5;i>=0;--i)sample(p.q[path],t-125*i,rtt);
}
static void start(Policy &p,Path path,Time t){
    p.select(path,t);
    p.enabled=true;
}
int main(){
    constexpr Time epoch=0x100000000ull+9000;
    {
        Quality q;
        check(!q.pong(1,epoch) && !q.warm(epoch,Primary),"unsolicited pong");
        q.ping(1,epoch,80);
        check(!q.pong(1,epoch-1) && q.pong(1,epoch+30),"monotonic clock");
        check(!q.pong(1,epoch+31) && !q.warm(epoch+31,Primary),"one reply or a replay");
        q.ping(2,epoch+40,80);q.ping(3,epoch+50,80);
        check(q.pong(3,epoch+80) && !q.pong(2,epoch+81),"out of order");
        q.expire(epoch+500);
        check(!q.misses && q.warm(epoch+500,Primary),"reordering is not loss");
        q.ping(4,epoch+510,80);
        check(!q.pong(4,epoch+3000),"stale reply");
        q.expire(epoch+3000);
        check(q.misses==1 && !q.warm(epoch+3000,Primary),"expired probe");
        Quality wrap;
        wrap.ping(0xffffffff,epoch,50);
        check(wrap.pong(0xffffffff,epoch+20),"before serial wrap");
        sample(q,epoch+3100,10);
        wrap.ping(1,epoch+45,50);
        check(wrap.pong(1,epoch+65),"after serial wrap");
        wrap.sent(12,epoch+80);wrap.ack(13,epoch+90);
        check(!wrap.delivery,"unmatched delivery");
        wrap.ack(12,epoch+110);wrap.ack(12,epoch+115);
        check(wrap.delivery==epoch+80,"single-use delivery evidence");
        wrap.sent(20,epoch+90);wrap.ack(20,epoch+3000);
        check(wrap.delivery==epoch+80,"delayed data cannot reset liveness");
    }
    {
        Quality q;
        for(int i=0;i<6;++i)sample(q,epoch+50*i,15);
        sample(q,epoch+500,180);
        check(q.rtt==15,"one slow reply cannot skew the median");
        sample(q,epoch+700,180);
        sample(q,epoch+900,180);
        check(q.rtt==180,"sustained latency is reflected promptly");
        sample(q,epoch+1000,20);sample(q,epoch+1100,20);sample(q,epoch+1200,20);
        check(q.rtt==20,"three stable replies recover the median");
        Quality slow;
        sample(slow,epoch,15);
        slow.ping(2,epoch+50,45);slow.ping(3,epoch+100,45);slow.ping(4,epoch+145,45);
        slow.expire(epoch+350);
        check(slow.misses==2 && !slow.pong(4,epoch+440),"no extension of an old deadline");
        slow.expire(epoch+450);
        slow.ping(5,epoch+500,85);
        check(slow.pong(5,epoch+850) && !slow.warm(epoch+850,Alternate),"relearn a much slower path");
        sample(slow,epoch+1250,350);
        check(slow.warm(epoch+1250,Alternate) && slow.rtt==350,"slower path recovered");
    }
    {
        Policy p;
        p.available[Primary]=p.available[Alternate]=p.available[Web]=true;
        check(p.best(epoch,None)==None,"socket alone is not a path");
        ready(p,Primary,39,epoch);
        ready(p,Alternate,35,epoch);
        p.q[Alternate].turn=true;
        ready(p,Web,16,epoch);
        check(p.best(epoch,None)==Primary,"direct preferred for near tie");
        start(p,Primary,epoch);
        check(p.protect(epoch+20)==None,"no gratuitous copy");
        check(p.protect(epoch+125)==Alternate && p.active==Primary,"overlap before route loss");
        p.evaluate(epoch+280);
        check(p.active==Alternate && p.switches==1,"fast switch on loss");
        p.available[Primary]=false;
        p.available[Alternate]=false;
        p.evaluate(epoch+281);
        check(p.active==Web,"socket failure uses verified fallback immediately");
        p.available[Web]=false;
        p.evaluate(epoch+450);
        check(!p.healthy(Web,epoch+450) && p.best(epoch+450,None)==None,"complete outage");
        p.available[Primary]=true;p.q[Primary]={};
        sample(p.q[Primary],epoch+520,21);
        p.evaluate(epoch+520);
        check(p.active==Web,"late single reply");
        sample(p.q[Primary],epoch+620,20);
        p.evaluate(epoch+620);
        check(p.active==Primary && p.switches==3,"direct recovery");
    }
    {
        Policy p;
        ready(p,Primary,71,epoch);ready(p,Alternate,62,epoch);
        p.q[Alternate].turn=true;
        start(p,Primary,epoch);
        for(Time t=epoch+50;t<=epoch+10000;t+=50){
            sample(p.q[Primary],t,71);
            sample(p.q[Alternate],t,(t/50)%2?57:73);
            p.evaluate(t);
        }
        check(!p.switches && p.active==Primary,"no flapping during small ping changes");
        for(Time t=epoch+10050;t<=epoch+13000;t+=50){
            sample(p.q[Primary],t,(t/50)%2?230:115);
            sample(p.q[Alternate],t,42);
            p.evaluate(t);
        }
        check(p.switches==1 && p.active==Alternate,"sustained improvement");
        for(Time t=epoch+13050;t<=epoch+18000;t+=50){
            sample(p.q[Primary],t,32);
            sample(p.q[Alternate],t,42);
            p.evaluate(t);
        }
        check(p.switches==2 && p.active==Primary,"recovery requires multiple good samples");
    }
    {
        Policy p;
        ready(p,Primary,240,epoch);ready(p,Web,300,epoch);
        start(p,Primary,epoch);
        check(p.healthy(Primary,epoch+400),"long RTT grace");
        sample(p.q[Primary],epoch+450,245);
        p.evaluate(epoch+450);
        check(!p.switches,"one delayed sample");
        p.q[Primary].ping(90,epoch+470,80);
        p.q[Primary].sent(202,epoch+500);
        p.q[Primary].ack(202,epoch+690);
        p.q[Primary].expire(epoch+1400);
        check(!p.q[Primary].misses,"independent data evidence");
    }
    std::puts("PASS per-player policy, loss, latency, jitter, replay, wrap, outage and recovery");
}

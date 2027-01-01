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
    unsigned char cmd[16]={1,0,0,0,7,0,1};
    check(!staleInput(cmd,16,499,500,true,true,false),"fresh commands survive");
    check(staleInput(cmd,16,500,500,true,true,false),"host drops stale input");
    check(!staleInput(cmd,16,1500,500,true,false,false),"handshake survives");
    check(!staleInput(cmd,16,1500,500,true,true,true),"lobby survives");
    check(!staleInput(cmd,16,1500,500,false,true,false),"server snapshots survive");
    check(!staleInput(cmd,6,1500,500,true,true,false),"empty header survives");
    cmd[3]=0x80;
    check(!staleInput(cmd,16,1500,500,true,true,false),"fragment survives");
    cmd[3]=0xff;
    check(!staleInput(cmd,16,1500,500,true,true,false),"connectionless survives");
    constexpr Time epoch=0x100000000ull+9000;
    {
        Policy p;
        p.available[Primary]=p.available[Web]=true;
        auto &udp=p.q[Primary];
        udp.ping(1,epoch,p.interval(Primary,epoch));
        check(udp.pong(1,epoch+20),"fast first response");
        p.answered(Primary);
        check(udp.next==epoch+45 && p.initial(epoch+20)==None,"expedite existing second check only");
        udp.ping(2,udp.next,p.interval(Primary,udp.next));
        check(udp.pong(2,epoch+65),"second direct response");
        p.answered(Primary);
        check(p.initial(epoch+65)==Primary && udp.rtt==20,"two actual replies for nomination");
        start(p,Primary,epoch+65);
        check(udp.next==epoch+90,"nomination respects last transmission");
        auto &web=p.q[Web];
        web.ping(1,epoch,170);
        check(web.pong(1,epoch+30),"first Web response");
        p.answered(Web);
        check(web.next==epoch+170,"never speed up relay probes");
        Quality inFlight;
        inFlight.ping(1,epoch,85);inFlight.ping(2,epoch+85,85);
        check(inFlight.pong(1,epoch+98),"late first reply");
        p.q[Alternate]=inFlight;p.answered(Alternate);
        check(p.q[Alternate].next==epoch+170,"do not solicit a third while second is pending");
    }
    {
        Policy p;
        p.available[Primary]=p.available[Web]=true;
        auto &udp=p.q[Primary];
        auto &web=p.q[Web];
        web.ping(1,epoch,170);
        check(web.pong(1,epoch+50),"first relay response");
        web.ping(2,epoch+170,170);
        check(web.pong(2,epoch+220),"confirmed relay");
        check(p.initial(epoch+220)==Web,"a silent direct socket cannot delay the verified relay");
        udp.ping(1,epoch+190,85);
        check(udp.pong(1,epoch+210),"first faster UDP response");
        p.answered(Primary);
        check(p.initial(epoch+220)==None,"allow faster UDP its second reply");
        check(p.initial(epoch+345)==Web,"bounded wait if UDP goes silent");
    }
    {
        Policy p;
        ready(p,Alternate,165,epoch);
        p.q[Alternate].turn=true;
        start(p,Alternate,epoch);
        ready(p,Primary,30,epoch);
        p.evaluate(epoch);
        for(unsigned i=1;i<=3;++i){
            sample(p.q[Alternate],epoch+i*100,165);
            p.evaluate(epoch+i*100);
        }
        check(p.active==Alternate,"elapsed time cannot promote old replies");
        sample(p.q[Primary],epoch+320,30);
        p.evaluate(epoch+320);
        check(p.active==Primary && p.switches==1,"fresh direct route wins a clear measured gain");
    }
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
        check(p.protect(epoch+90)==None,"one delayed fast probe does not duplicate the stream");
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
    {
        // A short outage on the direct path used to promote the same dead
        // socket repeatedly using only the probes from before the outage.
        Policy p;
        ready(p,Primary,20,epoch);ready(p,Web,110,epoch);
        start(p,Primary,epoch);
        p.q[Primary].ping(7,epoch+120,45);
        sample(p.q[Web],epoch+250,110);
        p.evaluate(epoch+250);
        check(p.active==Web,"switch to working fallback");
        check(p.protect(epoch+251)==None,"no duplicate stream to failed path");
        check(!p.q[Primary].pong(7,epoch+260),"old reply cannot revalidate abandoned path");
        for(Time i=1;i<=8;++i){
            const auto t=epoch+250+100*i;
            sample(p.q[Web],t,110);
            p.evaluate(t);
            check(p.active==Web && p.switches==1,"no bounce on stale probes");
        }
        for(Time i=1;i<=4;++i){
            const auto t=epoch+1050+100*i;
            sample(p.q[Web],t,110);
            sample(p.q[Primary],t,20);
            p.evaluate(t);
        }
        check(p.active==Primary && p.switches==2,"fresh probes restore direct path");
    }
    {
        Policy p;
        ready(p,Web,180,epoch);ready(p,Primary,20,epoch);
        start(p,Web,epoch);
        p.evaluate(epoch+10);
        sample(p.q[Web],epoch+125,180);
        p.evaluate(epoch+125);
        check(p.active==Web,"old challenger data cannot prove improvement");
        sample(p.q[Primary],epoch+160,20);
        p.evaluate(epoch+160);
        check(p.active==Primary,"new reply confirms improvement");
        check(p.protect(epoch+161)==Web,"brief overlap with healthy former path");
        p.q[Web]={};
        check(p.protect(epoch+162)==None,"no overlap with reconnected but unverified socket");
    }
    {
        Quality q;
        sample(q,epoch,80);sample(q,epoch+60,80);
        q.ping(3,epoch+100,45);q.ping(4,epoch+150,45);
        q.ping(5,epoch+200,45);q.ping(6,epoch+250,45);
        check(q.pong(5,epoch+280) && q.pong(6,epoch+330),"valid newer replies");
        q.expire(epoch+500);
        check(q.loss && !q.misses && q.warm(epoch+500,Primary),"old losses cannot invalidate new replies");
        for(ID i=0;i<60;++i)q.sent(81+i,epoch+600+i*4);
        q.sent(81+256,epoch+838);
        q.ack(81,epoch+840);
        check(q.delivery==epoch+600,"delivery survives high-rate record stream");
        q.received(0xffffffff,epoch+850);
        q.received(55,epoch+858);
        q.received(1,epoch+860);
        q.received(0xfffffffe,epoch+855);
        check(q.lastReceived==1 && q.lastData==epoch+860,"late processing cannot roll echo back");
    }
    {
        Policy p;
        ready(p,Primary,30,epoch);ready(p,Web,160,epoch-500);
        start(p,Primary,epoch);
        auto &q=p.q[Primary];
        q.ping(7,epoch+10,45);q.ping(8,epoch+60,45);
        const Time resumed=epoch+550;
        p.resume(resumed);
        q.expire(resumed);
        p.evaluate(resumed);
        check(!q.misses && !q.loss && q.last==epoch && q.next<=resumed,"local pause does not invent samples or loss");
        check(p.active==Primary && p.protect(resumed)==None,"map load does not switch to older Web sample");
        p.resume(resumed+300);
        p.evaluate(resumed+300);
        check(p.active==Web,"repeated stalls do not extend old delivery proof forever");
    }
    std::puts("PASS per-player policy, loss, latency, jitter, replay, wrap, outage and recovery");
}

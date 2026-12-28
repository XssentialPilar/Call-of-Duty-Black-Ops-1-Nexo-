// Deterministic equivalence and CPU microbenchmarks. No game, GPU or network.
#ifdef NDEBUG
#error Keep assertions enabled
#endif
#include "../../engine/overlay/src/gfx_d3d/bo1_stream_walk.h"
#include "../../engine/overlay/src/client/bo1_path_policy.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <limits>
#include <memory>
#include <vector>

namespace {
using namespace NexoLan::Ice::Paths;
using Clock=std::chrono::steady_clock;
struct Query {
    unsigned models[128]{},prevent[128]{},images[288]{};
    float importance[4096]{};
};
unsigned seed=0x426f31u;
unsigned nextValue(){
    seed=1664525u*seed+1013904223u;
    return seed>>8;
}
void make(Query &q,unsigned density){
    q={};
    for(unsigned i=0;i<9216;++i){
        const auto bit=1u<<(i&31);
        if(nextValue()%100<density)q.images[i/32]|=bit;
        if(i>=4096)continue;
        if(nextValue()%100<density/4)q.models[i/32]|=bit;
        if(nextValue()%100<density)q.importance[i]=float(i+1);
        if(nextValue()%100<3)q.prevent[i/32]|=bit;
    }
}
template<bool optimized,class Visit>
void walk(const Query &q,Visit visit){
    if constexpr(optimized){
        BO1StreamWalk::marked<4096>(q.models,visit);
        BO1StreamWalk::materials(q.importance,q.prevent,[&](unsigned i){visit(4096+i);});
    }else{
        for(unsigned i=0;i<4096;++i)if(q.models[i/32]&(1u<<(i&31)))visit(i);
        for(unsigned i=0;i<4096;++i)if(q.importance[i]!=0.0 && !(q.prevent[i/32]&(1u<<(i&31))))
            visit(4096+i);
    }
}
void checkQuery(const Query &q){
    std::vector<unsigned> expected,actual;
    walk<false>(q,[&](unsigned i){expected.push_back(i);});
    walk<true>(q,[&](unsigned i){actual.push_back(i);});
    for(unsigned i=0;i<9216;++i)if(q.images[i/32]&(1u<<(i&31)))expected.push_back(8192+i);
    BO1StreamWalk::marked<9216>(q.images,[&](unsigned i){actual.push_back(8192+i);});
    assert(expected==actual);
}
// Same search domain, callback order and checksum on both paths.
template<bool optimized>
unsigned render(const Query &q){
    unsigned result=1;
    walk<optimized>(q,[&](unsigned i){result=result*33u+i;});
    return result;
}

void before(Quality &q,Time now){
    for(auto &s:q.checks)if(s.id && now-s.stamp>s.deadline){
        if(!q.delivery || q.delivery<s.stamp){
            q.loss=(7*q.loss+1004)/8;
            if(Quality::newer(s.id,q.lastReply) && ++q.misses>=2)q.success=0;
        }
        s={};
    }
}
struct Room {
    std::array<Quality,17*count> lanes{};
    template<bool optimized>
    unsigned tick(unsigned frame){
        const Time now=0x100000000ULL+10*frame;
        unsigned result=0;
        for(unsigned i=0;i<lanes.size();++i){
            auto &q=lanes[i];
            if constexpr(optimized)q.expire(now);
            else before(q,now);
            const unsigned delay=20+(i%3)*40;
            if(q.lastProbe && now-q.lastPing==delay && (q.lastProbe+i)%13)
                q.pong(q.lastProbe,now);
            if(now>=q.next){
                const unsigned interval=i%3==0?45:i%3==1?260:850;
                const ID id=q.lastProbe+1;
                if constexpr(optimized)q.ping(id,now,interval);
                else{
                    if(!q.first)q.first=now;
                    q.lastProbe=id;q.lastPing=now;
                    q.checks[id%q.checks.size()]={id,now,q.budget()};
                    q.next=now+interval;
                }
            }
            result=result*31u+q.loss+q.success+q.misses;
        }
        return result;
    }
};
void checkProbes(){
    Quality q;
    q.ping(1,1000,85); // cold deadline 2800
    q.last=1001;q.rtt=15;
    q.ping(2,1100,85); // shorter, earlier deadline 1340
    q.expire(1340);assert(!q.misses);
    q.expire(1341);assert(q.misses==1 && q.firstExpiry==2800);
    q.expire(2801);assert(q.misses==2 && !q.firstExpiry);
    q.ping(3,3000,85);q.clearChecks();q.expire(8000);
    assert(q.misses==2 && !q.firstExpiry);
    static Room a,b;
    for(unsigned i=0;i<5000;++i)assert(a.tick<false>(i)==b.tick<true>(i));
}
volatile unsigned sink=0;
template<class Run>
double measure(Run run,unsigned reps){
    unsigned checksum=0;
    const auto start=Clock::now();
    for(unsigned i=0;i<reps;++i)checksum+=run(i);
    const auto end=Clock::now();
    sink=checksum;
    return std::chrono::duration<double,std::micro>(end-start).count()/reps;
}
template<class Older,class Newer>
void report(const char *name,Older oldRun,Newer newRun){
    std::array<double,7> a{},b{};
    for(unsigned i=0;i<a.size();++i){
        if(i&1){b[i]=newRun();a[i]=oldRun();}
        else{a[i]=oldRun();b[i]=newRun();}
    }
    std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());
    std::printf("%s (median us/pass): %.3f -> %.3f\n",name,a[3],b[3]);
}
}
int main(){
    static Query cases[8];
    auto &edge=cases[0];
    checkQuery(edge);
    edge.importance[0]=-0.f;
    edge.importance[1]=std::numeric_limits<float>::quiet_NaN();
    edge.importance[31]=std::numeric_limits<float>::infinity();
    edge.importance[4095]=-1.f;
    edge.models[127]=edge.images[287]=1u<<31;
    checkQuery(edge);
    for(unsigned d=0;d<=100;++d){make(edge,d);checkQuery(edge);}
    checkProbes();
    std::puts("PASS ordered asset selection and probe expiration equivalence");
    for(unsigned d:{12u,72u}){
        for(auto &q:cases)make(q,d);
        report(d==12?"Streaming selection (12% materials)":"Streaming selection (72% materials)",
               []{return measure([](unsigned i){return render<false>(cases[i%8]);},2000);},
               []{return measure([](unsigned i){return render<true>(cases[i%8]);},2000);});
    }
    report("Probe maintenance (17 peers, 3 paths)",
           []{auto room=std::make_unique<Room>();return measure([&](unsigned i){return room->tick<false>(i);},5000);},
           []{auto room=std::make_unique<Room>();return measure([&](unsigned i){return room->tick<true>(i);},5000);});
}

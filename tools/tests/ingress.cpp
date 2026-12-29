// Portable, deterministic checks. No network, game, timers or external services.
#include "../../engine/overlay/src/client/bo1_dispatch.h"
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace NexoLan::Ingress;

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr,"Failed line %d: %s\n",__LINE__,#expr); std::abort(); } } while (false)

int main() {
    Bucket<10,2> rate;
    CHECK(rate.take(0,2));
    for(unsigned ms=1;ms<100;++ms) CHECK(!rate.take(ms));
    CHECK(rate.take(100) && !rate.take(100));
    CHECK(!rate.take(400,3) && rate.take(400,2));
    CHECK(rate.take(0xffffffffu-49,2));
    CHECK(!rate.take(49) && rate.take(50));
    Handshakes gate;
    CHECK(!gate.allow(0,false,0));
    for(unsigned i=0;i<16;i++) CHECK(gate.allow(1,false,0));
    CHECK(!gate.allow(1,false,0));
    for(unsigned i=0;i<24;i++) CHECK(gate.allow(2+i,false,0));
    CHECK(!gate.allow(40,false,0));
    for(unsigned i=0;i<12;i++) CHECK(gate.allow(1,true,0));
    CHECK(!gate.allow(1,true,0));
    for(unsigned i=0;i<12;i++) CHECK(gate.allow(2+i,true,0));
    CHECK(!gate.allow(44,true,0));
    CHECK(!gate.allow(1,false,99) && gate.allow(1,false,100));
    CHECK(!gate.allow(1,true,124) && gate.allow(1,true,125));
    Handshakes table;
    for(unsigned i=1;i<=64;i++) CHECK(table.allow(i,i>40,0));
    CHECK(!table.allow(65,false,1999) && table.allow(65,false,2000));

    PeerTraffic a,b;
    // A noisy roster or optional card cannot spend the other sublimit,
    // prevent an immediate join on another peer or reduce its game credit.
    for(unsigned i=0;i<8;++i)CHECK(a.roster(1));
    CHECK(!a.roster(1) && b.roster(1));
    for(unsigned i=0;i<20;++i)CHECK(a.cosmetic(1));
    CHECK(!a.cosmetic(1) && b.cosmetic(1));
    CHECK(!a.roster(125) && a.roster(126));
    CHECK(!a.cosmetic(50) && a.cosmetic(51));
    PeerTraffic normal;
    CHECK(normal.roster(0) && normal.roster(0) && normal.roster(80));
    for(unsigned ms=80;ms<60000;ms+=80){
        CHECK(normal.cosmetic(ms));
        if(ms%400==0) CHECK(normal.roster(ms));
    }
    for(unsigned i=0;i<24;i++) CHECK(a.pending(1));
    CHECK(!a.pending(1) && b.pending(1) && a.pending(22));
    CHECK(!a.established(1,0));
    for(unsigned i=0;i<256;i++) CHECK(a.established(1,1264));
    CHECK(!a.established(1,1) && b.established(1,1264));
    CHECK(a.established(2,1264));
    PeerTraffic other;
    for(unsigned i=0;i<8;i++) CHECK(other.established(1,65535));
    CHECK(!other.established(1,9) && other.established(1,8));
    CHECK(other.established(2,4096));

    Dispatch d;
    d.begin(0);
    for(unsigned i=0;i<8;i++) CHECK(d.available(2100) && d.charge(2100,0));
    CHECK(!d.available(2100));
    d.begin(2200);
    CHECK(!d.charge(2200,65536));
    for(unsigned i=0;i<8;i++) CHECK(d.charge(2200,65535));
    CHECK(!d.charge(2200,9) && !d.available(2200));
    Dispatch high;
    for(unsigned pass=0;pass<4;pass++) {
        high.begin(10000);
        for(unsigned i=0;i<192;i++) CHECK(high.available(10000) && high.charge(10000,100));
        CHECK(!high.available(10000));
    }
    high.begin(10000);
    CHECK(!high.available(10000) && high.available(11000));

    // Up to 18 participants at 250 updates/s. Catch up across multiple passes
    // if a long frame holds more than the per-pass allowance.
    for(unsigned hz : {20u,30u,60u,120u,144u,240u}) {
        Dispatch batch;
        unsigned total=0;
        for(unsigned i=1;i<=hz;i++) {
            const uint64_t us=1000000u*i/hz;
            auto left=4500*i/hz-total;
            for(unsigned pass=0;pass<2 && left;pass++) {
                batch.begin(us);
                while(left && batch.available(us)) {
                    CHECK(batch.charge(us,1264));
                    ++total;
                    --left;
                }
            }
            CHECK(left==0);
        }
        CHECK(total==4500);
    }
    CHECK(!mayRead() && !account(16));
    beginDispatch(true);
    CHECK(mayRead() && account(1264));
    auto *server=currentPump;
    std::thread t([]{CHECK(!mayRead());beginDispatch(false);CHECK(mayRead() && account(1));});
    t.join();
    CHECK(server==currentPump);
    beginDispatch(false);
    CHECK(server!=currentPump && mayRead());
    CHECK(fits(1264,65536,1264) && !fits(1265,65536,1264));
    CHECK(!fits(-1,65536,1264) && !fits(0,65536,1264) && !fits(50,49,1264));
    std::puts("PASS admission, expiry, isolated peer quotas, dispatch, threads and copy bounds");
}

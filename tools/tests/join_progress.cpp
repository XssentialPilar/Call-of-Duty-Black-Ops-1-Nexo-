// Local policy tests only. Real join clock, no sockets or external services.
#include "../../engine/overlay/src/client/bo1_p2p.h"
#include "../../engine/overlay/src/client/bo1_secure.h"
#include "../../engine/overlay/src/ui/bo1_join_progress.h"
#include <climits>
#include <cstdio>

int main(){
    using namespace JoinProgress;
    using namespace NexoLan;
    using Ice::Phase;
    unsigned checks=0;
#define CHECK(x) do { ++checks; if (!(x)) { std::fprintf(stderr,"failure at %d: %s\n",__LINE__,#x); return 1; } } while(false)
    for(unsigned start:{0u,123u,UINT_MAX-12345u}){
        Ice::JoinClock clock;
        clock.start(start);
        for(unsigned t:{0u,1u,999u,1000u,8000u,29999u,30000u}){
            auto r=snapshot(clock,start+t,route(Phase::Checking,false));
            CHECK(r.attempt==1 && r.segment()==1);
            CHECK(r.seconds==(30000u-t+999u)/1000u);
            CHECK(r.fractionLeft==float(30000u-t)/30000.f);
            CHECK(route(Phase::Checking,true)==Stage::Challenge);
            CHECK(route(Phase::Failed,true)==Stage::Renewing);
            CHECK(snapshot(clock,start+t,route(Phase::Connected,false)).segment()==1);
            CHECK(verify(SecureState::Discovering,false)==Stage::Discovery);
            CHECK(verify(SecureState::Deriving,false)==Stage::Deriving);
            CHECK(verify(SecureState::Handshake,true)==Stage::Handshake);
            CHECK(verify(SecureState::Ready,false)==Stage::Handshake);
            CHECK(verify(SecureState::Ready,true)==Stage::Roster);
            for(auto stage:{Stage::Challenge,Stage::Renewing,Stage::Discovery,Stage::Deriving,Stage::Handshake,Stage::Roster}){
                auto screen=snapshot(clock,start+t,stage);
                CHECK(screen.seconds==r.seconds && screen.attempt==r.attempt);
                CHECK(screen.fractionLeft==r.fractionLeft);
                CHECK(*screen.title(true) && *screen.title(false));
                CHECK(screen.segment()==(stage==Stage::Roster?3:stage==Stage::Challenge || stage==Stage::Renewing?1:2));
            }
        }
        CHECK(!clock.retry(start+29999u));
        CHECK(clock.retry(start+30000u));
        auto retry=snapshot(clock,start+30000u,Stage::Renewing);
        CHECK(retry.attempt==2 && retry.seconds==90 && retry.segment()==1);
        clock.waitForInput(start+32500u);
        CHECK(retry.fractionLeft==1.f);
        CHECK(snapshot(clock,start+170000u,Stage::Handshake).seconds==88);
        CHECK(snapshot(clock,start+170000u,Stage::Handshake).fractionLeft==87500.f/90000.f);
        clock.resume(start+170000u);
        CHECK(snapshot(clock,start+170500u,Stage::Handshake).seconds==87);
        CHECK(snapshot(clock,start+257499u,Stage::Roster).seconds==1);
        CHECK(!snapshot(clock,start+257500u,Stage::Roster).seconds);
        CHECK(!clock.retry(start+257500u));
        CHECK(snapshot(clock,start+257501u,Stage::Roster).fractionLeft==0.f);
        clock.start(start+258000u);
        CHECK(snapshot(clock,start+258001u,Stage::Route).attempt==1);
    }
    CHECK(cancelHit(-275,199) && cancelHit(-187.01f,218.99f));
    CHECK(!cancelHit(-187,199) && !cancelHit(-275,219));
    CHECK(!cancelHit(-200,195) && !cancelHit(110,206));
    CHECK(reverseHit(105,199) && reverseHit(274.99f,218.99f));
    CHECK(!reverseHit(275,200) && !reverseHit(200,219));
    CHECK(!cancelHit(0,40) && !reverseHit(-220,207));
    std::printf("%u shared join progress checks passed\n",checks);
}

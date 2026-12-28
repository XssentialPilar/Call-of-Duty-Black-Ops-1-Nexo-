#include "../../engine/overlay/src/client/bo1_lan_timing.h"
#include <cassert>
#include <cstdio>
using namespace NexoLan;

int main(){
    constexpr uint32_t start=0xffffff00u;
    Timing::RosterClock roster;
    assert(roster.due(start,false));
    assert(!roster.due(start+15,true));
    assert(roster.due(start+16,true));
    assert(!roster.due(start+65,true));
    assert(roster.due(start+66,true));
    assert(!roster.due(start+150,false));
    assert(roster.due(start+240,true));
    assert(roster.due(start+250,false)); // early request did not push back publication
    assert(!roster.due(start+289,true));
    assert(roster.due(start+290,true));
    assert(!roster.due(start+499,false));
    assert(roster.due(start+500,false));
    assert(roster.due(start+10000,true));
    assert(!roster.due(start+10000,true));
    roster={};
    assert(roster.due(start+10001,false));

    // The first two authenticated replies advance one roster read only.
    // Account for the 25 ms browser poll and 32-bit timer wrap.
    Timing::LobbyRefresh follow;
    assert(!follow.due(roomRefreshMs-1));
    follow.received(true,true);
    assert(follow.due(0));
    follow.sent();
    assert(!follow.due(roomRefreshMs-1));
    follow.sent(); // retransmit the same unanswered ticket
    follow.received(true,false);
    assert(!follow.due(79) && follow.due(80));
    follow.sent();
    for(int i=0;i<8;++i){
        follow.received(true,false);
        assert(!follow.due(roomRefreshMs-1));
        follow.sent();
    }
    follow.received(true,true);
    follow.sent();
    follow.received(false,false); // closed or game already started
    assert(!follow.due(roomRefreshMs-1));
    for(uint32_t step:{1u,8u,16u,25u,33u,40u,50u,100u}){
        follow.received(true,true);
        follow.sent();
        follow.received(true,false);
        const uint32_t stamp=0xfffffff0u;
        uint32_t now=stamp;
        while(now-stamp<roomRefreshMs && !follow.due(now-stamp))now+=step;
        assert(now-stamp>=80u && now-stamp<80u+step);
        follow.sent();
        assert(!follow.due(roomRefreshMs-1));
    }

    Timing::DiscoveryClock browser;
    browser.start(start);
    int reads=0;
    for(unsigned t=0;t<period;++t)reads+=browser.budget(start+t,true);
    assert(reads<=16*period/pollMs);
    assert(browser.budget(start+period+pollMs,true)==16);
    browser.start(start);
    assert(browser.budget(start,true)==5 && !browser.budget(start+7,true));
    assert(browser.budget(start+8,true)==5);
    assert(!browser.budget(start+16,false) && browser.budget(start+33,false)==16);

    for(uint32_t step:{1u,8u,16u,25u,33u,40u,50u,100u}){
        unsigned sends=1,first=0;
        uint32_t last=start;
        for(uint32_t elapsed=step;elapsed<roomWaitMs;elapsed+=step){
            const auto now=start+elapsed;
            if(now-last<Timing::interval(false,false,false,last-start))continue;
            ++sends;
            if(!first)first=elapsed;
            last=now;
        }
        assert(first>=150 && first<150+step && sends==4);
    }
    assert(Timing::interval(false,true,true,0)==200);
    assert(Timing::interval(false,true,false,0)==roomRetryMs);
    for(bool remote:{true,false})
        assert(Timing::interval(true,remote,false,0)==roomRefreshMs);

    Timing::SeatWait wait;
    for(bool zm:{true,false}){
        wait.stage(limit(zm),limit(zm));
        wait.start(2);
        const uint64_t now=start;
        assert(wait.expected(now)==limit(zm));
        wait.stage(3,limit(zm));
        assert(wait.expected(now+89999)==limit(zm));
        assert(wait.expected(now+90000)==1);
        assert(wait.expected(now+(uint64_t{1}<<32))==1);
        wait.start(1);
        assert(wait.expected(0)==3 && wait.expected(90000)==1);
        wait.start(1);
        assert(wait.expected(0)==1);
        wait.stage(limit(zm)+1,limit(zm));
        wait.start(4);
        assert(wait.expected(0)==4);
    }
    std::puts("LAN roster, discovery, bounded join retries and per-map admission OK");
}

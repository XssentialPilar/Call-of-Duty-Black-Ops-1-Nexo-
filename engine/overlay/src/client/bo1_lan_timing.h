#pragma once
#include "bo1_lan_protocol.h"
#include <atomic>

namespace NexoLan::Timing {
// Keep the regular advertisement phase even when a query arrives just
// before the next roster update. Never replay ticks after a map load.
struct RosterClock {
    uint32_t regular=0,lastRequest=0;
    bool started=false,served=false;
    bool due(uint32_t now,bool requested){
        const bool periodic=!started || now-regular>=250u;
        // A regular snapshot that answered nobody need not block the first
        // authenticated join for 50 ms. Keep the same cap on request-driven
        // rebuilds, including requests served by a scheduled snapshot.
        if(!periodic && (!requested || now-regular<16u ||
                         (served && now-lastRequest<50u)))return false;
        if(periodic)regular=now;
        if(requested){served=true;lastRequest=now;}
        started=true;
        return true;
    }
};

// The host builds its roster *before* sending a reply and acknowledging
// the visitor. The second unique query confirms the visitor, but its reply
// can still contain the previous roster. Bring just one refresh forward.
// A dropped request keeps the same ticket and normal retry interval.
struct LobbyRefresh {
    enum class Step { Regular, Confirm, AwaitReply, ReadBack };
    Step step=Step::Regular;
    void received(bool lobby,bool first){
        if(!lobby)step=Step::Regular;
        else if(first)step=Step::Confirm;
        else step=step==Step::AwaitReply?Step::ReadBack:Step::Regular;
    }
    bool due(uint32_t sinceSend)const{
        return step==Step::Confirm || (step==Step::ReadBack && sinceSend>=80u);
    }
    void sent(){
        if(step==Step::Confirm)step=Step::AwaitReply;
        else if(step==Step::ReadBack)step=Step::Regular;
    }
};

// A browser entering a LAN reads its first announcement sooner. Subdivide
// the read budget as well as the interval, then restore normal idle polling.
struct DiscoveryClock {
    uint32_t opened=0,last=0;
    void start(uint32_t now){opened=now;last=now-pollMs;}
    int budget(uint32_t now,bool empty){
        const bool first=empty && now-opened<period;
        if(now-last<(first?8u:pollMs))return 0;
        last=now;
        return first?5:16;
    }
};

// Four LAN queries per unanswered 1.6 s join, including the initial send.
// Bring the first retry forward. The same ticket stays live until answered.
constexpr uint32_t interval(bool answered,bool remote,bool quick,uint32_t sentAge){
    if(answered)return roomRefreshMs;
    if(remote)return quick?200u:roomRetryMs;
    return sentAge<150u?150u:sentAge<550u?400u:600u;
}

// The menu stages one target. Only a new map consumes it, and the first
// server-side check starts the wait, excluding loading time.
struct SeatWait {
    static constexpr uint64_t idle=~uint64_t{0};
    int requested=1;
    std::atomic<int> current{1};
    std::atomic<uint64_t> since{idle};
    void stage(int players,int capacity){
        requested=players>=1 && players<=capacity?players:1;
    }
    void start(int locals){
        since.store(idle);
        current.store(requested>locals?requested:locals);
        requested=1;
    }
    int expected(uint64_t now){
        const int target=current.load();
        if(target<=1)return 1;
        auto start=since.load();
        if(start==idle && since.compare_exchange_strong(start,now))return target;
        return now<=start || now-start<90000u?target:1;
    }
};
}

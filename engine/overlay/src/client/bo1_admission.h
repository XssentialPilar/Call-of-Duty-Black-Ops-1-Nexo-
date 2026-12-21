#pragma once
#include <cstdint>
#include <array>

// The host owns the clock. None of these times are read from a clipboard
// message or a remote clock. A grant stays consumed until the lobby closes.
namespace NexoLan::Ice {
struct Grant {
    using Id=std::array<unsigned char,32>;
    Id recipient{},request{},retries[2]{};
    enum State { Free, Preparing, Issued, Correction, Consumed, Blocked } state=Free;
    uint64_t deadline=0;
    bool current(uint64_t now){
        if(state!=Issued && state!=Correction)return false;
        if(now>=deadline){state=Blocked;return false;}
        return true;
    }
    bool issue(uint64_t now){
        if(state==Preparing){deadline=now+60000;state=Issued;return true;}
        return current(now); // Copy again without renewing the lease.
    }
    bool mistake(uint64_t now,const Id &receipt){
        if(!current(now))return false;
        if(state==Issued && receipt==retries[0]){
            state=Correction;
            deadline=now+120000;
            return true;
        }
        if(receipt==retries[1]){state=Blocked;return true;}
        return false;
    }
    bool redeem(uint64_t now){
        if(!current(now))return false;
        state=Consumed;
        return true;
    }
};
struct Admission {
    std::array<Grant,64> slots{};
    Grant *reserve(const Grant &request){
        Grant *free=nullptr;
        for(auto &g:slots){
            if(g.state==Grant::Free){if(!free)free=&g;continue;}
            if(g.recipient==request.recipient || g.request==request.request)return nullptr;
        }
        if(!free)return nullptr;
        *free=request;free->state=Grant::Preparing;
        return free;
    }
};
}

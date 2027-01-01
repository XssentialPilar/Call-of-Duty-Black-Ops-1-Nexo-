#pragma once
#include "bo1_ingress.h"
#include <array>
#include <cstring>

// Accessed exclusively under Ice::routes. No sleeps or new threads in the
// game loop. Cost is in UDP datagrams, including NEXO transport fragments.
namespace NexoLan::Pacing {
constexpr unsigned mtu=1180;
using Host=Ingress::Bucket<6144,32>;
class Queue {
    struct Frame {
        uint32_t at;
        unsigned length;
        unsigned char wire[mtu];
    };
    std::array<Frame,32> frames{};
    unsigned head=0,count=0;
    Ingress::Bucket<640,6> budget;
public:
    bool empty()const{return count==0;}
    bool fits(unsigned needed)const{return needed<=frames.size()-count;}
    void clear(){head=count=0;}
    bool push(uint32_t now,const unsigned char *wire,unsigned size){
        if(!wire || !size || size>mtu || !fits(1))return false;
        auto &f=frames[(head+count)%frames.size()];
        f.at=now;
        f.length=size;
        std::memcpy(f.wire,wire,size);
        ++count;
        return true;
    }
    template<typename Send>
    bool drain(Host &host,uint32_t now,Send send){
        while(count){
            auto &f=frames[head];
            // Drop stale ciphertext instead of bursting after a long stall.
            if(now-f.at<=64){
                if(!budget.has(now) || !host.has(now))break;
                budget.take(now);
                host.take(now);
                if(!send(f.wire,f.length)){clear();return false;}
            }
            head=(head+1)%frames.size();
            --count;
        }
        return true;
    }
};
}

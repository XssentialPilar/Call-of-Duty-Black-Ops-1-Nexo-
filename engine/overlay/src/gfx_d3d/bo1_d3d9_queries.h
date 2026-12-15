#pragma once
#include <atomic>
#include <cstdint>

// One event for each rotating scene buffer and one for compositing.
// Events remain owned by dx.fencePool. No locks or allocation in the loop.
namespace bo1dx {
constexpr unsigned sceneCount=2, composite=2, count=3;
struct Poll {
    std::atomic<unsigned> generation{0},complete{0};
    std::atomic<long long> nextFlush{0};
    void issue() {
        nextFlush.store(0,std::memory_order_relaxed);
        unsigned n=generation.load(std::memory_order_relaxed)+1;
        if(!n){ complete.store(0);n=1; }
        generation.store(n,std::memory_order_release);
    }
    bool submit(long long now,long long ticksPerMs) {
        auto due=nextFlush.load(std::memory_order_relaxed);
        return now>=due && nextFlush.compare_exchange_strong(due,now+ticksPerMs,std::memory_order_relaxed);
    }
    // A late read cannot mark a different generation as complete.
    template<class Read,class Clock>
    bool pending(Read read,Clock clock,long long ticksPerMs) {
        const auto n=generation.load(std::memory_order_acquire);
        if(complete.load(std::memory_order_relaxed)!=n) {
            int status=read(false);
            if(status==1 && submit(clock(),ticksPerMs)) status=read(true);
            if(status==1)return true;
            if(status!=0)return false; // device loss handled by Present
            complete.store(n,std::memory_order_release);
        }
        return generation.load(std::memory_order_acquire)!=n;
    }
};
}

#pragma once
#include <array>

// Server-thread only. Deliberately outside client_t and all snapshot,
// script, demo, player profile and transport structures.
namespace BO1Match {
using Id=std::array<unsigned char,16>;
class Admissions {
    std::array<Id,32> ids{};
public:
    // A copy is a handle to the admission, never to a mutable slot.
    Id current(unsigned slot) const noexcept {
        return slot<ids.size()?ids[slot]:Id{};
    }
    bool owns(unsigned slot,const Id& id) const noexcept {
        return slot<ids.size() && id!=Id{} && ids[slot]==id;
    }
    void forget(unsigned slot) noexcept {
        if(slot<ids.size())ids[slot]={};
    }
    void reset() noexcept {ids={};}
    template<class Random>
    bool admit(unsigned slot,Random random) noexcept {
        if(slot>=ids.size())return false;
        const auto prior=ids[slot];
        forget(slot);
        for(unsigned attempt=0;attempt<4;++attempt){
            Id next{};
            if(!random(next))return false;
            if(next==Id{} || next==prior)continue;
            bool unique=true;
            for(const auto &live:ids)if(live==next){unique=false;break;}
            if(unique){ids[slot]=next;return true;}
        }
        return false;
    }
};
inline Admissions admissions;
bool admitPlayer(unsigned slot) noexcept;
}

#pragma once
#include <array>
#include <cstdint>

// Fixed storage. Admission, per-peer traffic and engine dispatch are
// independent. There is no ban list and no wall-clock or FPS dependency.
namespace NexoLan::Ingress {

// Credit in thousandths of a token preserves fractional refills. Unsigned
// millisecond subtraction handles GetTickCount wraparound. A full interval
// always restores the burst, so multiplication stays bounded.
template<uint32_t Rate,uint32_t Burst> class Bucket {
    static_assert(Rate && Burst && Burst<=0xffffffffu/1000);
    static constexpr uint32_t full=Burst*1000;
    uint32_t credit=full, last=0;
public:
    bool has(uint32_t now,uint32_t units=1){
        const uint32_t elapsed=now-last;
        last=now;
        if(elapsed>(full-credit)/Rate)credit=full;
        else credit+=elapsed*Rate;
        return units<=Burst && units*1000<=credit;
    }
    bool take(uint32_t now,uint32_t units=1){
        if(!has(now,units))return false;
        credit-=units*1000;
        return true;
    }
};

// Keys are LAN addresses (independent of UDP port) or already allocated
// virtual route IDs. A full table cannot be enlarged by unauthenticated input.
class Handshakes {
    struct Source {
        uint32_t ip=0, last=0;
        Bucket<10,16> queries;
        Bucket<8,12> confirms;
    };
    std::array<Source,64> sources{};
    // Keep the original aggregate steady-state ceiling of 64/s. Reserve a
    // separate lane for returning cookies even if all query tokens are spent.
    Bucket<40,40> queries;
    Bucket<24,24> confirms;
public:
    bool allow(uint32_t ip,bool returning,uint32_t now){
        if(!ip || !(returning?confirms.has(now):queries.has(now)))return false;
        Source *slot=nullptr;
        for(auto &s:sources){
            if(s.ip==ip){slot=&s;break;}
            if(!slot && (!s.ip || now-s.last>=2000u))slot=&s;
        }
        if(!slot)return false;
        if(slot->ip!=ip){*slot={};slot->ip=ip;}
        if(!(returning?slot->confirms.take(now):slot->queries.take(now)))return false;
        slot->last=now;
        return returning?confirms.take(now):queries.take(now);
    }
};

// Each live peer owns its own budgets. Leave room for split clients, voice,
// snapshot fragments, retransmissions and route changes. A rejected packet
// never refreshes a peer's idle timestamp.
class PeerTraffic {
    Bucket<48,24> negotiation;
    Bucket<1200,256> packets;
    Bucket<4*1024*1024,512*1024> bytes;
    // These sublimits apply only after DTLS authentication. The lobby's
    // fast join uses three queries in quick succession and up to five
    // retries/s. Card transfers send at most one image per 80 ms.
    Bucket<8,8> rosters;
    Bucket<20,20> cosmetics;
public:
    bool pending(uint32_t now){return negotiation.take(now);}
    bool roster(uint32_t now){return rosters.take(now);}
    bool cosmetic(uint32_t now){return cosmetics.take(now);}
    bool established(uint32_t now,uint32_t size){
        if(!size || !packets.has(now) || !bytes.take(now,size))return false;
        return packets.take(now);
    }
};

// One pass includes all inner control and directory drains. Time is checked
// between datagrams. Even a slow frame can still process a small batch.
// Only the network socket uses this budget, never loopback or split-screen.
class Dispatch {
    uint32_t count=0, bytes=0;
    uint64_t start=0;
    Bucket<24000,768> sustained;
public:
    void begin(uint64_t us){count=bytes=0;start=us;}
    bool available(uint64_t us){
        return count<192 && bytes<512*1024 && (count<8 || us-start<2000) &&
            sustained.has(uint32_t(us/1000));
    }
    bool charge(uint64_t us,uint32_t length){
        if(length>65535 || count>=192 || !sustained.take(uint32_t(us/1000)))return false;
        ++count;
        bytes+=length;
        return bytes<=512*1024;
    }
};

constexpr bool fits(int length,int capacity,uint32_t storage){
    return length>0 && length<=capacity && uint32_t(length)<=storage;
}
}

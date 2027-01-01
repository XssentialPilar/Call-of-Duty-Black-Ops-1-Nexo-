#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include "bo1_dtls.h"

// Per association, all times are monotonic milliseconds. No system clock,
// display refresh rate, wall-clock synchronization or transport RTT guesses.
namespace NexoLan::Ice::Paths {
enum Path : unsigned { Primary, Alternate, Web, None };
constexpr unsigned count=3;
constexpr unsigned plainSize=48,wireSize=Dtls::wireSize(plainSize);
using Time=std::uint64_t;
using ID=std::uint32_t;
inline unsigned clamp(unsigned value,unsigned low,unsigned high){
    return (std::max)(low,(std::min)(value,high));
}
// Only unfragmented client inputs may be superseded during a local stall.
// A client netchan header is a LE sequence plus qport. The high bit marks
// fragments and control traffic, including connectionless messages.
inline bool staleInput(const unsigned char *data,unsigned n,Time queued,Time limit,
                       bool server,bool playing,bool room){
    return server && playing && !room && queued>=limit && n>6 && !(data[3]&0x80);
}
struct Sample {
    ID id=0;
    Time stamp=0;
    unsigned deadline=0;
};
struct Quality {
    // Keep pending probes separate from the higher-rate game stream. At
    // 250 writes/s a 32-entry ring forgot valid delivery echoes in 128 ms.
    std::array<Sample,64> checks{};
    std::array<Sample,256> records{};
    std::array<unsigned,5> recent{};
    unsigned nextRecord=0;
    unsigned slot=0,observations=0,previousRtt=0;
    Time next=0,replyDue=0,last=0,delivery=0,first=0,lastData=0,lastPing=0;
    Time firstExpiry=0;
    ID lastReply=0,lastReceived=0,lastProbe=0;
    unsigned rtt=0,jitter=0,loss=0,success=0,misses=0;
    bool turn=false;

    static bool newer(ID id,ID prior){
        return id && (!prior || (id!=prior && ID(id-prior)<=0x7fffffffu));
    }
    void received(ID id,Time stamp){
        // DTLS 1.3 hides sequence numbers. Echo the last four bytes of
        // the authenticated record tag as an opaque receipt. Only local
        // arrival times can order receipts. They never grant access.
        if(id && stamp>=lastData){
            lastReceived=id;
            lastData=stamp;
        }
    }
    unsigned warn(Path path)const{
        // A fast UDP path probes every 45 ms. Don't flood the relay with
        // duplicate game records for a single missed or frame-delayed pong.
        return path==Web?clamp(205+rtt+3*jitter,235,1050):clamp(42+rtt+2*jitter,100,850);
    }
    unsigned limit(Path path)const{
        return path==Web?clamp(345+2*rtt+4*jitter,420,2400):clamp(185+2*rtt+4*jitter,245,2300);
    }
    // If latency jumps beyond the old budget, permit fresh probes to
    // measure it. Never extend the deadline of an already issued check.
    unsigned budget()const{return last && misses<2?clamp(165+2*rtt+4*jitter,240,2100):1800;}
    Time verified()const{return (std::max)(last,delivery);}
    unsigned score(Path path)const{
        // Prefer the lower-cost datagram path for statistically close results.
        const unsigned cost=path==Web?32:turn?7:0;
        return rtt+2*jitter+loss/3+cost;
    }
    void clearChecks(){checks={};firstExpiry=0;}
    void expire(Time now){
        // A reply may leave an early wake-up, never a late one. Do not
        // scan all 64 slots per path at every 10 ms service tick.
        if(!firstExpiry || now<=firstExpiry)return;
        firstExpiry=0;
        for(auto &s:checks)if(s.id){
            const auto expiry=s.stamp+s.deadline;
            if(now<=expiry){
                if(!firstExpiry || expiry<firstExpiry)firstExpiry=expiry;
                continue;
            }
            if(!delivery || delivery<s.stamp){
                loss=(7*loss+1000+4)/8;
                // Count actual loss, but don't turn old holes in the
                // sequence into a consecutive outage after newer replies.
                if(newer(s.id,lastReply) && ++misses>=2)success=0;
            }
            s={};
        }
    }
    void ping(ID id,Time now,unsigned interval){
        if(!first)first=now;
        lastPing=now;lastProbe=id;
        const unsigned timeout=budget();
        checks[id%checks.size()]={id,now,timeout};
        if(!firstExpiry || now+timeout<firstExpiry)firstExpiry=now+timeout;
        next=now+interval;
    }
    bool pong(ID id,Time now){
        auto &s=checks[id%checks.size()];
        if(!id || s.id!=id || now<s.stamp || now-s.stamp>s.deadline)return false;
        const auto elapsed=unsigned(now-s.stamp);
        s={};
        // Late replies for older probes are neither new samples nor losses.
        // Unsigned serial arithmetic also works across the 32-bit wrap.
        if(!newer(id,lastReply) || now<last)return false;
        lastReply=id;
        // A median tolerates late outliers but follows a real step in three
        // samples. Measure variation between observations so a stable *new*
        // latency does not keep accruing jitter against an old average.
        if(!last || now-last>3000 || misses>=2){
            slot=observations=jitter=success=0;
        }else{
            const unsigned delta=elapsed>previousRtt?elapsed-previousRtt:previousRtt-elapsed;
            jitter=(3*jitter+delta+2)/4;
        }
        previousRtt=elapsed;
        recent[slot]=elapsed;
        slot=(slot+1)%recent.size();
        if(observations<recent.size())++observations;
        auto sorted=recent;
        std::sort(sorted.begin(),sorted.begin()+observations);
        rtt=sorted[observations/2];
        success=(std::min)(success+1,100u);
        misses=0;loss=(7*loss)/8;last=now;
        return true;
    }
    void sent(ID id,Time now){
        if(id)records[nextRecord++%records.size()]={id,now,budget()};
    }
    void ack(ID id,Time now){
        if(!id)return;
        // Receipts are random. Indexing by low bits would overwrite other
        // live samples. This bounded walk runs on path checks only.
        for(unsigned i=0;i<records.size();++i){
            auto &s=records[(nextRecord-1-i)%records.size()];
            if(!s.id || s.id!=id)continue;
            if(now>=s.stamp && now-s.stamp<=s.deadline && s.stamp>delivery){
                delivery=s.stamp;
                misses=0;
            }
            s={};
            return;
        }
    }
    bool warm(Time now,Path path)const{
        const unsigned grace=path==Web?3100:1150;
        return success>=2 && last && now-last<=(std::max)(grace,limit(path));
    }
};

struct Policy {
    Quality q[count]{};
    Path active=None,challenger=None,previous=None;
    Time selected=0,overlapUntil=0,improving=0;
    ID nominatedReply=0;
    unsigned switches=0;
    bool available[count]{};
    bool enabled=false;

    static unsigned directInterval(unsigned rtt){return clamp(42+rtt/6,45,90);}
    void answered(Path path){
        // Move the next scheduled check forward only after a real first
        // round trip. Never stack probes behind one already in flight.
        auto &s=q[path];
        if(path!=Web && !s.turn && s.success==1 && s.lastReply==s.lastProbe)
            s.next=(std::min)(s.next,s.lastPing+directInterval(s.rtt));
    }
    Path initial(Time now)const{
        const auto first=best(now,None);
        if(first!=Web || !available[Primary])return first;
        const auto &udp=q[Primary];
        // Allow a faster, measured UDP candidate its second response.
        // An ICE flag alone must not hold up a confirmed working route.
        if(udp.success==1 && udp.score(Primary)<=q[Web].score(Web) &&
           now-udp.first<clamp(85+udp.rtt+2*udp.jitter+45,130,460))return None;
        return first;
    }
    void select(Path path,Time now){
        if(active!=path){
            previous=None;
            if(active!=None){
                ++switches;
                if(healthy(active,now))previous=active;
                else{
                    // A failed path must produce new round trips. Otherwise
                    // the longer standby grace lets it immediately win back
                    // the association on its old low-latency measurements.
                    auto &failed=q[active];
                    failed.clearChecks();
                    failed.success=0;failed.last=0;failed.next=0;
                }
            }
            active=path;selected=now;
            overlapUntil=now+clamp(70+q[path].rtt,90,260);
            // A fast nomination often follows a check by just one frame.
            // Keep the normal cadence rather than issuing a duplicate.
            q[path].next=q[path].lastPing+interval(path,now);
        }
        challenger=None;improving=0;
    }
    void resume(Time now){
        // A map load can suspend the owner of all three paths. Restart
        // probing without charging the same local pause as network loss
        // on every path. Neither fabricate RTT nor refresh a peer's proof.
        for(auto &s:q){s.clearChecks();s.next=0;}
        challenger=None;improving=0;overlapUntil=0;
        // Repeated slow frames alone cannot keep extending the grace.
        if(enabled && active!=None && q[active].verified()>=selected)selected=now;
    }
    bool healthy(Path p,Time now)const{
        if(p==None || !available[p])return false;
        const auto &s=q[p];
        const auto seen=(std::max)(s.verified(),selected);
        return s.last && now-seen<s.limit(p);
    }
    Path best(Time now,Path except)const{
        Path choice=None;
        for(unsigned i=0;i<count;i++){
            Path p=Path(i);
            if(p==except || !available[p] || !q[p].warm(now,p))continue;
            if(choice==None || q[p].score(p)<q[choice].score(choice))choice=p;
        }
        return choice;
    }
    void evaluate(Time now){
        if(!enabled || active==None)return;
        const auto alt=best(now,active);
        if(alt==None){challenger=None;improving=0;return;}
        if(!healthy(active,now)){select(alt,now);return;}
        // Do not bounce between marginally different paths. A working UDP
        // candidate can replace the temporary WebSocket route promptly.
        const auto target=q[alt].score(alt),current=q[active].score(active);
        const bool promote=active==Web && alt!=Web && (!q[active].last || target<=current+8);
        const bool restore=alt==Primary && q[active].turn && target<=current;
        // Shorten the hold only when measured median RTT and the full
        // quality score both favor direct UDP by a substantial margin.
        // A jitter spike, relay preference or one old reply is insufficient.
        const bool clearGain=alt!=Web && !q[alt].turn && target+12+current/10<current &&
                             q[alt].rtt+35<q[active].rtt && 4*q[alt].rtt<=3*q[active].rtt;
        if(!promote && !restore && (target+12+current/10>=current || now-selected<(clearGain?400u:1500u))){
            challenger=None;improving=0;return;
        }
        if(challenger!=alt){challenger=alt;improving=now;nominatedReply=q[alt].lastReply;}
        const unsigned hold=promote?(clearGain?50u:90u):clearGain?260u:restore?550u:950u;
        if(q[alt].lastReply!=nominatedReply && now-improving>=hold &&
           q[alt].success>=(promote?3u:4u))select(alt,now);
    }
    // When the selected route goes quiet, duplicate the SAME ciphertext
    // briefly. DTLS anti-replay admits at most one copy. A stale route never
    // earns promotion from a connected socket or one delayed sample.
    Path protect(Time now)const{
        if(!enabled || active==None)return None;
        if(now<overlapUntil && previous!=None && available[previous] && q[previous].warm(now,previous))
            return previous;
        if(available[active] && now-(std::max)(selected,q[active].verified())<q[active].warn(active))return None;
        return best(now,active);
    }
    unsigned interval(Path p,Time now)const{
        if(q[p].success<2)return p==Web?170:85;
        if(active==p)return p==Web?145:directInterval(q[p].rtt);
        if(active==Web && p!=Web && (q[p].loss>55 || q[p].success<6 ||
                                     q[p].jitter>10 || challenger==p))return 95;
        if(active!=None && !healthy(active,now))return 90;
        return p==Web?850:260;
    }
};
} // namespace NexoLan::Ice::Paths

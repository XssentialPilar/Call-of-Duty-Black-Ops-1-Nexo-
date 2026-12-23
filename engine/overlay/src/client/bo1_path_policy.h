#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

// Per association, all times are monotonic milliseconds. No system clock,
// display refresh rate, wall-clock synchronization or transport RTT guesses.
namespace NexoLan::Ice::Paths {
enum Path : unsigned { Primary, Alternate, Web, None };
constexpr unsigned count=3;
constexpr unsigned plainSize=48,wireSize=plainSize+37;
using Time=std::uint64_t;
using ID=std::uint32_t;
inline unsigned clamp(unsigned value,unsigned low,unsigned high){
    return (std::max)(low,(std::min)(value,high));
}
struct Sample {
    ID id=0;
    Time stamp=0;
    unsigned deadline=0;
};
struct Quality {
    std::array<Sample,32> checks{},records{};
    std::array<unsigned,5> recent{};
    unsigned slot=0,observations=0,previousRtt=0;
    Time next=0,replyDue=0,last=0,delivery=0,first=0,lastData=0;
    ID lastReply=0,lastReceived=0;
    unsigned rtt=0,jitter=0,loss=0,success=0,misses=0;
    bool turn=false;

    unsigned warn(Path path)const{
        return path==Web?clamp(205+rtt+3*jitter,235,1050):clamp(42+rtt+2*jitter,70,850);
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
    void expire(Time now){
        for(auto &s:checks)if(s.id && now-s.stamp>s.deadline){
            if(!delivery || delivery<s.stamp){
                loss=(7*loss+1000+4)/8;
                ++misses;
                if(misses>=2)success=0;
            }
            s={};
        }
    }
    void ping(ID id,Time now,unsigned interval){
        if(!first)first=now;
        checks[id%checks.size()]={id,now,budget()};
        next=now+interval;
    }
    bool pong(ID id,Time now){
        auto &s=checks[id%checks.size()];
        if(!id || s.id!=id || now<s.stamp || now-s.stamp>s.deadline)return false;
        const auto elapsed=unsigned(now-s.stamp);
        s={};
        // Late replies for older probes are neither new samples nor losses.
        // Unsigned serial arithmetic also works across the 32-bit wrap.
        if(lastReply && (!ID(id-lastReply) || ID(id-lastReply)>0x7fffffffu))return false;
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
    void sent(ID id,Time now){if(id)records[id%records.size()]={id,now,budget()};}
    // Only an authenticated peer echoing the number of a recent record we
    // actually sent on this path can vouch for delivery. Reject stale echoes.
    void ack(ID id,Time now){
        auto &s=records[id%records.size()];
        if(!id || s.id!=id || now<s.stamp || now-s.stamp>s.deadline)return;
        // A delayed echo over the backup cannot extend the life of a dead
        // route beyond the time at which the packet actually left this PC.
        delivery=(std::max)(delivery,s.stamp);s={};misses=0;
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
    unsigned switches=0;
    bool available[count]{};
    bool enabled=false;

    void select(Path path,Time now){
        if(active!=path){
            if(active!=None)++switches;
            previous=active;active=path;selected=now;
            overlapUntil=now+clamp(70+q[path].rtt,90,260);
            q[path].next=0;
        }
        challenger=None;improving=0;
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
        if(!promote && !restore && (target+12+current/10>=current || now-selected<1500)){
            challenger=None;improving=0;return;
        }
        if(challenger!=alt){challenger=alt;improving=now;}
        if(now-improving>=(promote?90u:restore?550u:950u) &&
           q[alt].success>=(promote?2u:4u))select(alt,now);
    }
    // When the selected route goes quiet, duplicate the SAME ciphertext
    // briefly. DTLS anti-replay admits at most one copy. A stale route never
    // earns promotion from a connected socket or one delayed sample.
    Path protect(Time now)const{
        if(!enabled || active==None)return None;
        if(now<overlapUntil && previous!=None && available[previous])return previous;
        if(available[active] && now-(std::max)(selected,q[active].verified())<q[active].warn(active))return None;
        return best(now,active);
    }
    unsigned interval(Path p,Time now)const{
        if(q[p].success<2)return p==Web?170:85;
        if(active==p)return p==Web?145:clamp(42+q[p].rtt/6,45,90);
        if(active==Web && p!=Web && (q[p].loss>55 || q[p].success<6 ||
                                     q[p].jitter>10 || challenger==p))return 95;
        if(active!=None && !healthy(active,now))return 90;
        return p==Web?850:260;
    }
};
} // namespace NexoLan::Ice::Paths

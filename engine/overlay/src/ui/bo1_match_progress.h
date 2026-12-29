#pragma once

namespace bo1pad::records {
enum class Source { None, Local, Network, Split };

inline Source sourceFor(bool playing,bool replay,bool split,bool network,bool authenticated,
                        bool localServer,bool loopback,bool playableMap) {
    if(!playing || replay)return Source::None;
    if(split)return Source::Split;
    if(network)return authenticated?Source::Network:Source::None;
    return localServer && loopback && playableMap?Source::Local:Source::None;
}

struct EarnedScore {
    int peak=0;
    bool started=false;
    int advance(int score){
        if(!started){started=true;peak=score>0?score:0;return 0;}
        if(score<=peak)return 0;
        const int delta=score-peak;
        peak=score;
        // Ignore invalid scoreboard jumps. Never accept an absolute rank
        // or a wallet value from another computer.
        return delta<=10000?delta:0;
    }
};

struct Match {
    Source source=Source::None;
    unsigned map=0;
    EarnedScore primary;
    int earned=0;
    struct Seat {
        int subject=-1;
        int message=0,time=0;
    } seats[4]{};
    // SV_SpawnServer advances the high nibble. The low nibble also changes
    // for fast round restarts, which retain the current scoreboard.
    bool changed(Source next,unsigned serverId) const {
        return source!=Source::None && next!=Source::None &&
            (source!=next || (map && (serverId&0xf0u) && map!=(serverId&0xf0u)));
    }
    void bind(Source next,unsigned serverId) {
        source=next;
        if(serverId&0xf0u)map=serverId&0xf0u;
    }

    // Read only this seat's row in the latest validated snapshot. During a
    // killcam ps.clientNum follows another player. The UI's cached clientinfo
    // also drops assists, so it cannot serve as the persistent scoreboard.
    template<class Client,class Stats>
    bool sample(unsigned seat,int subject,const Client &client,const Stats &base,Stats &dst) {
        if(!seat)earned=0;
        const auto &snap=client.snap;
        if(source==Source::None || seat>=4 || unsigned(subject)>=32 || !snap.valid)return false;
        auto &owner=seats[seat];
        const bool first=owner.subject<0;
        if(first){
            if(snap.ps.clientNum!=subject || snap.ps.pm_type!=0)return false;
        }else{
            // NetChannel has a 31-bit sequence. Reject duplicate and reordered
            // samples, including a duplicate carrying a different server time.
            const unsigned step=(unsigned(snap.messageNum)-unsigned(owner.message))&0x7fffffffu;
            if(owner.subject!=subject || !step || step>=0x40000000u || snap.serverTime<owner.time)return false;
        }
        constexpr unsigned capacity=sizeof client.parseClients/sizeof client.parseClients[0];
        static_assert(capacity && (capacity&(capacity-1u))==0);
        const unsigned count=unsigned(snap.numClients),start=unsigned(snap.parseClientsNum);
        const unsigned age=unsigned(client.parseClientsNum)-start;
        if(count>32 || count>age || age>=capacity)return false;
        for(unsigned i=0;i<count;i++){
            const auto &row=client.parseClients[(start+i)&(capacity-1u)];
            if(row.clientIndex!=subject)continue;
            // More than one row for a seat is ambiguous. Never pick whichever
            // happens to be first, even if its score looks plausible.
            for(unsigned j=i+1;j<count;++j)
                if(client.parseClients[(start+j)&(capacity-1u)].clientIndex==subject)return false;
            // Match the network fields in msg_mp.cpp. Zombies uses the
            // wider 32-bit score/kill encoding for long rounds.
            if(source==Source::Network){
                if(row.score.deaths>1023 || row.score.assists>1023)return false;
#ifndef KISAK_SP
                if(row.score.kills>1023 || row.score.score>32767 || row.score.score< -32768)return false;
#endif
            }
            owner={subject,snap.messageNum,snap.serverTime};
            if(!seat)earned=primary.advance(row.score.score);
            bool dirty=false;
            auto update=[&](unsigned &value,unsigned initial,int delta){
                if(delta<=0)return;
                const auto total=0xffffffffu-initial<unsigned(delta)?0xffffffffu:initial+unsigned(delta);
                if(total>value){value=total;dirty=true;}
            };
            if(first)update(dst.sessions,base.sessions,1);
            update(dst.bestScore,0,row.score.score);
            update(dst.kills,base.kills,row.score.kills);
            update(dst.assists,base.assists,row.score.assists);
            update(dst.deaths,base.deaths,row.score.deaths);
            return dirty;
        }
        return false;
    }
};
}

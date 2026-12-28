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

struct Match {
    Source source=Source::None;
    unsigned map=0;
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
        const auto &snap=client.snap;
        if(source==Source::None || seat>=4 || unsigned(subject)>=32 || !snap.valid)return false;
        auto &owner=seats[seat];
        const bool first=owner.subject<0;
        if(first){
            if(snap.ps.clientNum!=subject || snap.ps.pm_type!=0)return false;
        }else if(owner.subject!=subject ||
                 (owner.message==snap.messageNum && owner.time==snap.serverTime))return false;
        constexpr unsigned capacity=sizeof client.parseClients/sizeof client.parseClients[0];
        static_assert(capacity && (capacity&(capacity-1u))==0);
        const unsigned count=unsigned(snap.numClients),start=unsigned(snap.parseClientsNum);
        const unsigned age=unsigned(client.parseClientsNum)-start;
        if(count>32 || count>age || age>=capacity)return false;
        for(unsigned i=0;i<count;i++){
            const auto &row=client.parseClients[(start+i)&(capacity-1u)];
            if(row.clientIndex!=subject)continue;
            owner={subject,snap.messageNum,snap.serverTime};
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

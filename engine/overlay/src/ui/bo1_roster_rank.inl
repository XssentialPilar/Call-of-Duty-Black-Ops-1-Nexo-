// Included in ui_emblem.cpp on the main thread only. No drawing, file access
// or remote stats writes here. T5 only allocates the offline DDL for profile 0.
#include <client/client.h>
#include <live/live_storage.h>
#include <live/live_stats.h>
static void BO1_UpdateRosterRank(){
    struct Progress {int rank=-1,prestige=-1;};
    static Progress last[8]{};
    static int profiles[4]={-1,-1,-1,-1};
    static DWORD nextTick=0;
    const DWORD now=GetTickCount();
    const bool due=LONG(now-nextTick)>=0 || !nextTick;
    if(due)nextTick=now+250;
    for(int seat=0;seat<4;++seat){
        const int id=BO1_ProfileAt(seat);
        const bool changed=id!=profiles[seat];
        profiles[seat]=id;
        if(unsigned(id)>=8 || (!due && !changed))continue;
        auto &value=last[id];
        const bool playing=clients && clientConnections && seat<cl_maxLocalClients &&
            CL_GetLocalClientConnectionState(seat)==CA_ACTIVE &&
            !clientConnections[seat].demoplaying && clients[seat].snap.valid;
        if(!playing && id==0 && LiveStorage_OfflineStatsReady(0)){
            const int rank=LiveStats_GetRank(0),prestige=LiveStats_GetPrestige(0);
            if(unsigned(rank)<50 && unsigned(prestige)<16)value={rank,prestige};
        }else if(playing && !changed){
            const auto &cl=clients[seat];
            const int slot=clientConnections[seat].clientNum;
            // A killcam's ps.clientNum may be another player. Match the actual
            // connection and reject stale entries in the native snapshot ring.
            if(unsigned(slot)<18 && BO1_ProfileInGame(slot)==id){
                constexpr unsigned capacity=sizeof cl.parseClients/sizeof cl.parseClients[0];
                static_assert(capacity && !(capacity&(capacity-1)));
                const unsigned start=unsigned(cl.snap.parseClientsNum);
                const unsigned age=unsigned(cl.parseClientsNum)-start;
                const unsigned count=unsigned(cl.snap.numClients);
                if(count<=32 && count<=age && age<capacity){
                    for(unsigned i=0;i<count;++i){
                        const auto &r=cl.parseClients[(start+i)&(capacity-1)];
                        if(r.clientIndex==slot && unsigned(r.rank)<50 && unsigned(r.prestige)<16){
                            value={r.rank,r.prestige};break;
                        }
                    }
                }
            }
        }
        NexoLan::Cards::publishRank(seat,value.rank,value.prestige);
    }
}

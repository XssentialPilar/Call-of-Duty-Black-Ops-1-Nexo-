#include "bo1_guest_stats.h"
#include <client/bo1_lan.h>
#include <client/cl_rank.h>
#include <demo/demo_common.h>
#include <win32/bo1_local.h>
#include <win32/native4_qa.h>
#include <zlib/zlib.h>
#include <deque>
extern bool BO1_LocalEventsActive();
extern void BO1_StageRemote(const unsigned char *,unsigned,unsigned);
namespace GuestStats {
static bool same(const char *a,const char *b){return a && !_stricmp(a,b);}
static Catalog catalog(ddlDef_t *d){
    Catalog c;
    if(!d || !d->structList || d->structCount<=0 || !d->enumList || d->enumCount<=0 ||
       d->size<=0 || unsigned(d->size)>STATS_BUFFER_SIZE*8u-320u)return c;
    c.mix(d->version);c.mix(d->size);
    auto collect=[&](auto &&recurse,int index,unsigned base,unsigned depth)->void{
        if(index<0 || index>=d->structCount || depth>4)return;
        const auto &s=d->structList[index];
        if(!s.members)return;
        for(int j=0;j<s.memberCount;++j){
            const auto &m=s.members[j];
            if(!m.name || m.arraySize<=0 || m.size<=0 || m.size%m.arraySize || m.offset<0 || m.permission!=2)continue;
            if(!depth){
                bool allowed=false;
                for(auto key:{"playerstatslist","challengetier","challengevalue","lifechallengetier","itemstats",
                              "attachments","groupstats","currentgamemodemilestone","playerchallengebygamemode",
                              "playerstatsbygamemode","playerstatsbymap","playerbeststatsbygamemode","personalbests"})
                    if(same(m.name,key))allowed=true;
                if(!allowed)continue;
            }
            // Do not exchange account data, purchases, classes or recent match history.
            if(same(m.name,"purchased") || same(m.name,"new") || same(m.name,"prevscores") ||
               same(m.name,"lbmonthly") || same(m.name,"lbweekly"))continue;
            const unsigned end=unsigned(d->size)+320;
            if(base>end || unsigned(m.offset)>end-base || unsigned(m.size)>end-base-unsigned(m.offset))
                continue;
            unsigned width=unsigned(m.size/m.arraySize);
            for(int i=0;i<m.arraySize;++i){
                unsigned offset=base+unsigned(m.offset)+i*width;
                if(m.type==6){recurse(recurse,m.externalIndex,offset,depth+1);continue;}
                if(unsigned(m.type)>2)continue;
                Kind k=Kind::Counter;
                if(same(m.name,"playerstatslist")){
                    if(unsigned(m.enumIndex)>=unsigned(d->enumCount))continue;
                    const auto &list=d->enumList[m.enumIndex];
                    if(!list.members || i>=list.memberCount || !classifyPlayerStat(list.members[i],k))continue;
                }else if(same(m.name,"isproversionunlocked"))k=Kind::Pro;
                else if(width==5)k=Kind::Tier;
                c.fields.push_back({offset,width,k});
            }
        }
    };
    collect(collect,0,320,0);
    if(!c.finish(STATS_BUFFER_SIZE))return {};
    return c;
}
static unsigned limitXP(){const int n=CL_GetMaxXP();return n>0?unsigned(n):0;}
static unsigned limitCP(){const int n=Dvar_GetInt("scr_codPointsCap");return n>0?unsigned(n):0x7fffffffu;}
struct Local {
    Catalog layout;
    Receiver receiver;
    std::array<Byte,STATS_BUFFER_SIZE> data{};
    bool ready=false;
    netadr_t host{};
    int challenge=0;
};
static Local local;
struct SlotState {
    bool requested=false;
    Catalog layout;
    std::deque<Change> dirty;
    Recipient recipient{};
    unsigned session=0,seq=0;
};
static SlotState peers[32];
static unsigned sessionKey(const customclasses::Header &h){
    return (h.checksum^h.challenge^(h.qport<<8)^0xa7b05311u)|1u;
}
static bool append(std::vector<Byte> &snapshot,const Byte *normal,const Byte *global,ddlDef_t *schema){
    local.layout=catalog(schema);
    std::vector<Byte> packed;
    if(!pack(local.layout,normal,global,packed))return false;
    uLongf n=compressBound(uLong(packed.size()));
    size_t pos=snapshot.size();
    snapshot.resize(pos+n);
    if(compress2(snapshot.data()+pos,&n,packed.data(),uLong(packed.size()),Z_BEST_SPEED)!=Z_OK){
        snapshot.resize(pos);return false;
    }
    snapshot.resize(pos+n);
    local.receiver.values.clear();
    for(auto field:local.layout.fields)
        local.receiver.values.push_back(read(useNormal(field.kind)?normal:global,field));
    return true;
}
static bool seed(SlotState &p,client_t &cl,ddlDef_t *schema,const customclasses::Header &h,const Byte *src,size_t size){
    if(!svs.clients || !p.requested || !NexoLan::hosting() || !NexoLan::gameTransportOwned() ||
       cl.bIsDemoClient || cl.bIsTestClient || cl.header.netchan.remoteAddress.type!=NA_IP ||
       h.qport!=unsigned(cl.header.netchan.qport) || h.challenge!=unsigned(cl.challenge))return false;
    const unsigned slot=unsigned(&cl-svs.clients);
    if(slot>=32 || &peers[slot]!=&p || p.session)return false;
    p.layout=catalog(schema);
    std::vector<Byte> buf(payload(p.layout)+4);
    uLongf n=uLong(buf.size());
    if(!size || size>maxSeed || uncompress(buf.data(),&n,src,uLong(size))!=Z_OK || n!=buf.size())return false;
    if(!unpack(p.layout,buf.data(),n,(Byte*)cl.stats,(Byte*)cl.globalStats,limitXP(),limitCP()))return false;
    p.recipient={slot,h.qport,h.challenge};
    p.session=sessionKey(h);return true;
}
static bool ownsRewards(unsigned slot){
    if(slot>=32 || !svs.clients || !peers[slot].session || !NexoLan::hosting() ||
       !NexoLan::gameTransportOwned())return false;
    const auto &cl=svs.clients[slot];
    return cl.header.netchan.remoteAddress.type==NA_IP && !cl.bIsTestClient && !cl.bIsDemoClient &&
        peers[slot].recipient.matches(slot,unsigned(cl.header.netchan.qport),unsigned(cl.challenge));
}
}
bool BO1_GuestLedger(int slot){
    using namespace GuestStats;
    if(slot!=0 || !local.ready || !NexoLan::gameTransportOwned() || NexoLan::hosting() ||
       Dvar_GetBool("sv_running") || Dvar_GetBool("xblive_basictraining") || Dvar_GetBool("xblive_wagermatch") ||
       Dvar_GetBool("xblive_rankedmatch") || Dvar_GetBool("xblive_theater"))return false;
    auto *cl=CL_GetLocalClientConnection(0);
    return cl && !cl->demoplaying && !Demo_IsPlaying() && cl->challenge==local.challenge && NET_CompareAdr(local.host,cl->serverAddress);
}
void BO1_ReceiveRewards(int slot,const char *packet){
    using namespace GuestStats;
    if(!BO1_GuestLedger(slot) || !LiveStorage_OfflineStatsReady(0))return;
    Change changes[maxBatch];unsigned count=0;
    auto &r=local.receiver;r.xpCap=limitXP();r.cpCap=limitCP();
    if(!r.accept(local.layout,packet,local.data.data(),changes,count)){
        if(N4_BackgroundTest())BO1_Trace("MP rewards rejected");
        return;
    }
    for(unsigned i=0;i<count;++i){
        const auto &f=local.layout.fields[changes[i].id];
        BO1_StageRemote(local.data.data(),f.offset,f.bits);
    }
    if(N4_BackgroundTest())BO1_Trace(va("MP rewards received %u",count));
}
void BO1_QueueReward(unsigned slot,const ddlState_t *s,unsigned from,unsigned value){
    using namespace GuestStats;
    if(slot>=32 || !s || s->absoluteOffset<0 || !s->member || s->member->permission!=2)return;
    auto &p=peers[slot];
    if(!ownsRewards(slot))return;
    const auto id=p.layout.find(unsigned(s->absoluteOffset)+320);
    if(id>=p.layout.fields.size())return;
    const auto &f=p.layout.fields[id];
    if(!mutableReward(f.kind) || (f.kind!=Kind::Counter && value<from))return;
    for(auto &x:p.dirty)if(x.id==id){x.to=value;return;}
    p.dirty.push_back({id,from,value});
}
void BO1_FlushRewards(unsigned slot){
    using namespace GuestStats;
    if(!ownsRewards(slot))return;
    auto &p=peers[slot];auto &cl=svs.clients[slot];
    if(p.seq==0xffffffffu || p.dirty.empty() || cl.header.state!=CS_ACTIVE ||
       unsigned(cl.reliableSequence)-unsigned(cl.reliableAcknowledge)>=8u)return;
    Change batch[maxBatch];unsigned count=0;
    while(count<maxBatch && !p.dirty.empty()){batch[count++]=p.dirty.front();p.dirty.pop_front();}
    auto payload=encode(p.session,++p.seq,batch,count);
    if(N4_BackgroundTest())BO1_Trace(va("MP rewards sent %u",count));
    SV_SendServerCommand(&cl,SV_CMD_RELIABLE,"nxpr %s",payload.c_str());
}
bool BO1_OfferProgress(client_t *client){
    if(!client || !svs.clients || client->bIsTestClient || client->bIsDemoClient ||
       client->header.netchan.remoteAddress.type!=NA_IP)return false;
    const unsigned slot=unsigned(client-svs.clients);
    return slot<32 && GuestStats::peers[slot].requested;
}

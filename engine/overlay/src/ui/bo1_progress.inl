#ifdef KISAK_MP
#include <cgame/cg_draw_names.h>
#include <client/cl_rank.h>
extern bool BO1_LocalEventsActive();
extern bool BO1_GuestLedger(int);
#include <ddl/ddl_api.h>
#include <live/live_storage.h>
#include <live/live_stats.h>
#endif
#include "bo1_profile_name.h"
#include <atomic>
#include <set>
#include <string>
#include "bo1_feedback.h"
#include "bo1_profile_checkpoint.h"
#include "bo1_match_progress.h"
#include <bgame/bg_misc.h>
#include <bgame/bg_weapons_def.h>
#include <cgame_mp/cg_main_mp.h>
namespace bo1pad {
namespace records {
#ifdef KISAK_SP
constexpr unsigned mode=0;
#else
constexpr unsigned mode=1;
#endif
static int chosen[4]={0,1,2,3};
static char names[8][17];
static store::Book book;
static store::Checkpoint periodic;
static store::Snapshot initial;
static bool dirty,active;
static Match match;
static DWORD retryAt;
static void flush();
static DWORD nextWrite,pauseSince;
static bool inPause,checkpointed;
static int freeId(int id,int count) {
    for(int i=0;i<8;++i) {
        bool available=true;
        for(int j=0;j<count;++j) if(chosen[j]==id) available=false;
        if(available) return id;
        id=(id+1)%8;
    }
    return -1;
}
static void rotate(int k,int count) {
    if(k>=0 && k<count && !active) chosen[k]=freeId((chosen[k]+1)%8,count);
}
static void select(int k) {chosen[k]=freeId(k,k);}
#include "bo1_player_prefs.inl"
static void begin() {
    if(active)return;
    if(dirty){flush();if(dirty)return;}
    if(!book.load(BO1_Home(),mode)) {
        retryAt=GetTickCount()+3000;
        BO1_Trace("profiles unavailable, preservation mode");return;
    }
    initial=book.data;
    active=true;retryAt=0;nextWrite=GetTickCount()+3500;
    match={};
    inPause=checkpointed=false;
}
static void completed(bool wait) {
    const auto result=periodic.collect(book,dirty,wait);
    if(result==store::Checkpoint::Result::Saved){
        retryAt=0;
        BO1_Trace("profiles verified");
    }else if(result==store::Checkpoint::Result::Failed){
        retryAt=nextWrite=GetTickCount()+3000;
        BO1_Trace("profiles save pending");
    }
}
static void flush() {
    if(periodic.busy()){
        completed(true);
        if(periodic.busy())return; // Never race a writer if the wait failed.
    }
    if(!dirty) return;
    if(book.commit(book.data)) {dirty=false;retryAt=0;BO1_Trace("profiles verified");}
    else {retryAt=GetTickCount()+3000;BO1_Trace("profiles save pending");}
}
#ifdef KISAK_MP
// These private matches have no ranked service. Pay only fresh, validated
// primary-seat score. Use T5's native rank thresholds and wallet, leaving
// prestige, challenge state and every purchase flag to their own systems.
static bool earn(int points){
    if(points<=0 || points>10000 || !LiveStorage_OfflineStatsReady(0) ||
       Dvar_GetBool("xblive_basictraining") || Dvar_GetBool("xblive_rankedmatch"))return false;
    auto *normal=LiveStorage_GetPersStatsBuffer(0,STATS_LOCATION_NORMAL,1);
    auto *global=LiveStorage_GetPersStatsBuffer(0,STATS_LOCATION_GLOBAL,1);
    const auto *root=LiveStats_GetRootDDLState();
    ddlState_t xp{},cp{};
    if(!normal || !global || !root || !DDL_MoveTo(root,&xp,2,"PlayerStatsList","RANKXP") ||
       !DDL_MoveTo(root,&cp,2,"PlayerStatsList","CODPOINTS"))return false;
    char *base=reinterpret_cast<char*>(normal->statsBuffer);
    char *account=reinterpret_cast<char*>(global->statsBuffer);
    const int oldXP=DDL_GetInt(&xp,account), oldMirror=DDL_GetInt(&xp,base), wallet=DDL_GetInt(&cp,base);
    const int limit=CL_GetMaxXP();
    if(oldXP<0 || oldXP>limit || limit<=0 || wallet<0)return false;
    const int nextXP=oldXP+(points<limit-oldXP?points:limit-oldXP);
    const int before=CL_GetRankForXp(oldXP),after=CL_GetRankForXp(nextXP);
    if(unsigned(before)>=50 || unsigned(after)>=50 || after<before)return false;
    const double scale=Dvar_GetFloat("scr_codpointsxpscale");
    if(!(scale>=0 && scale<=10))return false;
    int reward=int(points*scale+.5);
    for(int rank=before+1;rank<=after;++rank){
        const char *s=CL_GetRankData(rank,MP_RANKTABLE_CP);
        const int bonus=s?std::atoi(s):0;
        if(bonus>0 && bonus<=100000)reward+=bonus;
    }
    const int cap=Dvar_GetInt("scr_codPointsCap");
    if(cap>0 && reward>cap-wallet)reward=cap>wallet?cap-wallet:0;
    if(reward<0 || wallet>0x7fffffff-reward)return false;
    if(!DDL_SetInt(&xp,nextXP,account) || !DDL_SetInt(&xp,nextXP,base) ||
       !DDL_SetInt(&cp,wallet+reward,base) ||
       DDL_GetInt(&xp,account)!=nextXP || DDL_GetInt(&xp,base)!=nextXP ||
       DDL_GetInt(&cp,base)!=wallet+reward){
        DDL_SetInt(&xp,oldXP,account);DDL_SetInt(&xp,oldMirror,base);DDL_SetInt(&cp,wallet,base);
        return false;
    }
    if(N4_BackgroundTest())BO1_Trace(va("MP progression XP %d -> %d rank %d -> %d CP %d -> %d",oldXP,nextXP,before,after,wallet,wallet+reward));
    return true;
}
#endif
static void score(int k,int subject) {
    // Solo Zombies shows the chosen host in the survivor list. Ordinary MP
    // and single-seat LAN/Online always belong to this PC's primary profile.
    const bool useSlot=match.source==Source::Split || (mode==0 && match.source==Source::Local);
    const int id=useSlot?chosen[k]:0;
    if(unsigned(id)>=8)return;
    dirty|=match.sample(k,subject,clients[k],initial.user[id],book.data.user[id]);
#ifdef KISAK_MP
    if(k==0 && match.earned){
        const int delta=match.earned;
        match.earned=0;
        // A listen host receives actual GSC rewards. Never also credit its score.
        if((Dvar_GetBool("sv_running") && BO1_LocalEventsActive()) || BO1_GuestLedger(0))return;
        if(!earn(delta) && N4_BackgroundTest())BO1_Trace("MP score excluded");
    }
#endif
}
}
const char *primaryAlias() noexcept {
    return records::localProfiles::primary.load(std::memory_order_acquire);
}
void importProfileNames(const TemporaryNames *source) {
    // Called at startup or while the receiving frontend is still parked.
    if(!records::active)records::localProfiles::restore(source);
}
void exportProfileNames(TemporaryNames &dest) {
    memcpy(dest,records::localProfiles::temporary,sizeof dest);
}
const char *profileName(int slot) {
    if(!CL_SplitScreenSessionRequested() || unsigned(slot)>=4 || slot>=N4_Count()) return nullptr;
    auto *name=records::names[records::chosen[slot]];
    return *name ? name : nullptr;
}
bool flushProfiles() {
    records::flush();
    return !records::dirty && !records::periodic.busy();
}
void finishProfiles() {
    records::flush();records::active=false;records::match={};
}
float consumeShake(int slot);
struct Feedback {
    bool valid;
    int subject,time,damage,port;
    unsigned short seq[2];
    int nextShake;
};
static Feedback last[4];
static signal::Mixer mixers[4];
void stopFeedback(){
    for(int i=0;i<4;++i) {
        if(last[i].valid)pulse(last[i].port,0,0,0);
        last[i]={};mixers[i]={};
        consumeShake(i);
    }
}
static void effect(int k,int p,const playerState_s &ps,int time,bool enabled,DWORD now,bool hurt) {
    auto &f=last[k];
    auto &motors=mixers[k];
    using Mix=signal::Mixer;
    auto send=[p](WORD lo,WORD hi,DWORD ms){pulse(p,lo,hi,ms);};
    const bool same=enabled && f.valid && f.port==p && f.subject==ps.clientNum
        && time>=f.time && time-f.time<=500;
    if(!same){
        if(f.valid)pulse(f.port,0,0,0);
        motors={};
    }
    if(same && time==f.time){
        if(motors.running)motors.tick(now,send);
        return;
    }
    const float shake=consumeShake(k);
    int next=same?f.nextShake:0;
    unsigned short seq[]={static_cast<unsigned short>(ps.predictableEventSequence),static_cast<unsigned short>(ps.unpredictableEventSequence)};
    if(same) {
        if(hurt || (ps.damageEvent!=f.damage && ps.damageCount>0))
            motors.add(Mix::Damage,now,44000,25000,145);
        for(int q=0;q<2;++q) {
            int n=static_cast<unsigned short>(seq[q]-f.seq[q]);
            if(n>4)continue;
            for(;n>0;--n) {
                const int j=(seq[q]-n)&3;
                const int ev=q ? ps.unpredictableEvents[j] : ps.predictableEvents[j];
                if(ev>=EV_FIRE_WEAPON && ev<=EV_FIRE_WEAPON_LASTSHOT_LEFT)
                {
                    const bool left=ev==EV_FIRE_WEAPON_LEFT || ev==EV_FIRE_WEAPON_LASTSHOT_LEFT;
                    const bool empty=ev==EV_FIRE_WEAPON_LASTSHOT || ev==EV_FIRE_WEAPON_LASTSHOT_LEFT;
                    const unsigned index=ps.weapon;
                    const auto *gun=index && index<BG_GetNumWeapons()?BG_GetWeaponDef(index):nullptr;
                    const auto shot=signal::recoil(gun?int(gun->weapClass):0,gun?int(gun->fireType):0,
                        gun?gun->iFireTime:110,left,empty,ps.fWeaponPosFrac>.7f);
                    motors.add(left?Mix::LeftShot:Mix::RightShot,now,shot.low,shot.high,shot.duration);
                    triggerKick(p,left,shot.force,shot.duration);
                }
                else if(ev==EV_RELOAD_END || ev==EV_RELOAD_ADDAMMO)
                    motors.add(Mix::Action,now,ev==EV_RELOAD_ADDAMMO?14700:6200,ev==EV_RELOAD_ADDAMMO?5200:14500,46);
                else if(ev==EV_MELEE_HIT || ev==EV_MELEE_BLOOD)
                    motors.add(Mix::Action,now,31500,18500,95);
                else if(ev==EV_USE_OFFHAND)
                    motors.add(Mix::Action,now,18500,7800,55);
                else if(ev>=EV_LANDING_FIRST && ev<=EV_LANDING_PAIN_LAST)
                    motors.add(Mix::Motion,now,26000,4900,90);
                else if(ev==EV_MANTLE || ev==EV_JUMP)
                    motors.add(Mix::Motion,now,7900,3200,44);
            }
        }
        if(shake>.025f && time>=next) {
            motors.add(Mix::Shake,now,WORD(shake*52000),WORD(shake*22000),92);
            next=time+65;
        }
        motors.tick(now,send);
    }
    f={enabled,ps.clientNum,time,ps.damageEvent,p,{seq[0],seq[1]},next};
}
void progressFrame() {
    if(records::periodic.busy())records::completed(false);
    const bool split=CL_SplitScreenSessionRequested();
    if(BO1_Standby()){
        if(records::active)finishProfiles();
        return;
    }
    const bool visible=IN_IsForegroundWindow() && !N4_BackgroundTest();
    const bool stoppedWorld=Dvar_GetInt("cl_paused")!=0;
    const bool rumble=gpad_rumble && gpad_rumble->current.enabled && !stoppedWorld;
    const bool connected=clients && clientConnections && cl_maxLocalClients>0;
    const bool snapshot=connected && clients[0].snap.valid;
    const bool menu=snapshot && Com_IsMenuLevel(nullptr);
    const bool loaded=snapshot && !menu;
    const DWORD now=GetTickCount();
    // Light feedback must work even with vibration switched off.
    struct LightSample { bool valid; int port,client,time,event,health; };
    static LightSample samples[4]{};
    bool used[4]{};
    // Keep the book open through transient gaps in the snapshot stream. A
    // split lobby may already have opened it before the map has loaded.
    using records::Source;
    const auto state=connected?CL_GetLocalClientConnectionState(0):CA_DISCONNECTED;
    const bool playing=loaded && state==CA_ACTIVE;
    const bool replay=playing && (clientConnections[0].demoplaying || Demo_IsPlaying());
    const bool network=NexoLan::gameTransportOwned();
    const bool local=playing && !split && !network;
    const unsigned serverId=playing?unsigned(clients[0].serverId):0;
    auto source=records::sourceFor(playing,replay,split,network,
        network && NexoLan::alias(0),local && Dvar_GetBool("sv_running"),
        local && clientConnections[0].serverAddress.type==NA_LOOPBACK,
        local && CL_SplitScreenCanStartMap(Dvar_GetString("mapname")));
    // A listen host may release its transport before the engine retires the
    // last loopback snapshot. It must not count twice as a new local match.
    if(source==Source::Local && records::match.source==Source::Network &&
       !records::match.changed(Source::Network,serverId))source=Source::None;
    if(records::match.source!=Source::None && (menu || state==CA_DISCONNECTED || replay ||
       records::match.changed(source,serverId)))finishProfiles();
    if(!records::active && (!records::retryAt || LONG(now-records::retryAt)>=0)){
        if(records::dirty)records::flush();
        if(source!=Source::None && !records::dirty)records::begin();
    }
    const bool sample=source!=Source::None && records::active;
    if(sample)records::match.bind(source,serverId);
    for(int k=0;k<4;++k) {
        int p=split ? N4_Port(k) : k ? -1 : host();
        const bool assigned=unsigned(p)<4 && (!k || (split && k<N4_Count())) && GPad_IsActive(p);
        const bool foreground=visible || (assigned && virtualInput(p));
        const bool feedback=assigned && loaded && foreground && rumble && !paused(k);
        bool hit=false;
        if(assigned){
            used[p]=true;
            auto &previous=samples[k];
            int hp=-1;
            if(loaded && k<cl_maxLocalClients && (!k || CL_IsSplitGuest(k)) &&
               CL_GetLocalClientConnectionState(k)==CA_ACTIVE && clients[k].snap.valid){
                auto &s=clients[k].snap.ps;
                if(s.clientNum==clientConnections[k].clientNum){
                    hp=s.stats[2]>0 ? int(100.f*s.stats[0]/s.stats[2]) : s.stats[0];
                    if(hp<0)hp=0;
                    const int stamp=clients[k].snap.serverTime;
                    hit=foreground && previous.valid && previous.port==p && previous.client==s.clientNum &&
                        stamp>previous.time && stamp-previous.time<1000 && previous.health>0 &&
                        ((s.damageCount>0 && s.damageEvent!=previous.event) || hp<previous.health);
                    previous={foreground && !stoppedWorld && !paused(k),p,s.clientNum,stamp,s.damageEvent,hp};
                }
            }
            if(hp<0)previous={};
            light(p,k,hp,hit,paused(k)||stoppedWorld,foreground,now);
        }else samples[k]={};
        const bool track=sample && (!k || (split && k<N4_Count()));
        if(!feedback && !track && !last[k].valid) continue;
        if(!connected || k>=cl_maxLocalClients || (k && (!split || k>=N4_Count() || !CL_IsSplitGuest(k))) ||
           CL_GetLocalClientConnectionState(k)!=CA_ACTIVE || !clients[k].snap.valid) {
            if(last[k].valid) pulse(last[k].port,0,0,0);
            last[k]={};mixers[k]={};consumeShake(k);continue;
        }
        const auto &snap=clients[k].snap;
        const int id=clientConnections[k].clientNum;
        const bool own=unsigned(id)<32 && id==snap.ps.clientNum;
        if(track)records::score(k,id);
        if(feedback || last[k].valid)effect(k,p,snap.ps,snap.serverTime,feedback && own,now,hit);
    }
    for(int i=0;i<4;i++)if(!used[i])light(i,i,-1,false,false,visible,now);
    if(sample){
        // Allow the automatic preferences and stats pass to finish before
        // committing profiles. A single open menu cannot trigger a flush.
        const bool stopped=unanimous() && sv_paused && sv_paused->current.integer &&
            cl_paused && cl_paused->current.integer;
        if(stopped && !records::inPause){
            records::pauseSince=now;
            records::checkpointed=false;
        }
        records::inPause=stopped;
        const bool checkpoint=stopped && !records::checkpointed && now-records::pauseSince>=650u;
        bool ending=clients[0].snap.ps.pm_type==5;
#ifdef KISAK_SP
        ending|=bo1zm::match.active();
#endif
        if(records::dirty && (!records::retryAt || LONG(now-records::retryAt)>=0) &&
           (ending || checkpoint || (!stopped && LONG(now-records::nextWrite)>=0))){
            // Only the timed, in-play checkpoint may run in the background.
            // A pause, results screen, handoff or exit must drain the writer
            // and include any scores sampled since the copy was made.
            if(!ending && !checkpoint && records::periodic.busy())return;
            const bool queued=!ending && !checkpoint &&
                records::periodic.submit(records::book);
            if(!queued)records::flush();
            // A failed pause checkpoint must be retried even while paused.
            records::checkpointed=!records::dirty;
            records::nextWrite=now+(!queued && records::dirty?3000:15000);
        }
    }
}
}

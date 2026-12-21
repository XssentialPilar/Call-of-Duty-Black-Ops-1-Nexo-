#include "bo1_feedback.h"
#include "bo1_profile_store.h"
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
static store::Snapshot initial;
static bool dirty,active,started[4],networkSingle;
static DWORD retryAt;
static void flush();
static DWORD nextWrite,nextSample,pauseSince;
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
static void setup() {
    char ini[MAX_PATH];
    if(snprintf(ini,sizeof ini,"%s\\mandos.ini",BO1_Home())>=MAX_PATH) return;
    for(int i=0;i<8;++i) {
        char key[]="P1";key[1]+=i;
        char buf[64]{};
        GetPrivateProfileStringA("Profiles",key,"",buf,sizeof buf,ini);
        if(!i && !*buf) snprintf(buf,sizeof buf,"%.16s",Dvar_GetString("name"));
        size_t n=0;
        for(const unsigned char c:buf) {
            if(!c || n==16) break;
            if((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_' || c=='-') names[i][n++]=char(c);
        }
        names[i][n]=0;
        bool duplicate=false;
        for(int j=0;j<i;++j) if(!_stricmp(names[j],names[i])) duplicate=true;
        if(n<3 || duplicate) {
            for(int a=i+1;;++a) {
                snprintf(names[i],sizeof names[i],"Player%d",a);
                bool ok=true;
                for(int j=0;j<i;++j) if(!_stricmp(names[j],names[i])) ok=false;
                if(ok) break;
            }
        }
    }
    for(int i=0;i<4;i++) chosen[i]=i;
}
static void begin() {
    if(active)return;
    if(dirty){flush();if(dirty)return;}
    if(!book.load(BO1_Home(),mode)) {BO1_Trace("profiles unavailable, preservation mode");return;}
    initial=book.data;
    active=true;nextSample=0;nextWrite=GetTickCount()+3500;
    inPause=checkpointed=false;
    for(bool &b:started) b=false;
}
static void flush() {
    if(!dirty) return;
    if(book.commit(book.data)) {dirty=false;retryAt=0;BO1_Trace("profiles verified");}
    else {retryAt=GetTickCount()+3000;BO1_Trace("profiles save pending");}
}
static unsigned add(unsigned a,int b) {
    return b<=0 ? a : 0xffffffffu-a<unsigned(b) ? 0xffffffffu : a+unsigned(b);
}
static void score(int k,int subject) {
    const auto *world=CG_GetLocalClientGlobals(0);
    if(!world || unsigned(subject)>=sizeof world->bgs.clientinfo/sizeof world->bgs.clientinfo[0])return;
    const auto &ci=world->bgs.clientinfo[subject];
    if(!ci.infoValid) return;
    int id=networkSingle?0:chosen[k];
    if(unsigned(id)>=8)return;
    auto &dst=book.data.user[id];
    const auto &base=initial.user[id];
    auto old=dst;
    if(!started[k]) {dst.sessions=add(base.sessions,1);started[k]=true;}
    auto update=[](unsigned &d,unsigned n){if(n>d) d=n;};
    update(dst.bestScore,add(0,ci.score.score));
    update(dst.kills,add(base.kills,ci.score.kills));
    update(dst.assists,add(base.assists,ci.score.assists));
    update(dst.deaths,add(base.deaths,ci.score.deaths));
    dirty|=memcmp(&old,&dst,sizeof dst)!=0;
}
}
const char *profileName(int slot) {
    if(!CL_SplitScreenSessionRequested() || unsigned(slot)>=4 || slot>=N4_Count()) return nullptr;
    auto *name=records::names[records::chosen[slot]];
    return *name ? name : nullptr;
}
void finishProfiles() {
    records::flush();records::active=records::networkSingle=false;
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
    const bool split=CL_SplitScreenSessionRequested();
    if(BO1_Standby())return;
    const bool visible=IN_IsForegroundWindow() && !N4_BackgroundTest();
    const bool stoppedWorld=Dvar_GetInt("cl_paused")!=0;
    const bool rumble=gpad_rumble && gpad_rumble->current.enabled && !stoppedWorld;
    const bool loaded=clients && clientConnections && clients[0].snap.valid && !Com_IsMenuLevel(nullptr);
    const DWORD now=GetTickCount();
    // Light feedback must work even with vibration switched off.
    struct LightSample { bool valid; int port,client,time,event,health; };
    static LightSample samples[4]{};
    bool used[4]{};
    // A remote player owns the primary profile on that PC. Only use an
    // authenticated NEXO game channel, never the lobby, alias or server slot
    // as a durable identity. Split sessions keep their chosen local profiles.
    const bool network=NexoLan::gameTransportOwned();
    const bool single=!split && network && loaded && NexoLan::alias(0) &&
                      CL_GetLocalClientConnectionState(0)==CA_ACTIVE;
    if(records::networkSingle && (!network || split))finishProfiles();
    if(!records::active && (!records::retryAt || LONG(now-records::retryAt)>=0)){
        if(records::dirty)records::flush();
        if(single && !records::dirty){
            records::begin();
            records::networkSingle=records::active;
            if(!records::active)records::retryAt=now+3000;
        }
    }
    const bool sample=(split || single) && loaded && records::active && (!records::nextSample || LONG(now-records::nextSample)>=0);
    if(sample) records::nextSample=now+200;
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
            if(loaded && (!k || CL_IsSplitGuest(k)) &&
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
        if(!feedback && !sample && !last[k].valid) continue;
        if((k && (!split || k>=N4_Count() || !CL_IsSplitGuest(k))) || !clients || !clientConnections ||
           CL_GetLocalClientConnectionState(k)!=CA_ACTIVE || !clients[k].snap.valid) {
            if(last[k].valid) pulse(last[k].port,0,0,0);
            last[k]={};mixers[k]={};consumeShake(k);continue;
        }
        const auto &snap=clients[k].snap;
        const int id=clientConnections[k].clientNum;
        const bool own=unsigned(id)<32 && id==snap.ps.clientNum;
        if(sample && own && (snap.ps.pm_type==0 || records::started[k])) records::score(k,id);
        effect(k,p,snap.ps,snap.serverTime,feedback && own,now,hit);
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
        if(records::dirty && (checkpoint || (!stopped && LONG(now-records::nextWrite)>=0))){
            records::flush();
            records::checkpointed=true;
            records::nextWrite=now+(records::dirty?3000:15000);
        }
    }
}
}

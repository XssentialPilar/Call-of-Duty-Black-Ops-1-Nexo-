#include "bo1_profile_store.h"
#include <bgame/bg_misc.h>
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
static bool dirty,active,started[4];
static DWORD nextWrite,nextSample;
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
    if(active || dirty) return;
    if(!book.load(BO1_Home(),mode)) {BO1_Trace("profiles unavailable, preservation mode");return;}
    initial=book.data;
    active=true;nextWrite=nextSample=0;
    for(bool &b:started) b=false;
}
static void flush() {
    if(!dirty) return;
    if(book.commit(book.data)) {dirty=false;BO1_Trace("profiles verified");}
    else BO1_Trace("profiles save pending");
}
static unsigned add(unsigned a,int b) {
    return b<=0 ? a : 0xffffffffu-a<unsigned(b) ? 0xffffffffu : a+unsigned(b);
}
static void score(int k,int subject) {
    const auto &ci=CG_GetLocalClientGlobals(0)->bgs.clientinfo[subject];
    if(!ci.infoValid) return;
    int id=chosen[k];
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
    records::flush();records::active=false;
}
float consumeShake(int slot);
struct Feedback {
    bool valid;
    int subject,time,damage,port;
    unsigned short seq[2];
    int nextShake;
};
static Feedback last[4];
static void effect(int k,int p,const playerState_s &ps,int time,bool enabled) {
    auto &f=last[k];
    if(f.valid && time==f.time && f.subject==ps.clientNum && p==f.port && enabled) return;
    const float shake=consumeShake(k);
    int next=f.valid && f.time<=time ? f.nextShake : 0;
    unsigned short seq[]={static_cast<unsigned short>(ps.predictableEventSequence),static_cast<unsigned short>(ps.unpredictableEventSequence)};
    if(enabled && f.valid && f.port==p && f.subject==ps.clientNum && time>f.time && time-f.time<=500) {
        WORD low=0,high=0;DWORD duration=0;
        auto mix=[&](WORD l,WORD h,DWORD ms) {
            if(l>low)low=l;if(h>high)high=h;if(ms>duration)duration=ms;
        };
        if(ps.damageEvent!=f.damage && ps.damageCount>0) mix(44000,25000,145);
        for(int q=0;q<2;++q) {
            int n=static_cast<unsigned short>(seq[q]-f.seq[q]);
            if(n>4) continue;
            for(;n>0;--n) {
                int j=(seq[q]-n)&3;
                int ev=q ? ps.unpredictableEvents[j] : ps.predictableEvents[j];
                if(ev>=EV_FIRE_WEAPON && ev<=EV_FIRE_WEAPON_LASTSHOT_LEFT) mix(19500,33000,76);
                if(ev==EV_RELOAD_END || ev==EV_RELOAD_ADDAMMO) mix(7500,14200,46);
                if(ev>=EV_LANDING_FIRST && ev<=EV_LANDING_PAIN_LAST) mix(26000,4900,90);
                if(ev==EV_MANTLE || ev==EV_JUMP) mix(7900,3200,44);
            }
        }
        if(shake>.025f && time>=next) {
            mix(WORD(shake*52000),WORD(shake*22000),92);
            next=time+65;
        }
        if(duration){
            pulse(p,low,high,duration);
            if(next<time+int(duration)-18)next=time+int(duration)-18;
        }
    }
    f={enabled,ps.clientNum,time,ps.damageEvent,p,{seq[0],seq[1]},next};
}
void progressFrame() {
    const bool split=CL_SplitScreenSessionRequested();
    const bool visible=IN_IsForegroundWindow() && !N4_BackgroundTest();
    const bool rumble=visible && gpad_rumble && gpad_rumble->current.enabled && !Dvar_GetInt("cl_paused");
    const DWORD now=GetTickCount();
    // Light feedback must work even with vibration switched off.
    struct LightSample { bool valid; int port,client,time,event,health; };
    static LightSample samples[4]{};
    bool used[4]{};
    const bool sample=split && records::active && (!records::nextSample || LONG(now-records::nextSample)>=0);
    if(sample) records::nextSample=now+200;
    for(int k=0;k<4;++k) {
        int p=split ? N4_Port(k) : k ? -1 : host();
        const bool feedback=rumble && p>=0 && !paused(k) && GPad_IsActive(p);
        if(unsigned(p)<4 && (!k || (split && k<N4_Count()))){
            used[p]=true;
            auto &previous=samples[k];
            int hp=-1;
            bool hit=false;
            if(clients && clientConnections && (!k || CL_IsSplitGuest(k)) &&
               CL_GetLocalClientConnectionState(k)==CA_ACTIVE && clients[k].snap.valid){
                auto &s=clients[k].snap.ps;
                if(s.clientNum==clientConnections[k].clientNum){
                    hp=s.stats[2]>0 ? int(100.f*s.stats[0]/s.stats[2]) : s.stats[0];
                    if(hp<0)hp=0;
                    const int stamp=clients[k].snap.serverTime;
                    hit=visible && previous.valid && previous.port==p && previous.client==s.clientNum &&
                        stamp>previous.time && stamp-previous.time<1000 && previous.health>0 &&
                        ((s.damageCount>0 && s.damageEvent!=previous.event) || hp<previous.health);
                    previous={visible,p,s.clientNum,stamp,s.damageEvent,hp};
                }
            }
            if(hp<0)previous={};
            light(p,k,hp,hit,paused(k)||Dvar_GetInt("cl_paused"),visible,now);
        }else samples[k]={};
        if(!feedback && !sample && !last[k].valid) continue;
        if((k && (!split || k>=N4_Count() || !CL_IsSplitGuest(k))) || !clients || !clientConnections ||
           CL_GetLocalClientConnectionState(k)!=CA_ACTIVE || !clients[k].snap.valid) {
            if(last[k].valid) pulse(last[k].port,0,0,0);
            last[k]={};continue;
        }
        const auto &snap=clients[k].snap;
        const int id=clientConnections[k].clientNum;
        const bool own=unsigned(id)<32 && id==snap.ps.clientNum;
        if(sample && own && (snap.ps.pm_type==0 || records::started[k])) records::score(k,id);
        if(last[k].valid && (!feedback || !own || last[k].port!=p)) pulse(last[k].port,0,0,0);
        effect(k,p,snap.ps,snap.serverTime,feedback && own);
    }
    for(int i=0;i<4;i++)if(!used[i])light(i,i,-1,false,false,visible,now);
    if(sample && records::dirty && (!records::nextWrite || LONG(now-records::nextWrite)>=0)) {
        records::flush();records::nextWrite=now+60000;
    }
}
}

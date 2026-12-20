// Reuse SV_BotThink, navigation, sight, weapon, reload and usercmd dispatch.
// In co-op only living actors may be threats. Human slots are rescue goals.
#include <game_mp/g_utils_mp.h>
#include <clientscript/cscr_stringlist.h>
#include <bgame/bg_animation.h>
#include <bgame/bg_mantle.h>
#include "bo1_tactics.h"

namespace Survivors {
static const char *modelKey(int index){
    return index ? SL_ConvertToString(G_ModelName(index),SCRIPTINSTANCE_SERVER) : "";
}
static void identify(client_t *bot,int id){
    auto *e=bot->gentity;
    const char *name=roleName(modelKey(e->model));
    if(!name)for(auto part:e->attachModelNames){
        name=roleName(modelKey(part));
        if(name)break;
    }
    static const char *fallback[]={"","Survivor 1","Survivor 2","Survivor 3"};
    if(!name)name=fallback[id];
    auto &session=e->client->sess;
    if(!strcmp(session.cs.name,name) && !session.cs.clanAbbrev[0] && !strcmp(bot->name,name))return;
    Info_SetValueForKey(bot->userinfo,"name",name);
    Info_SetValueForKey(bot->userinfo,"clanAbbrev","");
    I_strncpyz(bot->name,name,sizeof bot->name);
    I_strncpyz(session.cs.name,name,sizeof session.cs.name);
    I_strncpyz(session.newnetname,name,sizeof session.newnetname);
    session.cs.clanAbbrev[0]=0;
    auto &ci=level_bgs.clientinfo[id];
    I_strncpyz(ci.name,name,sizeof ci.name);
}
struct Brain {
    int next,seen,patient,report,shots,walk,melee,nextFire;
    int target,crowd,knives,holds,formation,evades;
    int moveUntil,aimTime;
    float retreat[2];
};
static Brain brain[4];
static float dist(const gentity_s *a,const gentity_s *b){
    float sum=0;
    for(int k=0;k<3;++k){float d=a->r.currentOrigin[k]-b->r.currentOrigin[k];sum+=d*d;}
    return sum;
}
// Probe a corridor and footing at the destination before suggesting a
// movement goal. The engine still chooses a path and resolves collisions.
static bool stepClear(const gentity_s *self,float *dest){
    float start[3],end[3];
    for(int k=0;k<3;++k){start[k]=self->r.currentOrigin[k];end[k]=dest[k];}
    start[2]+=4;end[2]+=4;
    const float mins[]={-13,-13,0},maxs[]={13,13,54};
    trace_t tr{};
    col_context_t context;
    G_TraceCapsule(&tr,start,mins,maxs,end,self->s.number,0x810011,&context);
    if(tr.startsolid || tr.allsolid || tr.fraction<1.f)return false;
    float floor[]={end[0],end[1],end[2]-32};
    G_TraceCapsule(&tr,end,mins,maxs,floor,self->s.number,0x810011,&context);
    if(tr.startsolid || tr.allsolid || tr.fraction>=1 || tr.normal.vec.v[2]<.69f)return false;
    dest[2]=end[2]-32*tr.fraction;
    return true;
}
static bool friendlyInLine(const gentity_s *self,const gentity_s *enemy){
    const auto *org=self->r.currentOrigin,*target=enemy->r.currentOrigin;
    float eye[]={org[0],org[1],org[2]+self->client->ps.viewHeightCurrent};
    float chest[]={target[0],target[1],target[2]+enemy->r.maxs[2]*.55f};
    for(int i=0;i<=count && i<com_maxclients->current.integer;++i){
        auto *p=svs.clients[i].gentity;
        if(!p || p==self || !p->r.inuse || !p->client || p->health<=0)continue;
        if(crosses(eye,chest,p->r.currentOrigin,p->r.maxs[2]))return true;
    }
    return false;
}
static void formation(Brain &s,client_t *bot,int id,const gentity_s *anchor,bool rescue){
    if(!anchor || !anchor->r.inuse || !anchor->client)return;
    const auto *home=anchor->r.currentOrigin;
    const auto &ps=anchor->client->ps;
    const float speed=ps.velocity[0]*ps.velocity[0]+ps.velocity[1]*ps.velocity[1];
    if(s.patient>=0 || speed>90*90 || dist(bot->gentity,anchor)>340*340){
        SV_BotSetScriptGoal(bot,home,s.patient>=0?25.f:65.f+12*id);return;
    }
    // Flanks and rear guard around a stationary leader or a downed teammate.
    float angles[]={0,ps.viewangles[1],0},forward[3],right[3];
    AngleVectors(angles,forward,right,nullptr);
    const float spread=rescue?82.f:74.f+22.f*skill;
    for(int attempt=0;attempt<2;++attempt){
        float goal[]={home[0],home[1],home[2]};
        float side=(id==1?-1.f:id==2?1.f:0.f)*(attempt?.52f:1.f);
        float back=id==3?(attempt?.50f:1.f):.28f;
        for(int k=0;k<2;++k)goal[k]+=spread*(side*right[k]-back*forward[k]);
        if(!stepClear(anchor,goal))continue;
        SV_BotSetScriptGoal(bot,goal,34.f);++s.formation;return;
    }
    SV_BotSetScriptGoal(bot,home,65.f+12*id);
}
static void chooseTarget(bot_info_t *info,client_t *bot,int id){
    auto &state=brain[id];
    if(bot->lastUsercmd.serverTime<=0 || state.next>svs.time+1000)state={};
    if(bot->gentity->client->ps.pm_type==5 || !svs.clients[0].gentity){
        state={};state.patient=-1;
        if(info->threat.enemy)SV_BotClearScriptEnemy(bot);
        SV_BotClearScriptGoal(bot);
        return;
    }
    const auto *old=info->threat.enemy;
    if(old && (!old->r.inuse || !old->actor || old->health<=0))SV_BotClearScriptEnemy(bot);
    if(svs.time<state.next)return;
    identify(bot,id);
    state.next=svs.time+230-40*skill+id*7;
    const auto *self=bot->gentity;
    const gentity_s *goal=svs.clients[0].gentity;
    const auto *leader=goal;
    const gentity_s *down=nullptr;
    state.patient=-1;
    state.crowd=0;
    state.target=-1;
    state.moveUntil=0;
    for(int j=0;j<=count && j<com_maxclients->current.integer;++j){
        const auto *c=&svs.clients[j];
        if(j==id || c->header.state!=CS_ACTIVE || !c->gentity || !c->gentity->client)continue;
        if(!Bot_IsInLastStand(c))continue;
        if(!down)down=c->gentity;
        // One nearest upright medic. Other survivors keep protecting the group.
        bool assigned=!Bot_IsInLastStand(bot);
        const float myDistance=dist(self,c->gentity);
        for(int k=1;assigned && k<=count && k<com_maxclients->current.integer;++k){
            auto *other=&svs.clients[k];
            if(k==id || other->header.state!=CS_ACTIVE || !other->gentity ||
               !other->gentity->client || other->gentity->health<=1 || Bot_IsInLastStand(other))continue;
            float peer=dist(other->gentity,c->gentity);
            if(peer<myDistance || (peer==myDistance && k<id))assigned=false;
        }
        if(assigned){state.patient=j;goal=c->gentity;break;}
    }
    if(state.patient<0 && down && skill>0 && id!=3)goal=down;
    formation(state,bot,id,goal,down!=nullptr);
    const gentity_s *best=nullptr;
    float radius=850.f+skill*230.f;
    float range=radius*radius,cost=1e12f;
    for(int j=com_maxclients->current.integer;j<level.num_entities && j<MAX_GENTITIES;++j){
        auto *e=&g_entities[j];
        if(!e->r.inuse || !e->actor || e->health<=0 || e->client)continue;
        if(e->sentient && self->sentient && e->sentient->eTeam==self->sentient->eTeam)continue;
        float d=dist(self,e);
        if(d>=radius*radius || (state.patient>=0 && d>140*140))continue;
        int assigned=0;
        for(int k=1;k<=count;++k)
            if(k!=id && brain[k].target==j && brain[k].next>=svs.time)++assigned;
        const float value=threatCost(d,leader?dist(leader,e):1e12f,down?dist(down,e):1e12f,
                                     assigned,e==old,skill);
        if(d>120*120 && value>=cost)continue;
        if(!Bot_ThreatSightCheck(bot,e,1.f))continue;
        if(d<=120*120)++state.crowd;
        if(value<cost){cost=value;range=d;best=e;state.target=j;}
    }
    if(info->threat.enemy!=best){
        SV_BotClearScriptEnemy(bot);
        if(best)SV_BotSetScriptEnemy(bot,best);
        state.seen=svs.time;
    }
    if(best){
        Bot_IsFacingEnemy(bot,best,&info->threat.dot);
        info->threat.distSq=range;
        // Short sidestep out of a cluster. Never steer a downed bot or medic.
        if(skill && state.patient<0 && !Bot_IsInLastStand(bot) && range>1 && range<115*115 &&
           (state.crowd>1 || self->health<50 || (skill>=2 && best->health>150))){
            float a=self->r.currentOrigin[0]-best->r.currentOrigin[0];
            float b=self->r.currentOrigin[1]-best->r.currentOrigin[1];
            const float norm=sqrtf(a*a+b*b);
            if(norm>1)for(int turn:{1,-1}){
                float shift=(id==1?-.6f:.6f)*turn;
                float x=(a-b*shift)/norm,y=(b+a*shift)/norm;
                auto *p=self->r.currentOrigin;
                float pos[]={p[0]+x*58,p[1]+y*58,p[2]};
                if(!stepClear(self,pos))continue;
                state.retreat[0]=x;state.retreat[1]=y;
                state.moveUntil=svs.time+135;++state.evades;break;
            }
        }
    }
}
// MP facing checks use origin-to-origin. For an actor, aim from the
// survivor's eye to the current torso instead, including crawlers and stairs.
// Keep the native weapon spread, recoil, round damage and collision rules.
static float track(Brain &s,const playerState_s &ps,const gentity_s *enemy,usercmd_s *cmd){
    float dir[3],goal[3],forward[3];
    for(int k=0;k<3;++k)dir[k]=enemy->r.currentOrigin[k]-ps.origin[k];
    dir[2]+=enemy->r.maxs[2]*(.56f+.047f*skill)-ps.viewHeightCurrent;
    vectoangles(dir,goal);
    Vec3Normalize(dir);
    AngleVectors(ps.viewangles,forward,nullptr,nullptr);
    float alignment=dir[0]*forward[0]+dir[1]*forward[1]+dir[2]*forward[2];
    const int dt=(std::min)(65,(std::max)(1,svs.time-s.aimTime));
    s.aimTime=svs.time;
    const float turn=dt*(.125f+.095f*skill);
    for(int k=0;k<2;++k){
        const float step=turn*(k==0?.72f:1.f);
        const float delta=remainderf(goal[k]-ps.viewangles[k],360.f);
        const float angle=ps.viewangles[k]+(std::max)(-step,(std::min)(step,delta));
        cmd->angles[k]=static_cast<unsigned short>(int((angle-ps.delta_angles[k])*182.04445f));
    }
    return alignment;
}
static void assist(bot_info_t *info,client_t *bot,int id,usercmd_s *cmd){
    auto &s=brain[id];
    const auto *enemy=info->threat.enemy;
    const auto &ps=bot->gentity->client->ps;
    if(ps.pm_type==5){cmd->button_bits.array[0]=cmd->button_bits.array[1]=0;cmd->forwardmove=cmd->rightmove=0;return;}
    const bool live=enemy && enemy->r.inuse && enemy->actor && enemy->health>0;
    const bool visible=live && !info->sightHitNum;
    const bool blocked=visible && friendlyInLine(bot->gentity,enemy);
    const float range=live?dist(bot->gentity,enemy):1e12f;
    float aim=-1;
    if(live && (!ps.pm_type || Bot_IsInLastStand(bot)) && svs.time-s.seen>=90-23*skill)
        aim=track(s,ps,enemy,cmd);
    else s.aimTime=svs.time;
    const bool fire=canShoot(range,aim,visible,blocked,svs.time-s.seen,skill);
    if(blocked)++s.holds;
    if(!fire)cmd->button_bits.resetBit(0);
    if(fire && skill && range>180*180 && !ps.pm_type && !ps.weaponstate)
        cmd->button_bits.setBit(11);
    if(live)cmd->button_bits.resetBit(2);
    if(!ps.pm_type && !ps.weaponstate && ps.weapon && ps.weapon<BG_GetNumWeapons() &&
       visible && !blocked && svs.time-s.seen>=420-110*skill){
        const auto *gun=BG_GetWeaponDef(ps.weapon);
        const bool loaded=BG_GetAmmoInClip(&ps,ps.weapon)>0;
        if(gun && svs.time>=s.melee && knife(range,aim,bot->gentity->health,enemy->health,
                                               gun->iMeleeDamage,s.crowd,loaded,skill)){
            cmd->button_bits.resetBit(0);cmd->button_bits.resetBit(11);cmd->button_bits.setBit(2);
            s.melee=svs.time+1000-90*skill;++s.knives;
        }else if(gun && gun->fireType==WEAPON_FIRETYPE_SINGLESHOT){
            cmd->button_bits.resetBit(0);
            if(fire && loaded && !bot->lastUsercmd.button_bits.testBit(0) && svs.time>=s.nextFire){
                cmd->button_bits.setBit(0);
                s.nextFire=svs.time+(std::max)(gun->iFireTime,430-85*skill);
            }
        }
    }
    if(s.moveUntil>svs.time && !ps.pm_type && !cmd->button_bits.testBit(2)){
        float angles[]={0,ps.viewangles[1],0},f[3],r[3];
        AngleVectors(angles,f,r,nullptr);
        cmd->forwardmove=static_cast<signed char>(95*(f[0]*s.retreat[0]+f[1]*s.retreat[1]));
        cmd->rightmove=static_cast<signed char>(95*(r[0]*s.retreat[0]+r[1]*s.retreat[1]));
    }
    if(!Bot_IsInLastStand(bot) && s.patient>=0 && s.patient<com_maxclients->current.integer){
        const auto *patient=svs.clients[s.patient].gentity;
        const auto *self=bot->gentity;
        if(patient && patient->client && Bot_IsInLastStand(&svs.clients[s.patient]) && dist(patient,self)<120*120 && Bot_ThreatSightCheck(bot,patient,1.f)){
            float dir[3],aim[3];
            for(int k=0;k<3;++k)dir[k]=patient->r.currentOrigin[k]-self->r.currentOrigin[k];
            dir[2]+=15.f-self->client->ps.viewHeightCurrent;
            vectoangles(dir,aim);
            for(int k=0;k<2;++k)cmd->angles[k]=static_cast<unsigned short>(int((aim[k]-self->client->ps.delta_angles[k])*182.04445f));
            cmd->button_bits.resetBit(0);cmd->button_bits.resetBit(11);
            cmd->rightmove=0;
            const bool inReach=dist(patient,self)<46*46;
            cmd->forwardmove=inReach?0:95;
            if(inReach){
                cmd->button_bits.resetBit(2);cmd->button_bits.setBit(5);
                SV_BotPressUseButton(bot,250);
            }
        }
    }
    if(cmd->button_bits.testBit(0))++s.shots;
    if(cmd->forwardmove || cmd->rightmove)++s.walk;
    static const bool qa=std::getenv("BO1_N4_QA") && std::getenv("NEXO_QA_SURVIVORS");
    if(qa && svs.time-s.report>2000){
        s.report=svs.time;
        if(auto *fp=fopen("solo-qa.txt","a")){
            auto *e=bot->gentity;
            fprintf(fp,"%d J%d hp=%d gun=%u pm=%d xy=%.0f,%.0f target=%d walk=%d shots=%d rescue=%d kills=%d host=%d knives=%d held=%d spread=%d evade=%d body=%s name=%s\n",
                svs.time,id+1,e->health,unsigned(e->client->ps.weapon),e->client->ps.pm_type,e->r.currentOrigin[0],e->r.currentOrigin[1],
                enemy?enemy->s.number:-1,s.walk,s.shots,s.patient,e->client->sess.cs.score.kills,svs.clients[0].gentity?svs.clients[0].gentity->health:0,
                s.knives,s.holds,s.formation,s.evades,modelKey(e->model),e->client->sess.cs.name);
            fclose(fp);
        }
    }
}
}

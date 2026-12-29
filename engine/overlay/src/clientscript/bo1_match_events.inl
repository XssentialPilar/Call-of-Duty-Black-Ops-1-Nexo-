// Adapt only the local MP stat scripts. Never change the lobby, matchmaking,
// bot, team, network or service flags. The original tables and event handlers
// still decide milestones, awards, caps, classes and progression.
#include <win32/bo1_local.h>
#include <win32/native4_qa.h>
#include <atomic>
namespace LocalEvents {
static std::atomic<unsigned> scripts{};
static char *prepare(scriptInstance_t inst,const char *path,char *source,int *length){
    if(inst!=SCRIPTINSTANCE_SERVER || !source || !length || *length<=0 ||
       !SV_IsCustomMatchBotSession() || !BO1_Local())return source;
    struct Rule {const char *file,*marker;unsigned flag;};
    static constexpr Rule rules[]={
        {"maps/mp/gametypes/_rank.gsc","incRankXP( amount )",1},
        {"maps/mp/gametypes/_persistence.gsc","checkMilestoneComplete( statName",2},
        {"maps/mp/gametypes/_globallogic_score.gsc","updateMatchBonusScores( winner )",4},
        {"maps/mp/_challenges.gsc","canProcessChallenges()",8},
        {"maps/mp/_medals.gsc","xblive_privatematch",16},
        {"maps/mp/gametypes/_globallogic.gsc","setTopPlayerStats( )",32}
    };
    for(const auto &r:rules){
        if(I_stricmp(r.file,path))continue;
        std::string s(source,*length);
        if(s.find(r.marker)==std::string::npos)return source;
        auto change=[&](const char *from,const char *to,bool once=false){
            size_t pos=0,n=0;
            while((pos=s.find(from,pos))!=std::string::npos){
                s.replace(pos,strlen(from),to);
                pos+=strlen(to);++n;
                if(once)break;
            }
            return n;
        };
        const char *gate="!level.onlineGame || ( GetDvarInt( #\"xblive_privatematch\" ) && !GetDvarInt( #\"xblive_basictraining\" ) )";
        if(r.flag==1 || r.flag==4){
            if(change(gate,"isPreGame()")!=1)return source;
        }
        if(r.flag==32){
            // Only the placement counters. Never override forfeits, matchmaking,
            // ranked assignment, forced team changes or after-action service flags.
            const auto fn=s.find(r.marker);
            const char *check="if( level.rankedMatch || level.wagerMatch )";
            const auto start=s.find(check,fn);
            const auto body=s.find("placement = level.placement[\"all\"];",fn);
            if(start==std::string::npos || body==std::string::npos || start-fn>64 || body-start>96 ||
               s.find("::statAdd( \"TOP3\"",body)==std::string::npos)return source;
            s.replace(start,strlen(check),"if( !isPreGame() && isDefined( level.placement ) && isDefined( level.placement[\"all\"] ) )");
        }else if(r.flag==16){
            if(change("level.onlineGame && (!GetDvarInt( #\"xblive_privatematch\" ) || GetDvarInt( #\"xblive_basictraining\" ) )","!isPreGame()")!=1)return source;
        }else{
            // Keep service counters, logging and AAR uploads restricted to their original modes.
            if(r.flag==2){
                change("!level.onlineGame","isPreGame()");
                change("!level.rankedMatch && !level.wagerMatch","!__serviceOnly && !level.wagerMatch",true);
            }
            if(r.flag==1)change("if( level.rankedMatch )","if( __serviceOnly )",true);
            if(!change("level.rankedMatch","( !level.wagerMatch && !isPreGame() )"))return source;
            change("__serviceOnly","level.rankedMatch");
        }
        *length=static_cast<int>(s.size());
        char *out=(char*)Hunk_AllocateTempMemoryHigh(*length+1,"LocalMatchEvents");
        memcpy(out,s.c_str(),*length+1);
        scripts.fetch_or(r.flag);
        if(N4_BackgroundTest())BO1_Trace(va("Local MP events %s",path));
        return out;
    }
    return source;
}
}
bool BO1_LocalEventsActive(){return (LocalEvents::scripts.load()&7)==7;}
void BO1_ResetLocalEvents(){LocalEvents::scripts.store(0);}

// Optional Steamworks integration for a launch from the owning Steam app.
// No AppID overrides, offline awards, remote player events or profile edits.
#include <steam/steam_api.h>
namespace NexoSteam {
static bool live=false,dirty=false;
static DWORD due=0,flushDue=0;
static bool start(){
    if(N4_BackgroundTest())return false;
    const char *app=getenv("SteamAppId");
    if(!app || (strcmp(app,"42700") && strcmp(app,"42710")))return false;
    if(!SteamAPI_Init())return false;
    const AppId_t id=SteamUtils()?SteamUtils()->GetAppID():0;
    live=(id==42700 || id==42710) && id==strtoul(app,nullptr,10) &&
         SteamApps() && SteamApps()->BIsSubscribedApp(id) &&
         SteamUser() && SteamUser()->BLoggedOn() && SteamFriends();
    if(!live)SteamAPI_Shutdown();
    return live;
}
static void defaultName(char (&name)[32]){
    if(!live)return;
    // Leave a deliberately selected local identity alone.
    if(strlen(name)!=10 || strncmp(name,"player",6) || strspn(name+6,"0123456789")!=4)return;
    const auto *p=reinterpret_cast<const unsigned char*>(SteamFriends()->GetPersonaName());
    if(!p)return;
    char clean[32]{};size_t n=0;
    while(*p){
        if(*p<32 || *p==127 || (*p<128 && strchr("\"\\;+^%",*p)) || (!n && *p==' ')){++p;continue;}
        size_t width=*p<128?1:*p<224?2:*p<240?3:4;
        if(n+width>=sizeof(clean))break;
        for(size_t i=1;i<width;++i)if((p[i]&192)!=128)return;
        memcpy(clean+n,p,width);n+=width;p+=width;
    }
    while(n && clean[n-1]==' ')clean[--n]=0;
    if(n)strcpy_s(name,clean);
}
static void tick(){
    if(!live)return;
    DWORD now=GetTickCount();
    if(!due || LONG(now-due)>=0){SteamAPI_RunCallbacks();due=now+33;}
    if(dirty && LONG(now-flushDue)>=0){
        if(SteamUserStats() && SteamUserStats()->StoreStats())dirty=false;
        flushDue=now+5000;
    }
}
static void finish(){
    if(!live)return;
    if(dirty && SteamUserStats())SteamUserStats()->StoreStats();
    SteamAPI_RunCallbacks();
    SteamAPI_Shutdown();live=false;
}
}
void NexoLocalAward(int player,const char *id){
    if(!NexoSteam::live || player || !id || !*id || !SteamUser()->BLoggedOn())return;
    auto *stats=SteamUserStats();
    bool achieved=false;
    // Only forward an earned, registered ID from the normal game callback.
    if(!stats || !stats->GetAchievement(id,&achieved) || achieved)return;
    if(stats->SetAchievement(id)){
        if(!NexoSteam::dirty)NexoSteam::flushDue=GetTickCount()+300;
        NexoSteam::dirty=true;
    }
}

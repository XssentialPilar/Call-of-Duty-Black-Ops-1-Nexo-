#include <cgame_mp/cg_main_mp.h>
#include <game_mp/g_main_mp.h>
#include <qcommon/com_clients.h>
// Included from directory_engine.cpp. Only the main thread polls the browser.
// The game server still owns admission, protocol compatibility and snapshots.
#include <client/bo1_lan.h>
#include <client/bo1_lan_timing.h>
#include <client/bo1_return.h>
#include <client/bo1_p2p.h>
#include <client/bo1_guestid.h>
#include <client/bo1_secure.h>
#ifndef KISAK_SP
#include <client/bo1_lan_cards.h>
#include <client/bo1_split_bots.h>
#endif
#include <client/bo1_survivors.h>
namespace NexoLan {
namespace {
enum class GameOwner { None, Host, Guest };
std::atomic<GameOwner> gameOwner{GameOwner::None};
bool wasLive=false, closing=false;
LocalNames partyNames{};
bool joined=false;
unsigned nextJoin=0;
char pendingJoin[32]{};
Endpoint destination{};
CommandClock commandClock{};
char wanted[64]{};
int original=0, oldParty=0, oldLocal=0;
Timing::SeatWait formation;
Timing::RosterClock rosterClock;
int localReservations=1;
unsigned queued=0;
void reportTransport(const char *event){
    if(std::getenv("BO1_N4_QA") && std::getenv("NEXO_QA_LAN"))
        Com_Printf(14,"LAN game transport %s\n",event);
}
void flags(){
    const int buffer=reserveGameBuffer();
    if(std::getenv("BO1_N4_QA") && std::getenv("NEXO_QA_LAN"))
        Com_Printf(14,"LAN game receive buffer=%d bytes\n",buffer);
    Directory_CancelJoin();
    Directory_CancelRefresh();
    Dvar_SetBoolByName("bo1_directory_publish",false);
    Dvar_SetBoolByName("onlinegame",false);
    Dvar_SetBoolByName("systemlink",true);
    for(const char *f:{"splitscreen","xblive_privatematch","xblive_rankedmatch",
        "xblive_wagermatch","xblive_basictraining","xblive_theater","playlist_enabled"})
        Dvar_SetBoolByName(f,false);
#ifdef KISAK_SP
    Survivors::reset();
    Dvar_SetBoolByName("arcademode",false);
    Dvar_SetBoolByName("zombiemode",true);
    Dvar_SetBoolByName("ui_zombiemode",true);
#endif
}
}
bool gameTransportOwned(){return gameOwner.load()!=GameOwner::None;}
void clearNames(){
    partyNames=LocalNames{};
    joined=false;
    pendingJoin[0]=0;
    commandClock={};
}
void stage(const LocalNames &players){
    clearNames();
    partyNames=players;
}
static bool guestChannelMatches(int slot){
    if(!clientConnections)return false;
    const auto &addr=CL_GetLocalClientConnection(slot)->serverAddress;
    if(addr.type!=NA_IP)return false;
    const auto *a=addr.ip;
    Endpoint remote{uint32_t(a[0])<<24 | uint32_t(a[1])<<16 | uint32_t(a[2])<<8 | a[3],
                    unsigned((addr.port>>8) | ((addr.port&255)<<8))};
    return destination==remote;
}
const char *alias(int slot){
    if(unsigned(slot)>=4 || (!hosting() && !joined) || !partyNames.text[slot][0])return nullptr;
    if(joined && !guestChannelMatches(slot))return nullptr;
    return partyNames.text[slot];
}
bool commandDue(uint32_t now){
    return !joined || !alias(0) || commandClock.due(now);
}
void expect(int players){
    formation.stage(players,seats);
}
int expected(){
    return hosting() && gameOwner.load()==GameOwner::Host?formation.expected(GetTickCount64()):1;
}
int originalCapacity(){return hosting()?original:0;}
void Lobby::leave(){
    if(!waiting() || gameTransportOwned())return;
    // Only an explicit exit from the retained lobby ends the invitation.
    // Ending a map keeps these DTLS sessions intact for the next round.
    if(host() && Ice::sharedHost()){
        const auto end=roomMessage(RoomType::Ended,1,zombies);
        // Also notify verified players who are still entering their name.
        for(unsigned i=1;i<seats;++i){
            const Endpoint dest{Ice::host.ip+i,Ice::host.port};
            if(secureReady(dest))secureSend(dest,end.data(),end.size());
        }
    }else if(guest() && Ice::sharedGuest() && secureReady(peer)){
        const auto left=roomMessage(RoomType::Left,1,zombies);
        secureSend(peer,left.data(),left.size());
    }
    secureStop();stop();reset();
    reportTransport("lobby left");
}
static bool played=false,returnQueued=false;
static unsigned probeTick=0;
static void releaseHost(){
    char stamp[25]{};
    if(wasLive && !closing && Lobby::last.server.players && secureLabel(stamp)){
        Lobby::side.store(Lobby::Side::Host);
        Lobby::locked=!std::strncmp(stamp,"KEY ",4);
        Lobby::restore=true;
        stop();setListed(false);activate();
        reportTransport("host lobby retained");
    }else{
        secureStop();stop();Lobby::reset();
    }
    clearNames();
    wasLive=closing=false;
    gameOwner.store(GameOwner::None);
    reportTransport("host released");
    if(original>0)Dvar_SetIntByName("sv_maxclients",original);
    if(oldParty>0)Dvar_SetIntByName("party_maxplayers",oldParty);
    if(oldLocal>0)Dvar_SetIntByName("party_maxlocalplayers",oldLocal);
}
void serverChannelsClosed(){
    // A frontend server can shut down to start the requested map. It
    // does not own this match's netchans yet.
    if(gameOwner.load()==GameOwner::Host && (wasLive || closing))releaseHost();
}
static bool activeHostChannels(){
    if(!svs.clients || !com_sv_running || !com_sv_running->current.enabled)return false;
    // During a mode transition the dvars can already describe the next
    // menu while the previous server is still sending final snapshots.
    if(com_maxclients)for(int i=0;i<com_maxclients->current.integer;++i){
        const auto &header=svs.clients[i].header;
        if(header.state!=CS_FREE && header.netchan.remoteAddress.type==NA_IP)return true;
    }
    return wasLive && !Com_IsMenuLevel(nullptr) && !std::strcmp(wanted,Dvar_GetString("mapname"));
}
void finish(){
    if(gameOwner.load()!=GameOwner::Host)return;
    if(activeHostChannels()){
        // Stop advertising and accepting new players. Existing channels
        // still need DTLS for SV_FinalMessage and the disconnect packets.
        if(!closing){
            closing=true;
            Ice::clearParty();
            setListed(false);
            setJoinInProgress(false);
            markInProgress();
            reportTransport("host draining");
        }
        return;
    }
    releaseHost();
}
void start(const char *map,int localSeats){
    if(!CL_SplitScreenCanStartMap(map))return;
    // Enforce the admission deadline here as well as in the F1 menu.
    if(Ice::sharedHost() && !Ice::roomLocked())Ice::lockRoom();
    Ice::clearParty();
    if(Ice::sharedHost() && Lobby::host()){
        for(const auto &v:Lobby::visitors)if(v.present && secureReady(v.endpoint))Ice::includePlayer(v.endpoint);
    }
    Lobby::reset();
    gameOwner.store(GameOwner::Host);
    closing=false;
    reportTransport("host acquired");
    original=Dvar_GetInt("sv_maxclients");
    oldParty=Dvar_GetInt("party_maxplayers");
    oldLocal=Dvar_GetInt("party_maxlocalplayers");
    queued=GetTickCount();
    localReservations=localSeats>=1 && localSeats<=4?localSeats:1;
    formation.start(localReservations);
    secureLimit(unsigned(seats-localReservations));
    rosterClock={};
    activate();
    wasLive=false;
    I_strncpyz(wanted,map,sizeof wanted);
    flags();
    Dvar_SetIntByName("sv_maxclients",seats);
    Dvar_SetIntByName("party_maxplayers",seats);
    Dvar_SetIntByName("party_maxlocalplayers",localSeats);
    Dvar_SetStringByName("g_gametype",const_cast<char*>(zombies?"zom":Dvar_GetString("ui_gametype")));
    if(localSeats>1){
        CL_SplitScreenStartMap(wanted);
        return;
    }
    CL_SplitScreenResetSession();
    Cbuf_AddText(0,va("setclientbeingusedandprimaryandactive\nwait; wait; map %s\n",wanted));
}
void join(Endpoint peer,const char *map,const char *name){
    if(!validName(name) || !secureReady(peer))return;
    if(map && *map && !CL_SplitScreenCanStartMap(map))return;
    if(!nearby(peer.ip) || !peer.port || peer.port>65535)return;
    char dest[32];
    peer.format(dest);
    played=returnQueued=false;probeTick=GetTickCount();Lobby::reset();
    gameOwner.store(GameOwner::Guest);
    reportTransport("guest acquired");
    stop();
    CL_SplitScreenResetSession();
    flags();
    clearNames();
    I_strncpyz(partyNames.text[0],name,maxName+1);
    joined=true;
    destination=peer;
    queued=GetTickCount();
    if(map && *map)Dvar_SetStringByName("ui_mapname",const_cast<char*>(map));
    Dvar_SetStringByName("password",const_cast<char*>(""));
    // A delayed command must never become an ordinary cleartext connect
    // after a timeout or after the user has started another LAN session.
    if(!++nextJoin)++nextJoin;
    std::snprintf(pendingJoin,sizeof pendingJoin,"nxlan-%u",nextJoin);
    Cbuf_AddText(0,va("setclientbeingusedandprimaryandactive\nwait; connect %s %s\n",dest,pendingJoin));
}
bool guestDestination(const char *address){
    if(!address || !joined || gameOwner.load()!=GameOwner::Guest)return false;
    char dest[32];
    destination.format(dest);
    return !std::strcmp(address,dest);
}
bool takeGameJoin(const char *address,const char *ticket){
    if(!guestDestination(address) || !pendingJoin[0] || !ticket || std::strcmp(ticket,pendingJoin))return false;
    pendingJoin[0]=0;
    if(GetTickCount()-queued>=90000 || !nearby(destination.ip) || !secureReady(destination)){
        reportTransport("guest launch cancelled");
        return false;
    }
    reportTransport("guest launch");
    return true;
}
bool retainOnHostDisconnect(){
    if(gameOwner.load()!=GameOwner::Guest || !joined || pendingJoin[0] ||
       !guestChannelMatches(0) || !secureReady(destination))return false;
    // A normal host shutdown can arrive before the first active snapshot.
    returnQueued=true;
    return true;
}
static void retireGuest(){
    // connect first tears down the frontend. Once the command has run,
    // wait for the real remote channel to end, even in a menu or on timeout.
    if(pendingJoin[0] && GetTickCount()-queued<90000)return;
    const auto state=CL_GetLocalClientConnectionState(0);
    if(state>=CA_CONNECTING && !clientConnections)return;
    if(state>=CA_CONNECTING && guestChannelMatches(0)){
        const auto *clc=CL_GetLocalClientConnection(0);
        const int slot=clc->clientNum;
        if(state==CA_ACTIVE && !Com_IsMenuLevel(nullptr) && slot>=0 && slot<seats){
            played=true;
            Lobby::seat=slot;
        }
        // Cover slow loads too. Silence alone never ends a map. Require the
        // host's current, authenticated Lobby reply before leaving gameplay.
        const auto now=GetTickCount();
        if(!returnQueued && now-queued>=900 && unsigned(cls.realtime)-unsigned(clc->lastPacketTime)>=900 &&
           (now-probeTick>=100 || roomWorkPending())){
            probeTick=now;
            if(pollHostReturn(destination)){
                reportTransport("guest confirmed host return");
                // Disconnect unwinds nonlocally. Execute it only after the
                // directory frame has released its reentry guard.
                returnQueued=true;
                Cbuf_AddText(0,"disconnect\n");
            }
        }
        return;
    }
    // Native reconnect uses this string verbatim. It cannot reopen a LAN
    // match without repeating discovery and authentication.
    if(guestDestination(cls.servername))cls.servername[0]=0;
    if((played || returnQueued) && secureReady(destination)){
        Lobby::side.store(Lobby::Side::Guest);
        Lobby::peer=destination;
        I_strncpyz(Lobby::nick,partyNames.text[0],sizeof Lobby::nick);
        Lobby::restore=true;
        refresh();requestRoom(destination);probeTick=GetTickCount();
        reportTransport("guest lobby retained");
    }else secureStop();
    clearNames();
    destination={};
    gameOwner.store(GameOwner::None);
    reportTransport("guest released");
}
void frame(){
    if(Ice::sharedHost() || hosting() || Lobby::host()){
        const auto locals=(std::max)(1,Lobby::last.server.players);
        // Keep local split-screen seats reserved until the first roster.
        const bool playing=gameOwner.load()==GameOwner::Host;
        int capacity=seats-(playing?(std::max)(locals,localReservations):locals);
#ifndef KISAK_SP
        if(playing)capacity-=SplitBots::match().count();
#endif
        if(!accepting() || capacity<0)capacity=0;
        secureLimit(unsigned(capacity));
        if(Ice::sharedHost())Ice::service(capacity);
    }
    secureTick();
    if(Lobby::guest()){
        const auto peer=Lobby::peer;
        const unsigned now=GetTickCount();
        if(!roomInfo(peer) && !roomPending(peer) && now-probeTick>2000 && secureReady(peer)){
            requestRoom(peer);probeTick=now;
        }
        publish(nullptr);
        return;
    }
    if(Lobby::host()){
        auto view=Lobby::last;
        view.inLobby=true;
        auto &row=view.server;
#ifndef KISAK_SP
        Cards::Bindings bindings{};
        for(int i=0;i<row.players && i<4;++i)bindings[i].local=i;
#endif
        const unsigned now=GetTickCount();
        for(auto &v:Lobby::visitors){
            if(!v.endpoint.port)continue;
            if(!secureReady(v.endpoint)){v={};continue;}
            if(!v.present){
                if(v.offered && now-v.offeredAt>=expireMs)v={};
                continue;
            }
            if(now-v.seen>=expireMs){v.present=false;continue;}
            if(row.players<seats){
#ifndef KISAK_SP
                bindings[row.players].remote=v.endpoint;
#endif
                view.players[row.players++]=v.player;
            }
        }
#ifndef KISAK_SP
        Cards::hostRoster(view,bindings);
#endif
        publish(&row,&view);
        return;
    }
    if(gameOwner.load()==GameOwner::Host && (!hosting() || closing)){
        finish();
        return;
    }
    if(!hosting()){
        if(gameOwner.load()==GameOwner::Guest)retireGuest();
        publish(nullptr);
        return;
    }
    const auto now=GetTickCount();
    const bool running=com_sv_running && com_sv_running->current.enabled && sv.state==SS_GAME &&
        svs.clients && !Com_IsMenuLevel(nullptr);
    if(!running){
        // An aborted map load may leave no menu level to report. Do not
        // leave the LAN packet filter and server capacity enabled forever.
        if((wasLive && Com_IsMenuLevel(nullptr)) || now-queued>90000)finish();
        return;
    }
    const char *map=Dvar_GetString("mapname");
    if(!wasLive && std::strcmp(wanted,map)){
        if(now-queued>90000)finish();
        return;
    }
    const auto phase=secureState();
    if(phase==SecureState::Failed || phase==SecureState::Off ||
       !CL_SplitScreenCanStartMap(map) || !Dvar_GetBool("systemlink") ||
       Dvar_GetBool("onlinegame") || Dvar_GetBool("bo1_directory_publish")){
        // The queued map may finish loading after a setup failure. Keep its
        // transport closed until shutdown even if it has no remote seats yet.
        wasLive=true;
        finish();
        return;
    }
    // A pending authenticated join can refresh the roster early. Regular
    // updates keep their own phase, including on high-refresh displays.
    if(!rosterClock.due(now,roomWorkPending()))return;
    queued=now;
    wasLive=true;
    if(phase!=SecureState::Ready)return;
    RoomInfo roster{};
    Server &row=roster.server;
    if(!sv_maxclients || sv_maxclients->current.integer!=seats || !com_maxclients ||
       com_maxclients->current.integer<seats || Dvar_GetString("g_password")[0])return;
    // The protocol identifies the host by the first published row. Local
    // player zero and native server seat zero are not interchangeable.
    const auto hostPort=Com_LocalClient_GetNetworkID(0);
    int primary=-1;
    for(int i=0;i<seats;++i){
        const auto &c=svs.clients[i];
        const auto &addr=c.header.netchan.remoteAddress;
        if(c.header.state<CS_CONNECTED || c.dropReason || c.bIsDemoClient || c.bIsTestClient ||
           addr.type!=NA_LOOPBACK || addr.port!=hostPort)continue;
        if(primary>=0)return;
        primary=i;
    }
    if(primary<0)return;
    RoomInfo locals{};
#ifndef KISAK_SP
    Cards::Bindings bindings{};
#endif
    for(int order=0;order<seats;++order){
        const int i=order==0 ? primary : order<=primary ? order-1 : order;
        const auto &client=svs.clients[i];
        if(client.header.state<CS_CONNECTED || client.dropReason || client.bIsDemoClient)continue;
        const auto &addr=client.header.netchan.remoteAddress;
        if(!client.bIsTestClient && addr.type!=NA_LOOPBACK && addr.type!=NA_IP)continue;
        const auto *session=level.clients && i<level.maxclients ? &level.clients[i].sess : nullptr;
        const bool active=client.header.state==CS_ACTIVE;
#ifndef KISAK_SP
        // Only the game server can report a bot. Never reserve a roster row
        // for a configured count, an empty client or a pending spawn.
        if(client.bIsTestClient && (!active || !session || session->connected!=CON_CONNECTED ||
            session->cs.clientIndex!=i))continue;
#endif
        if(session && session->connected==CON_DISCONNECTED){
            if(i==primary)return;
            continue;
        }
        Endpoint remote{};
        if(addr.type==NA_IP && !client.bIsTestClient){
            const auto *a=addr.ip;
            remote={uint32_t(a[0])<<24|uint32_t(a[1])<<16|uint32_t(a[2])<<8|a[3],
                    unsigned((addr.port>>8)|((addr.port&255)<<8))};
            if(!secureReady(remote))continue;
        }
        auto &member=roster.players[row.players++];
#ifndef KISAK_SP
        auto &binding=bindings[row.players-1];
        binding.slot=i;
        binding.remote=remote;
        if(addr.type==NA_LOOPBACK && !client.bIsTestClient){
            for(int local=0;local<4 && local<cl_maxLocalClients;++local)
                if(addr.port==Com_LocalClient_GetNetworkID(local)){binding.local=local;break;}
        }
#endif
        // Active clients may be spectators or waiting to spawn. This bit only
        // describes the network and game sign-on, never health or team.
        member.loading=!active || !session || session->connected!=CON_CONNECTED || session->cs.clientIndex!=i;
        // The server already resolved duplicate names and assigned guest IDs.
        // A local controller index may differ from this native server slot.
        const char *source=client.name;
        if(!*source && addr.type==NA_LOOPBACK){
            for(int local=0;local<4 && local<cl_maxLocalClients;++local){
                if(addr.port!=Com_LocalClient_GetNetworkID(local))continue;
                if(const auto *label=alias(local))source=label;
                break;
            }
        }
        char numbered[maxName+1]{};
        source=GuestId::assigned(source,i,numbered);
        // The game also accepts bot names and colour escapes. Only pass
        // printable LAN-name characters and never expose a client userinfo.
        int n=0;
        for(size_t j=0;j<sizeof client.name && source[j] && n<maxName;++j){
            char c=source[j];
            if(c=='^' && j+1<sizeof client.name && source[j+1]>='0' && source[j+1]<='9'){
                ++j;continue;
            }
            if(nameChar(c) && (c!=' ' || (n && member.name[n-1]!=' ')))member.name[n++]=c;
        }
        if(n && member.name[n-1]==' ')member.name[n-1]=0;
#ifndef KISAK_SP
        if(client.bIsTestClient){
            char label[maxName+1]{};
            std::snprintf(label,sizeof label,"BOT %.*s",maxName-4,member.name);
            const auto len=std::strlen(label);
            if(len && label[len-1]==' ')label[len-1]=0;
            std::memset(member.name,0,sizeof member.name);
            strcpy_s(member.name,label);
        }
#endif
        // A transient empty or non-printable engine name must not invalidate
        // the entire room response while the player finishes connecting.
        if(!validName(member.name)){
            std::memset(member.name,0,sizeof member.name);
            I_strncpyz(member.name,GuestId::assigned("NEXO",i,numbered),sizeof member.name);
        }
#ifndef KISAK_SP
        if(!member.loading && !client.bIsTestClient){
            const int rank=session->cs.rank;
            if(rank>=0 && rank<50)member.rank=rank+1;
        }
#endif
        if(remote.port){
            Lobby::remember(i,remote,member);
        }else{
            Lobby::visitors[i]={};
        }
        if(addr.type==NA_LOOPBACK && !client.bIsTestClient){
            locals.players[locals.server.players++]=member;
            locals.players[locals.server.players-1].loading=false;
        }
    }
    if(!row.players)return;
    if(std::getenv("BO1_N4_QA") && std::getenv("NEXO_QA_GUEST_IDS") &&
       row.players==(zombies?4:5)){
        static bool confirmed=false;
        if(!confirmed){
            bool ok=true;
            for(int slot=0;slot<row.players;++slot){
                char scratch[maxName+1]{};
                const auto &c=svs.clients[slot];
                if(c.header.state!=CS_ACTIVE ||
                   std::strcmp(c.name,GuestId::assigned("NEXO",slot,scratch)))ok=false;
            }
            if(ok){
                confirmed=true;
                Com_Printf(14,"LAN guest IDs checked on server count=%d\n",row.players);
            }
        }
    }
    row.address.port=Dvar_GetInt("net_port");
    I_strncpyz(row.map,map,sizeof row.map);
    I_strncpyz(row.mode,zombies?"zom":Dvar_GetString("g_gametype"),sizeof row.mode);
    I_strncpyz(row.name,roster.players[0].name,sizeof row.name);
    if(locals.server.players){
        const int count=locals.server.players;
        locals.server=row;locals.server.players=count;
        Lobby::last=locals;
    }
#ifndef KISAK_SP
    Cards::hostRoster(roster,bindings);
#endif
    publish(&row,&roster);
    if(std::getenv("BO1_N4_QA") && std::getenv("NEXO_QA_LAN")){
        static unsigned nextReport=0;
        if(!nextReport || int(now-nextReport)>=0){
            nextReport=now+1000;
#ifndef KISAK_SP
            if(std::getenv("NEXO_QA_ROOM_BOTS")){
                int humans=0,ai=0,friendly=0,enemy=0;
                for(int i=0;i<seats;++i){
                    const auto &c=svs.clients[i];
                    if(c.header.state!=CS_ACTIVE || c.dropReason || c.bIsDemoClient)continue;
                    if(!c.bIsTestClient){++humans;continue;}
                    ++ai;
                    if(!level.clients || i>=level.maxclients || primary>=level.maxclients)continue;
                    const auto side=level.clients[i].sess.cs.team;
                    if(side==TEAM_AXIS || side==TEAM_ALLIES){
                        if(side==level.clients[primary].sess.cs.team)++friendly;
                        else ++enemy;
                    }
                }
                Com_Printf(14,"LAN room bots mode=%s humans=%d active=%d friendly=%d enemy=%d plan=%d skill=%s managed=%d\n",
                    row.mode,humans,ai,friendly,enemy,SplitBots::match().count(),
                    Dvar_GetString("nexo_room_bots_difficulty"),Dvar_GetInt("scr_bots_managed_spawn"));
            }
#endif
            Com_Printf(14,"LAN active map=%s players=%d limit=%d port=%d valid=%d host=%s\n",row.map,row.players,seats,row.address.port,int(valid(row,zombies)),row.name);
        }
    }
}
}

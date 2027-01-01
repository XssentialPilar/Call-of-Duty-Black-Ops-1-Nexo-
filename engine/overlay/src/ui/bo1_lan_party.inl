// In the BO1 frontend. Use the lobby's centred 480-line grid and game assets.
#include "bo1_join_progress.h"
namespace Online {
enum class Notice { None, NoReply, Ended, CheckPassword, Full, JoiningClosed, SecureFailed, RosterFailed, Lost, RouteFailed };
static void resumeLink(bool host,Notice why);
static void drawVerification(const char *back);
}
#ifdef KISAK_MP
bool nativeBackdrop=false;
#endif
namespace Party {
// Use the same filtered indices for pointer hit tests, pad navigation,
// selection and drawing. Do not mutate the discovery cache or its serials.
static const NexoLan::List &visibleRooms(){
    static NexoLan::List visible;
    visible=NexoLan::servers();
    visible.retain([](const NexoLan::Server &r){return !*r.map || Content_MapPresent(r.map);});
    return visible;
}
enum class Page { Closed, Local, Home, Find, Direct, Name, Settings, Inspect, Ready, HostKey, GuestKey, InputName, InputKey, Link };
enum class Action { Create, Listed, Manual, Guest };
static Page page=Page::Closed;
// Pure query for the paint pass. Never reconcile a connection from the renderer.
static bool modalPage(){
    return page!=Page::Closed && page!=Page::Home && page!=Page::Local && page!=Page::Ready;
}
static Action action=Action::Create;
static int focus=0,top=0,guest=0;
static NexoLan::Server readyServer{};
static LanSecret typing;
static NexoLan::Ice::JoinClock joiningRoom;
static unsigned lastRoomReply=0;
static bool submittedKey=false;
static bool requestedRoom=false,hiddenLink=false,linkReady=false,initialLink=false;
static DWORD queuedRoomCopy=0;
static bool password(){return page==Page::HostKey || page==Page::GuestKey || page==Page::InputKey;}
static bool spanish(){return LocalLanguage::spanish() && !Dvar_GetBool("loc_forceEnglish");}
#ifndef KISAK_SP
static int child=-1;
static bool returnToGuest=false;
static int rankStyle=0;
static menuDef_t *lanParent=nullptr;
#endif
static NexoLan::Endpoint selected{};
static NexoLan::Server chosen{};
static char manual[32]{},draft[NexoLan::maxName+1]{},message[1024]{};
static constexpr float left=-277, seam=-96, first=-158, listX0=-277, listW=554, firstRow=-125;
static constexpr int visibleRows=13;
static constexpr int backBtn=-2,refreshBtn=-3,directBtn=-4,okBtn=-5;
static constexpr float rowStep=21;
static bool editing(){return page==Page::Name || page==Page::InputName || page==Page::Direct || password();}
enum class Cue { Move, Click, Back, Type };
static unsigned moveCount=0,typedCount=0;
static int hovered=-1;
#ifdef KISAK_SP
static float sceneBlur=8.f;
#endif
static void sound(Cue cue){
    // A LAN panel owns focus independently of the menu on the TV behind it.
    const char *alias=cue==Cue::Type?"uin_text_type_zork":
                      cue==Cue::Move?"uin_navigation_over":
                      cue==Cue::Back?"uin_navigation_backout":"uin_navigation_click";
    UI_PlaySound(UI_GetInfo(0)->uiDC.contextIndex,const_cast<char *>(alias));
    if(N4_BackgroundTest()){
        if(cue==Cue::Move)++moveCount;
        if(cue==Cue::Type)++typedCount;
        BO1_Trace(va("LAN menu sound %s page=%d available=%d",alias,int(page),SND_FindAlias(alias)!=nullptr));
    }
}
static void navigate(int &index,int next){
    if(index==next)return;
    hovered=-1;
    index=next;
    sound(Cue::Move);
}
static void hover(int target){
    if(target!=-1 && hovered!=target)sound(Cue::Move);
    hovered=target;
}
#include "bo1_lan_keyboard.inl"
namespace Admission {static void reset();}
static void close(bool keepChannel=false){
    if(page==Page::Link)Admission::reset();
    queuedRoomCopy=0;
    if(inputOpen()){finishInput(false);return;}
    Osk::edit={};
    if(!keepChannel && NexoLan::Lobby::guest())NexoLan::Lobby::leave();
    else if(!keepChannel && NexoLan::Ice::sharedGuest() &&
            (page==Page::Name || page==Page::Inspect || page==Page::GuestKey)){
        if(NexoLan::secureReady(selected)){
            const auto left=NexoLan::roomMessage(NexoLan::RoomType::Left,1,NexoLan::zombies);
            NexoLan::secureSend(selected,left.data(),left.size());
        }
        NexoLan::secureStop();
    }else if(!keepChannel && (page==Page::Inspect || page==Page::Ready || page==Page::GuestKey
#ifndef KISAK_SP
        || returnToGuest
#endif
        ))
        NexoLan::secureStop();
    typing.clear();
    namePort=-1;
    hovered=-1;
    page=Page::Closed;
    readyServer={};
    NexoLan::closeList();
    message[0]=draft[0]=manual[0]=0;
    chosen={};
}
static void enter(Page next){
    queuedRoomCopy=0;
#ifdef KISAK_SP
    if(page==Page::Closed){
        const auto *lobby=Menus_FindByName(&UI_GetInfo(0)->uiDC,"levels_zombie");
        sceneBlur=lobby && lobby->blurRadius>0.f?lobby->blurRadius:8.f;
    }
#endif
    if(page==Page::Closed){
        if(auto *cl=CL_GetLocalClientGlobals(0)){
            std::memset(cl->mouseDx,0,sizeof cl->mouseDx);
            std::memset(cl->mouseDy,0,sizeof cl->mouseDy);
        }
        UI_GetInfo(0)->uiDC.isCursorVisible=0;
    }
    Osk::edit={};page=next;hovered=-1;focus=top=0;selected={};manual[0]=message[0]=draft[0]=0;
    if(next==Page::Ready)lastRoomReply=GetTickCount();
    if(next==Page::Find)NexoLan::refresh();
    else if(!NexoLan::Lobby::guest())NexoLan::closeList();
}
static void restoreChild(){
#ifndef KISAK_SP
    if(child<0)return;
    auto *dc=&UI_GetInfo(0)->uiDC;
    if(room.active || page!=Page::Closed || !lanParent || !Menus_MenuIsInStack(dc,lanParent)){
        if(returnToGuest)close();
        returnToGuest=false;
        child=-1;lanParent=nullptr;return;
    }
    if(Menu_GetFocused(dc)==lanParent && Named(lanParent->window.name,"main_text")){
        if(returnToGuest){
            if(LiveStorage_OfflineStatsReady(0))LiveStorage_SaveOfflineStats(0);
            page=Page::Ready;
            hovered=-1;
            returnToGuest=false;
        }else enter(Page::Home);
        focus=child;child=-1;lanParent=nullptr;
    }
#endif
}
static bool showing(){
    if(page==Page::Closed)return false;
    if(inputOpen()){
        if(inputParent && Menu_GetFocused(&UI_GetInfo(0)->uiDC)==inputParent)return true;
        finishInput(false);return false;
    }
    if(page==Page::Link || page==Page::Settings || page==Page::HostKey || (page==Page::Name && action==Action::Guest)){
        if(visible() && room.lan)return true;
        close();return false;
    }
    auto *m=Menu_GetFocused(&UI_GetInfo(0)->uiDC);
    if(!m || !Named(m->window.name,NexoLan::zombies?"main_online":"main_text")){
        close();return false;
    }
    return true;
}
static void error(const char *msg){I_strncpyz(message,msg,sizeof message);}
static const NexoLan::RoomInfo *currentRoom(){
    if(!NexoLan::Lobby::guest() || !(selected==NexoLan::Lobby::peer) || !NexoLan::secureReady(selected))return nullptr;
    const auto *live=NexoLan::roomInfo(selected);
    if(!live || (readyServer.name[0] && std::strcmp(live->server.name,readyServer.name)))return nullptr;
    // The map and room ID change on each restart, the authenticated party
    // label remains fixed for the lifetime of this host's secure session.
    readyServer=live->server;
    return live;
}
// Both advertised and direct joins, including a return from gameplay,
// require an explicit selection on a fresh, authenticated room view.
static bool canEnter(const NexoLan::RoomInfo *live){
    return page==Page::Ready && live && !live->inLobby && Content_MapPresent(live->server.map) && live->server.players<NexoLan::seats &&
           !NexoLan::roomClosed(selected) && NexoLan::secureReady(selected);
}
static void connectGuest(){
    const auto *live=currentRoom();
    if(!canEnter(live))return;
    const char *map=live->server.map;
    // Recheck the selected map before closing the room. The displayed inventory may be stale.
    if(!Content_CanStartMap(map))return;
    if(!NexoLan::nearby(selected.ip)){error(LocalLanguage::menu("Host is no longer on this network."));return;}
    auto peer=selected;
    char alias[sizeof draft],level[32]{};
    // The editor buffer is scratch space. A child menu may have reused it.
    if(!NexoLan::validName(NexoLan::Lobby::nick))return;
    strcpy_s(alias,NexoLan::Lobby::nick);
    if(map && *map)I_strncpyz(level,map,sizeof level);
    close(true);
    Menus_CloseAll(0,&UI_GetInfo(0)->uiDC);
    NexoLan::join(peer,level,alias);
}
static void leaveLink(Online::Notice why){
    const bool host=NexoLan::Ice::sharedHost();
    close();
    if(host)NexoLan::Ice::reset();
    requestedRoom=submittedKey=false;
    Online::resumeLink(host,why);
}
static void abortGuest(const char *reason){
    if(NexoLan::Ice::sharedGuest()){
        leaveLink(!*reason?Online::Notice::None:Online::Notice::NoReply);return;
    }
    error(reason);
    const bool retry=NexoLan::virtualPeer(selected.ip) && NexoLan::Ice::count()==1;
    typing.clear();NexoLan::cancelRoom();NexoLan::secureStop(retry);
    if(!retry && NexoLan::virtualPeer(selected.ip)){enter(Page::Home);error(reason);return;}
    page=Page::Name;Osk::reset();
}
static void pollGuest(){
    using namespace NexoLan;
    const bool shared=Ice::sharedGuest();
    const auto state=secureState();
    if(shared){
        using Online::Notice;
        if(state==SecureState::Ended){leaveLink(Notice::Ended);return;}
        if(state==SecureState::Failed || state==SecureState::Off){
            leaveLink(page==Page::Ready?Notice::Lost:requestedRoom?Notice::RosterFailed:
                submittedKey && page==Page::Inspect?Notice::CheckPassword:Notice::SecureFailed);return;
        }
        if(page==Page::Ready){
            // Only fresh, validated replies count. Reissuing a query cannot
            // reset the deadline. Give map transitions a longer grace period.
            if(const auto *live=currentRoom())lastRoomReply=live->server.seen;
            else if(roomClosed(selected))lastRoomReply=GetTickCount();
            else if(GetTickCount()-lastRoomReply>=Ice::roomCheckMs)leaveLink(Notice::Lost);
            return;
        }
        const unsigned now=GetTickCount();
        if(!joiningRoom.remaining(now)){
            if(!joiningRoom.retry(now)){leaveLink(requestedRoom?Notice::RosterFailed:Notice::SecureFailed);return;}
            // Keep authenticated channels intact. Reissue only the outstanding
            // query, never a password or an already completed admission.
            if(state==SecureState::Discovering && !secureBegin(selected)){
                leaveLink(Notice::SecureFailed);return;
            }
            if(requestedRoom && roomPending(selected)){cancelRoom();requestedRoom=false;}
        }
        if(page==Page::Name){
            if(state==SecureState::Password || state==SecureState::Ready)joiningRoom.waitForInput(now);
            return;
        }
        if(state==SecureState::Password)joiningRoom.waitForInput(now);
    }
    if(page!=Page::Inspect)return;
    if(state==SecureState::Password){
        typing.clear();page=Page::GuestKey;Osk::reset();return;
    }
    if(state==SecureState::Failed || state==SecureState::Off){
        abortGuest(LocalLanguage::menu(secureError()));return;
    }
    if(!secureReady(selected))return;
    if(!requestedRoom){
        if(!requestRoom(selected)){
            if(shared)leaveLink(Online::Notice::RosterFailed);
            else abortGuest(LocalLanguage::menu("Host is no longer on this network."));
            return;
        }
        requestedRoom=true;
    }
    if(roomPending(selected))return;
    const auto *live=roomInfo(selected);
    if(roomClosed(selected)){
        if(shared){leaveLink(Online::Notice::JoiningClosed);return;}
        abortGuest(LocalLanguage::caption("Joining in progress is disabled.","Partida en curso. Ingreso cerrado."));return;
    }
    if(!live){
        if(shared)leaveLink(Online::Notice::RosterFailed);
        else abortGuest(LocalLanguage::menu("No room response. Try again."));
        return;
    }
    if(action==Action::Listed && !chosen.sameMatch(live->server)){
        abortGuest(LocalLanguage::menu("Match changed. Choose again."));return;
    }
    if(live->server.players>=NexoLan::seats){
        if(shared){leaveLink(Online::Notice::Full);return;}
        abortGuest(LocalLanguage::menu("Match full."));return;
    }
    // Keep polling the authenticated host even if the player stays in the
    // editor for the entire round. This does not allocate a gameplay seat.
    Lobby::peer=selected;
    Lobby::side.store(Lobby::Side::Guest);
    readyServer=live->server;
    lastRoomReply=live->server.seen;
    if(shared && N4_BackgroundTest()){
        const unsigned now=GetTickCount();
        BO1_Trace(va("Shared room verified network_ms=%u total_ms=%u",
            (joiningRoom.retrying?Ice::roomCheckMs:0u)+joiningRoom.elapsed(now),now-joiningRoom.origin));
        BO1_Trace(va("Bridge relayed=%u",Ice::relayCount()));
    }
    page=Page::Ready;focus=0;hovered=-1;message[0]=0;
    if(N4_BackgroundTest())BO1_Trace(va("LAN guest ready players=%d phase=%s route=%s",readyServer.players,
        live->inLobby?"lobby":live->inProgress?"playing":"waiting",
        Ice::relayCount()?"bridge":action==Action::Manual?"direct":"list"));
}
static void prompt(Action request,bool link=false,bool anonymous=false){
    hovered=-1;
    action=request;page=Page::Name;
    message[0]=0;
    // The directory guest flag is not a name preference. Local seats use
    // their own profiles, with a single keystroke to replace a suggestion.
    const char *input=primaryAlias();
    if(request==Action::Guest){
        const int id=guest>0 && guest<room.count && guest<4?records::chosen[guest]:-1;
        input=unsigned(id)<8?records::names[id]:nullptr;
    }
    strcpy_s(draft,NexoLan::GuestId::suggested(input,link,anonymous));
    Osk::reset();
    if(*draft)Osk::all();
}
static bool guests(){
    if(!room.active || !room.lan)return false;
    for(int i=1;i<room.count;i++)if(!room.aliases.text[i][0]){
        guest=i;
        namePort=room.ports[i];
        prompt(Action::Guest);return true;
    }
    return false;
}
static void create(){
    auto *dc=&UI_GetInfo(0)->uiDC;
    auto *parent=Menu_GetFocused(dc);
    if(!parent)return;
    if(*Dvar_GetString("g_password")){error(LocalLanguage::caption("Clear the previous server password first.","Borra la clave de servidor anterior."));return;}
    if(!NexoLan::Lobby::host() && !NexoLan::prepare()){error(LocalLanguage::menu(NexoLan::status()));return;}
    const bool opening=NexoLan::Ice::sharedHost() && !NexoLan::Lobby::host();
    if(opening && !NexoLan::secureHost("")){
        NexoLan::secureStop();error(LocalLanguage::menu("Unable to secure lobby."));return;
    }
    char alias[sizeof draft];
    strcpy_s(alias,draft);
    close();
    CL_SplitScreenResetSession();
#ifdef KISAK_SP
    itemDef_s *item=nullptr;
    for(int i=0;i<parent->itemCount;i++)
        if(Named(parent->items[i]->window.name,lanButton)){item=parent->items[i];break;}
    if(!item){NexoLan::Ice::reset();NexoLan::stop();enter(Page::Home);error(LocalLanguage::menu("Could not open Zombies."));return;}
    zombieSelection=true;
    begin();room.lan=true;records::chosen[0]=0;records::localProfiles::prompt=false;strcpy_s(room.aliases.text[0],alias);
    solo=options=false;
    Item_RunScript(0,dc,item,"setDvar menu_parent_3d_tv_name main_online ; "
        "setDvar next_menu_name levels_zombie ; open blackout_3d_tv ;");
#else
    if(!OpenSplitLobby(dc,true)){NexoLan::Ice::reset();NexoLan::stop();enter(Page::Home);error(LocalLanguage::menu("Could not open the match lobby."));return;}
    begin();room.lan=true;records::chosen[0]=0;records::localProfiles::prompt=false;strcpy_s(room.aliases.text[0],alias);
    // The host controls an archived bot preset. Never reset it on reopen or rehost.
#endif
    if(opening){
        NexoLan::Lobby::reset();
        NexoLan::setListed(false);
        NexoLan::activate();
        NexoLan::Lobby::side.store(NexoLan::Lobby::Side::Host);
        linkReady=false;hiddenLink=true;
        initialLink=true;
        updateSharedRoster();
    }
}
static void confirm(){
    using namespace NexoLan;
    Osk::edit.visible=false;
    if(page==Page::InputKey){finishInput(true);return;}
    if(page==Page::HostKey){
        if(NexoLan::Ice::sharedHost()){
            if(NexoLan::Ice::count() || waitingPlayers()){
                error(LocalLanguage::caption("A player connected. Password unchanged.","Ya hay una conexion. La clave no cambio."));
                typing.clear();page=Page::Settings;focus=2;return;
            }
            // A password change (including removal) invalidates the old
            // invitation before the new verifier can accept a connection.
            // A locked, expired or offline room stays closed until F1.
            const bool replace=Ice::roomCode()!=nullptr;
            const bool untilStart=Ice::unlimited();
            Ice::lockRoom();
            queuedRoomCopy=0;hiddenLink=true;linkReady=false;
            if(!NexoLan::secureHost(typing.get())){
                typing.clear();
                error(LocalLanguage::menu("Unable to secure lobby."));return;
            }
            NexoLan::Lobby::locked=typing.used!=0;
            typing.clear();hostSecret.clear();
            if(replace && Ice::unlockRoom()){
                if(untilStart)Ice::setUnlimited(true);
                linkReady=true;
                error(LocalLanguage::caption("New link ready. Copy it to share.","Enlace nuevo. Copialo para compartir."));
            }
            page=Page::Settings;focus=2;hovered=-1;return;
        }
        if(!hostSecret.save(typing)){
            error(LocalLanguage::menu("Unable to secure lobby."));return;
        }
        NexoLan::Lobby::leave();
        page=Page::Settings;focus=2;hovered=-1;return;
    }
    if(page==Page::GuestKey){
        if(!typing.used){error(LocalLanguage::caption("Enter the password.","Escribe la clave."));return;}
        if(!secureSubmit(typing.get())){
            if(Ice::sharedGuest())leaveLink(Online::Notice::SecureFailed);
            else abortGuest(LocalLanguage::menu("Unable to submit password."));
            return;
        }
        if(Ice::sharedGuest())joiningRoom.resume(GetTickCount());
        submittedKey=true;typing.clear();page=Page::Inspect;hovered=-1;return;
    }
    if(page==Page::Direct){
        Endpoint addr{};
        if(!parse(manual,addr)){error(LocalLanguage::menu("Enter a private IPv4 address and optional port."));return;}
        if(!nearby(addr.ip)){error(LocalLanguage::menu("Choose a host on this local network."));return;}
        const auto &known=visibleRooms();
        const int idx=known.find(addr);
        if(idx>=0 && known.rows[idx].players>=NexoLan::seats){error(LocalLanguage::menu("Match full."));return;}
        selected=addr;prompt(Action::Manual);return;
    }
    if(page==Page::InputName && Osk::edit.localProfile && !Osk::profileText(draft,true)){
        error(LocalLanguage::caption("Use 3-16 characters with at least one letter or number.","Usa de 3 a 16 caracteres e incluye una letra o un numero."));
        return;
    }
    if(!validName(draft)){error(LocalLanguage::menu("Use at least one letter or number. Check the spacing."));return;}
    const auto *reserved=Dvar_GetString("sv_noname");
    if(I_stristr(draft,"unknown soldier") || I_stristr(draft,"democlient") || (*reserved && I_stristr(draft,reserved))){
        error(LocalLanguage::menu("That name is reserved. Choose another."));return;
    }
    if(page==Page::InputName){
        if(std::strchr(draft,'.')){error(LocalLanguage::caption("Use letters, numbers, hyphens or underscores.","Usa letras, numeros, guion o guion bajo."));return;}
        finishInput(true);return;
    }
    if(action==Action::Create){create();return;}
    if(action==Action::Guest){
        for(int i=0;i<room.count;i++)if(Named(room.aliases.text[i],draft) && std::strcmp(draft,"NEXO")){
            error(LocalLanguage::menu("Another player on this PC already uses that name."));return;
        }
        strcpy_s(room.aliases.text[guest],draft);
        close();guests();return;
    }
    if(action==Action::Listed){
        const auto *live=visibleRooms().current(chosen,GetTickCount());
        if(!live){error(LocalLanguage::menu("Match changed or expired. Go back and select again."));return;}
        if(live->players>=NexoLan::seats){error(LocalLanguage::menu("Match full. Go back to the list."));return;}
    }
    if(!nearby(selected.ip)){error(LocalLanguage::menu("Host is no longer on this network."));return;}
    if(Ice::sharedGuest()){
        joiningRoom.resume(GetTickCount());
    }else if(!secureBegin(selected,action==Action::Listed ? chosen.name : nullptr)){
        error(LocalLanguage::menu("Could not start a secure connection."));return;
    }
    // Commit exactly once for both LAN and link joins. The same bytes go
    // into the private room query, local card, game handshake and return.
    I_strncpyz(Lobby::nick,draft,sizeof Lobby::nick);
    submittedKey=requestedRoom=false;
    page=Page::Inspect;hovered=-1;message[0]=0;
}
static void back(){
    hovered=-1;
    Osk::edit.visible=false;
    if(editing() && Osk::edit.list!=Osk::List::None){Osk::menu(Osk::List::None);return;}
    if(inputOpen()){finishInput(false);return;}
    if((page==Page::Name && action!=Action::Guest && NexoLan::Ice::sharedHost()) ||
       (NexoLan::Ice::sharedGuest() && (page==Page::Name || page==Page::Ready ||
        page==Page::GuestKey || page==Page::Inspect))){leaveLink(Online::Notice::None);return;}
    if(page==Page::Ready && NexoLan::Lobby::guest()){close();return;}
    switch(page){
        case Page::HostKey:typing.clear();page=Page::Settings;focus=2;break;
        case Page::GuestKey:case Page::Inspect:case Page::Ready:
            abortGuest("");break;
        case Page::Link:case Page::Settings:close();break;
        case Page::Name:
            draft[0]=0;
            if(action==Action::Guest){
                for(int i=guest+1;i<room.count;i++){
                    room.ports[i-1]=room.ports[i];
                    records::chosen[i-1]=records::chosen[i];
                    strcpy_s(room.aliases.text[i-1],room.aliases.text[i]);
                }
                room.ports[--room.count]=-1;
                close();guests();
            }else if(NexoLan::Ice::active()){
                NexoLan::Ice::reset();enter(Page::Home);
            }else if(action==Action::Manual){page=Page::Direct;Osk::reset();}
            else page=action==Action::Create?Page::Home:Page::Find;
            break;
        case Page::Direct:page=Page::Find;break;
        case Page::Find:enter(Page::Home);break;
        case Page::Home:if(!NexoLan::zombies){enter(Page::Local);focus=1;break;}close();break;
        default:close();break;
    }
}
static void selectRow(int index,bool user=false){
    auto &list=visibleRooms();
    if(index<0 || index>=list.count)return;
    const bool changed=user && list.find(selected)!=index;
    selected=list.rows[index].address;
    focus=index;
    if(focus<top)top=focus;
    if(focus>=top+visibleRows)top=focus-visibleRows+1;
    if(changed){hovered=-1;sound(Cue::Move);}
}
#ifndef KISAK_SP
static void openEditor(int option){
    auto *dc=&UI_GetInfo(0)->uiDC;
    auto *m=Menu_GetFocused(dc);
    if(!m || !m->itemCount)return;
    returnToGuest=page==Page::Ready;
    child=focus;lanParent=m;
    if(returnToGuest)page=Page::Closed; // Keep the selected session and alias while editing.
    else close();
    if(option==5){
        if(!Menus_OpenByName(0,dc,"menu_playercard_self")){
            restoreChild();
            error(LocalLanguage::caption("Playercard unavailable.","Tarjeta no disponible."));
        }
        return;
    }
    Item_RunScript(0,dc,m->items[0],option==2?
        "execnow set ui_cac_ingame 0 ; setdvar invite_visible 0 ; open cac_main ;":
        "open menu_xboxlive_killstreaks ;");
}
#endif
static void choose(){
    auto *dc=&UI_GetInfo(0)->uiDC;
    if(page==Page::Local){
#ifndef KISAK_SP
        if(!focus){
            close();
            if(OpenSplitLobby(dc))begin();
            else {enter(Page::Local);error(LocalLanguage::menu("Could not open the split screen lobby."));}
        }else enter(Page::Home);
#endif
    }else if(page==Page::Home){
        if(focus==0)enter(Page::Find);
        else if(focus==1)prompt(Action::Create);
#ifndef KISAK_SP
        else openEditor(focus);
#endif
    }else if(page==Page::Ready){
        if(!focus){
            message[0]=0;
            connectGuest();
        }
#ifndef KISAK_SP
        else if(focus==3)rankStyle=(rankStyle+1)%3;
        else openEditor(focus+1);
#endif
    }else if(page==Page::Find){
        const auto &list=visibleRooms();
        int index=list.find(selected);
        if(index<0)error(LocalLanguage::menu("Select a live match."));
        else if(list.rows[index].players>=NexoLan::seats)error(LocalLanguage::menu("Match full."));
        else{chosen=list.rows[index];prompt(Action::Listed);}
    }else confirm();
}
static int actions(){
    if(page==Page::Ready)return NexoLan::zombies?1:5;
    return page==Page::Home && !NexoLan::zombies?4:2;
}
static constexpr int settingsRows=NexoLan::zombies?4:3;
static constexpr float settingsTop=-76.f,settingsStep=19.f;
// The confirmation is bound to the current connection, never just to a
// roster index. A player who disconnects cannot cause their replacement to
// be removed when a host selects an old row.
namespace Admission {
enum class View { Link, Guests, Confirm };
struct Guest {
    NexoLan::Endpoint endpoint{};
    uint64_t generation=0;
    char name[NexoLan::maxName+1]{};
};
static constexpr int pageRows=6;
static constexpr float rowY=-4.f,step=18.f;
static Guest list[NexoLan::seats]{};
static int count=0,index=0;
static View view=View::Link;
static void reset(){
    view=View::Link;count=index=0;
    SecureZeroMemory(list,sizeof list);
    queuedRoomCopy=0;hiddenLink=true;focus=top=0;hovered=-1;message[0]=0;
}
static bool current(const Guest &guest){
    if(!guest.generation || NexoLan::Ice::generation(guest.endpoint)!=guest.generation)return false;
    for(const auto &v:NexoLan::Lobby::visitors)
        if(v.present && v.endpoint==guest.endpoint && !std::strcmp(v.player.name,guest.name))return true;
    return false;
}
static void selectGuest(){
    reset();
    for(const auto &v:NexoLan::Lobby::visitors){
        if(!v.present)continue;
        const auto id=NexoLan::Ice::generation(v.endpoint);
        if(!id)continue;
        auto &g=list[count++];
        g.endpoint=v.endpoint;g.generation=id;
        I_strncpyz(g.name,v.player.name,sizeof g.name);
    }
    if(count)view=View::Guests;
    else error(LocalLanguage::caption("No guests in the lobby.","No hay invitados en la sala."));
}
static void cancel(){
    if(view==View::Confirm){
        view=View::Guests;focus=index;top=(std::max)(0,index-pageRows+1);
    }else reset();
}
static void choose(int row){
    if(view==View::Guests){
        if(unsigned(row)>=unsigned(count))return;
        index=row;focus=top=0;view=View::Confirm;hovered=-1;
    }else if(view==View::Confirm){
        if(row!=1){cancel();return;}
        const auto &g=list[index];
        const bool removed=current(g) && NexoLan::kickOnline(g.endpoint,g.generation);
        reset();
        if(removed)linkReady=false;
        else error(LocalLanguage::caption("Guest no longer available.","El invitado ya no esta disponible."));
    }
}
}
static int linkRows(){
    if(Admission::view==Admission::View::Guests)return Admission::count;
    if(Admission::view==Admission::View::Confirm || NexoLan::Ice::roomLocked())return 2;
    return Admission::pageRows;
}
static float actionY(int i){return first+i*LobbyMetrics::actionStep+(i>=2?11.f:0.f);}
static void links(){
    if(!NexoLan::Ice::sharedHost() || !NexoLan::Lobby::host())return;
    enter(Page::Link);initialLink=false;Admission::reset();
    sound(Cue::Click);
}
static void copyHostLink(DWORD sequence=0){
    namespace ice=NexoLan::Ice;
    const bool es=spanish();
    if(N4_BackgroundTest())return;
    if(!IN_IsForegroundWindow() || (sequence && sequence!=GetClipboardSequenceNumber())){
        error(LocalLanguage::caption("Link ready. Select Copy Room Link.","Enlace listo. Pulsa Copiar enlace de sala."));
        return;
    }
    error(ice::copyRoom(sequence)?
        ((ice::publicRoute() || ice::bridgeState()!=ice::BridgeState::Off)?(LocalLanguage::caption("Copied. Your friend only needs to paste it.","Copiado. Tu amigo solo tiene que pegarlo.")):
        (LocalLanguage::caption("Copied. This link needs a shared network.","Copiado. Solo funciona en una red compartida."))):
        (LocalLanguage::caption("Not copied. Select Copy Room Link again.","No se copio. Vuelve a pulsar Copiar enlace de sala.")));
}
static void linkAction(int action){
    namespace ice=NexoLan::Ice;
    const bool es=spanish();
    queuedRoomCopy=0;
    if(!ice::sharedHost() || !NexoLan::Lobby::host())return;
    if(Admission::view!=Admission::View::Link){
        Admission::choose(action);sound(Cue::Click);return;
    }
    if(ice::roomLocked()){
        if(action==0)Admission::selectGuest();
        else if(action==1){
            Admission::reset();
            if(NexoLan::secureState()!=NexoLan::SecureState::Ready){
                error(LocalLanguage::menu("Unable to secure lobby."));
            }else if(ice::unlockRoom()){
                linkReady=true;
                error(LocalLanguage::caption("New link ready. Copy it to share.","Enlace nuevo. Copialo para compartir."));
            }else error(LocalLanguage::caption("Unable to generate link.","No se pudo generar el enlace."));
        }
        sound(Cue::Click);return;
    }
    if(action==4){
        ice::lockRoom();Admission::reset();linkReady=false;
        sound(Cue::Click);return;
    }
    if(action==5){Admission::selectGuest();sound(Cue::Click);return;}
    const bool live=ice::roomCode()!=nullptr;
    if(!live && !linkReady && !ice::roomUnavailable() && ice::roomPort()!=ice::PortState::Changed){
        if(action==0 && !N4_BackgroundTest() && IN_IsForegroundWindow())queuedRoomCopy=GetClipboardSequenceNumber();
        error(queuedRoomCopy?(LocalLanguage::caption("Wait for the copy confirmation before sending.","Espera la confirmacion de copia antes de enviar.")):
            (LocalLanguage::caption("Wait for the link to be ready.","Espera a que se prepare el enlace.")));
        return;
    }
    if(action!=2 && !live){error(LocalLanguage::caption("Link unavailable. Generate a new link.","Enlace no disponible. Genera otro enlace."));return;}
    if(action==0)copyHostLink();
    if(action==1)ice::setUnlimited(!ice::unlimited());
    if(action==2){
        if(ice::refreshRoomRoute()){
            hiddenLink=true;linkReady=false;focus=0;message[0]=0;
        }else if(ice::renewRoom()){
            hiddenLink=true;linkReady=true;focus=0;
            error(LocalLanguage::caption("New link ready. Copy it to share.","Enlace nuevo. Copialo para compartir."));
        }else error(LocalLanguage::caption("Unable to generate link.","No se pudo generar el enlace."));
    }
    if(action==3)hiddenLink=!hiddenLink;
    sound(Cue::Click);
}
static void settings(bool wait){
    enter(Page::Settings);
    focus=wait && NexoLan::zombies ? 3:0;
    sound(Cue::Click);
}
static bool footerClick(bool &info){
    int x=0,y=0;
    if(!::BO1_PointerAtClick(x,y))return false;
    const float scale=float(ScrPlace_HiResGetScale());
    const float px=float(ScrPlace_ApplyXinverse(&scrPlaceFull,x/scale,2));
    const float py=float(ScrPlace_ApplyYinverse(&scrPlaceFull,y/scale,2));
    if(py<191 || py>218)return false;
    if(NexoLan::Ice::sharedHost()){
#ifdef KISAK_SP
        const float end=zmRight();
#else
        const float end=splitRightEdge();
#endif
        const float labelX=linkFooterX(end,NexoLan::zombies);
        if(px>=labelX-6 && px<=labelX+92){info=true;return true;}
    }
#ifdef KISAK_SP
    if(px>=zmRight()-90 && px<=zmRight()){info=true;return true;}
    const float start=zmSeam();
#else
    const float start=-80;
#endif
    return px>=start-4 && px<start+115;
}
static int hitTest(int x,int y){
    float s=float(ScrPlace_HiResGetScale());
    const bool inspecting=page==Page::Inspect && NexoLan::Ice::sharedGuest();
    auto place=editing() || page==Page::Link || page==Page::Settings || inspecting?NexoFit::canvas(scrPlaceFull):scrPlaceFull;
    float px=float(ScrPlace_ApplyXinverse(&place,x/s,2));
    float py=float(ScrPlace_ApplyYinverse(&place,y/s,2));
    if(inspecting)return JoinProgress::cancelHit(px,py)?backBtn:-1;
    if(page==Page::Link){
        if(px< -245 || px>245)return -1;
        const float rel=py-Admission::rowY;
        if(rel>=0 && rel<Admission::step*(std::min)(linkRows()-top,Admission::pageRows))
            return top+int(rel/Admission::step);
        if(py>=131 && py<162)return px< -115?backBtn:px>115?okBtn:-1;
        return -1;
    }
    if(editing()){
        if(py>=189 && py<=218){
            if(px>=-275 && px<-184)return okBtn;
            if(px>=-178 && px<-80)return backBtn;
        }
        return Osk::hit(px,py);
    }
    if(page!=Page::Settings && py>=189 && py<=218){
        if(px>=-279 && px<-174)return backBtn;
        if(page==Page::Find && px>=-140 && px<-30)return refreshBtn;
        if(page==Page::Find && px>=152 && px<=283)return directBtn;
        if(px>=(page==Page::Find?12.f:147.f) && px<=(page==Page::Find?120.f:280.f))return okBtn;
    }
    if(page==Page::Settings){
        if(px>=-160 && px<160 && py>=settingsTop && py<settingsTop+settingsRows*settingsStep)
            return int((py-settingsTop)/settingsStep);
        if(py>=83 && py<=108){
            if(px>=49 && px<160)return okBtn;
            if(px>=-160 && px<-50)return focus;
        }
        return -1;
    }
    if(page==Page::Inspect)return -1;
    if(page==Page::Home || page==Page::Local || page==Page::Ready){
        const float l=page==Page::Local?seam:left;
        if(px>=l && px<l+181)for(int i=0;i<actions();i++)
            if(py>=actionY(i) && py<actionY(i)+LobbyMetrics::actionHeight)return i;
    }else if(page==Page::Find){
        if(px>=listX0 && px<listX0+listW && py>=firstRow && py<firstRow+visibleRows*rowStep){
            int i=top+int((py-firstRow)/rowStep);
            if(i<visibleRooms().count)return i;
        }
    }
    return -1;
}
static bool move(int x,int y){
    if(!showing())return false;
    int i=hitTest(x,y);
    hover(i);
    if(i>=0){
        if(page==Page::Find)selectRow(i);
        else if(editing())Osk::point(i);
        else focus=i;
    }
    return true;
}
static bool key(int k,int down){
    if(!showing())return false;
    if(!down)return true;
    if(down>1 && (k==K_BUTTON_A || k==K_BUTTON_B || k==K_BUTTON_Y || k==K_BUTTON_START || k==K_ENTER || k==K_KP_ENTER || k==K_MOUSE1))return true;
    if(k&0x400){
        if(page==Page::Link && down==1){
            if((k&~0x400)==3 && Admission::view==Admission::View::Link &&
               !NexoLan::Ice::roomLocked())linkAction(0);
            return true;
        }
        if(editing() && Osk::edit.list==Osk::List::None){
            const int c=k&~0x400;
            if(c>=32 || c==1 || c==3 || c==22){message[0]=0;Osk::physical(c);}
        }
        return true;
    }
    if(IsGamepadKey(k))UI_GetInfo(0)->uiDC.isCursorVisible=0;
    int hit=-1;
    float pointX=0.f;
    if(k==K_MOUSE1){
        int x=0,y=0;
        if(!::BO1_PointerAtClick(x,y)){
            const auto &cur=UI_GetInfo(0)->uiDC.cursor;
            x=int(cur.x*scrPlaceFull.scaleVirtualToFull[0]*ScrPlace_HiResGetScale());
            y=int(cur.y*scrPlaceFull.scaleVirtualToFull[1]*ScrPlace_HiResGetScale());
        }
        hit=hitTest(x,y);
        if(editing() || page==Page::Settings){auto place=NexoFit::canvas(scrPlaceFull);pointX=float(ScrPlace_ApplyXinverse(&place,x/float(ScrPlace_HiResGetScale()),2));}
        if(hit==-1)return true;
        if(hit>=0){
            if(editing())Osk::point(hit);
            else if(page==Page::Find)selectRow(hit);
            else focus=hit;
        }
    }
    message[0]=0;
    if(k==K_BUTTON_B || k==K_ESCAPE || k==K_MOUSE2 || hit==backBtn){
        sound(Cue::Back);
        if(page==Page::Link && Admission::view!=Admission::View::Link)Admission::cancel();
        else back();
        return true;
    }
    if(page==Page::Inspect){
        if(NexoLan::Ice::sharedGuest() && (k==K_ENTER || k==K_KP_ENTER || k==K_BUTTON_A)){
            sound(Cue::Back);back();
        }
        return true;
    }
    if(editing()){Osk::key(k,down,hit,pointX);return true;}
    const bool ok=k==K_ENTER || k==K_KP_ENTER || hit==okBtn;
    const bool pick=hit>=0 || k==K_BUTTON_A;
    const bool up=k==K_UPARROW || k==K_APAD_UP || k==K_DPAD_UP || k==K_MWHEELUP;
    const bool dn=k==K_DOWNARROW || k==K_APAD_DOWN || k==K_DPAD_DOWN || k==K_MWHEELDOWN;
    const bool prev=k==K_LEFTARROW || k==K_DPAD_LEFT || k==K_APAD_LEFT;
    const bool next=k==K_RIGHTARROW || k==K_DPAD_RIGHT || k==K_APAD_RIGHT;
    if(page==Page::Link){
        const bool managing=Admission::view!=Admission::View::Link || NexoLan::Ice::roomLocked();
        if(up || dn){
            navigate(focus,(focus+(up?linkRows()-1:1))%linkRows());
            top=std::clamp(top,(std::max)(0,focus-Admission::pageRows+1),focus);
        }else if(!managing && down==1 && (k==K_F2 || k==K_BUTTON_Y))linkAction(3);
        else if(down==1 && (pick || ok || (!managing && focus==1 && (prev || next))))linkAction(focus);
        return true;
    }
#ifndef KISAK_SP
    if(page==Page::Ready && focus==3 && (prev || next)){
        navigate(rankStyle,(rankStyle+(prev?2:1))%3);return true;
    }
#endif
    if(page==Page::Settings){
        if(up || dn)navigate(focus,(focus+(up?settingsRows-1:1))%settingsRows);
        else if(hit==okBtn || k==K_BUTTON_START){sound(Cue::Click);close();}
        else if(prev || next || pick || ok){
            if(!focus){
                if(NexoLan::Ice::sharedHost() && (pick || ok)){links();return true;}
                if(NexoLan::Ice::active())return true;
                room.listed=!room.listed;
            }
            else if(focus==1)room.joinInProgress=!room.joinInProgress;
            else if(focus==2){
                if(prev || next)return true;
                if(NexoLan::Ice::active() && NexoLan::Lobby::host() &&
                   (!NexoLan::Ice::sharedHost() || NexoLan::Ice::count()))return true;
                typing.clear();
                if(!hostSecret.read(typing)){
                    error(LocalLanguage::menu("Unable to allocate input."));return true;
                }
                page=Page::HostKey;Osk::reset();
                sound(Cue::Click);return true;
            }
            else {
                bool back=prev;
                if(hit==3){
                    PanelCanvas fit;
                    const char *value=room.waitPlayers>1?va("%d",room.waitPlayers):(LocalLanguage::caption("OFF","NO"));
                    back=NexoArrows::leftHit(pointX,154,value,115,.31f);
                }
                room.waitPlayers=1+(room.waitPlayers+(back?2:0))%4;
            }
            sound(prev || next?Cue::Move:Cue::Click);
        }
        return true;
    }
    if(page==Page::Find){
        if(k==K_F5 || k==K_BUTTON_X || hit==refreshBtn){
            sound(Cue::Click);enter(Page::Find);return true;
        }
        if(k==K_TAB || k==K_BUTTON_Y || hit==directBtn){sound(Cue::Click);page=Page::Direct;manual[0]=0;Osk::reset();return true;}
        auto &list=visibleRooms();
        int index=list.find(selected);
        if((up || dn) && list.count)selectRow(index<0?0:(index+(up?-1:1)+list.count)%list.count,true);
    }else if(up || dn)navigate(focus,(focus+(up?-1:1)+actions())%actions());
    if(ok || pick){sound(Cue::Click);choose();}
    return true;
}
static void text(float x,float y,const char *s,float width,float scale=.30f,bool dark=false,
                 int face=0,bool right=false,float alpha=1.f){
    if(!s || !*s || width<=1 || scale<=0)return;
    Font_s *font=nullptr;
    int w=0;
    for(int pass=0;pass<6;++pass){
        font=UI_GetFontHandle(&scrPlaceFull,face,scale);
        if(!font)return;
        w=UI_TextWidth(s,0,font,scale);
        if(w<=width)break;
        scale*=(width-1.f)/w;
    }
    const float t=dark?0.f:1.f,c[]={t,t,t,alpha};
    UI_DrawText(&scrPlaceFull,const_cast<char*>(s),0x7fffffff,font,right?x-w:x,y,2,2,scale,c,dark?0:3);
}
static Material *stock(const char *key){
    auto *name=const_cast<char*>(key);
    auto *m=DB_FindXAssetHeader(ASSET_TYPE_MATERIAL,name,false,0).material;
    return m && !DB_IsXAssetDefault(ASSET_TYPE_MATERIAL,name)?m:nullptr;
}
// Use the same nine-slice materials and unmodified alpha as the loaded
// game menu. Never cache material pointers across frontend/map reloads.
static void modalFrame(float x,float y,float width,float height){
    auto *dc=&UI_GetInfo(0)->uiDC;
    auto *layout=Menus_FindByName(dc,NexoLan::zombies?"menu_friends":"basictraining_settings");
    if(!layout)layout=Menus_FindByName(dc,"menu_friends");
    bool outer=false;
    if(layout && layout->items){
        const char *frame=NexoLan::zombies?"menu_zombie_lobby_frame_outer_ingame":"menu_mp_lobby_frame_outer";
        const int layers=(std::min)(layout->itemCount,6);
        for(int i=0;i<layers;++i){
            auto *layer=layout->items[i];
            if(!layer)continue;
            const auto &w=layer->window;
            if(w.style!=10 || !w.background)continue;
            const char *key=Material_GetName(w.background);
            const bool inner=!NexoLan::zombies && Named(key,"menu_mp_lobby_frame_inner");
            if(inner?!outer:!Named(key,frame))continue;
            const float inset=inner?0.f:10.f,header=inner?45.f:0.f;
            UI_DrawHandlePicFramed(&scrPlaceFull,x-inset,y-inset+header,width+2*inset,
                height+2*inset-header,2,2,w.frameSize,w.frameTexSize,w.frameSides,w.foreColor,w.background);
            outer=true;
            if(inner || NexoLan::zombies)break;
        }
    }
    if(!outer){
        const float neutral[]={.2f,.22f,.24f,.73f};
        UI_FillRect(&scrPlaceFull,x,y,width,height,2,2,neutral);
    }
}
static void modalShade(){
#ifdef KISAK_SP
    auto &dc=UI_GetInfo(0)->uiDC;
    const auto *lobby=Menus_FindByName(&dc,"levels_zombie");
    const float radius=lobby && lobby->blurRadius>0.f?lobby->blurRadius:4.8f;
    dc.blurRadiusOut=(std::max)(dc.blurRadiusOut,radius);
#else
    if(nativeBackdrop)return;
#endif
    const float dark[]={0,0,0,.28f};
    UI_FillRect(&scrPlaceFull,0,0,640,480,4,4,dark);
}
static void optionValue(float right,float baseline,const char *s,float width,bool hot,bool adjustable=true){
    const float l=hot?0.f:1.f;
    const float color[]={l,l,l,1.f};
    NexoArrows::value(right,baseline,s,width,.31f,color,false,hot?0:3,hot && adjustable);
}
static void backdrop(){
    if(modalPage()){modalShade();return;}
#ifdef KISAK_SP
    // Match the native private lobby and retain its live scene on every LAN page.
    auto &dc=UI_GetInfo(0)->uiDC;
    dc.blurRadiusOut=(std::max)(dc.blurRadiusOut,sceneBlur);
    const float shade[]={.16f,.036f,.008f,.45f};
    UI_FillRect(&scrPlaceFull,0,0,640,480,4,4,shade);
#else
    if(page!=Page::Local){
        const float white[]={1,1,1,1};
        if(auto *bg=stock("menu_mp_background_main"))
            UI_DrawHandlePic(&scrPlaceFull,0,0,640,480,4,4,white,bg);
    }
#endif
    if(page!=Page::Local && page!=Page::Home){
        box(-1200,-240,2400,480,page==Page::Find?.31f:.50f);
#ifndef KISAK_SP
        UI_GetInfo(0)->uiDC.blurRadiusOut=6.f;
#endif
    }
}
static void pointerMark(float x,float y){
    NexoArrows::draw(x,y,12,true,colorWhite);
}
static void drawHomeHelp(float x,float y,const char *label,int limit,bool centeredPair=false){
    constexpr float scale=.28f;
    auto *font=UI_GetFontHandle(&scrPlaceFull,0,scale);
    if(!font || !label)return;
    const auto measure=[&](const char *v){return UI_TextWidth(v,0,font,scale);};
    char first[512];
    if(const char *tail=NexoFit::helpLines(label,first,limit,measure)){
        if(centeredPair)y-=7.f;
        const int widest=(std::max)(measure(first),measure(tail));
        const float fit=widest>limit?scale*(limit-1.f)/widest:scale;
        text(x,y,first,float(limit),fit);
        text(x,y+14.f,tail,float(limit),fit);
    }else text(x,y,label,float(limit),scale);
}
static void home(const char *a,bool pad){
    using namespace LobbyMetrics;
    const float half=scrPlaceFull.realViewportSize[0]*scrPlaceFull.scaleRealToVirtual[0]*.5f;
    const float r=(std::min)(366.f,half-26);
    const bool localPage=page==Page::Local;
    const float x=localPage?seam:left;
    for(float edge:{seam,r}){
        box(edge,-184,1,366,.11f,1);
        box(edge,-196,3,12,.3f,1);
        box(edge==seam?edge:edge-9,-196,12,3,.3f,1);
    }
    text(seam-10,-171,localPage?LocalLanguage::menu("LOCAL"):LocalLanguage::menu("LAN PARTY"),175,.66f,false,6,true);
    if(localPage){
        const char *menu[]={LocalLanguage::menu("PLAY"),LocalLanguage::menu("LOCAL"),LocalLanguage::menu("OPTIONS"),LocalLanguage::menu("MAIN MENU")};
        for(int i=0;i<4;i++){
            const float y=first-17+i*17;
            if(i==1)box(left,y,181,17,.54f);
            text(left+17,y+15,menu[i],160,actionScale,false,0,false,i==1?1.f:.40f);
        }
    }
    const char *actionsText[]={LocalLanguage::menu("FIND MATCH"),LocalLanguage::menu("CREATE MATCH"),LocalLanguage::menu("CREATE A CLASS"),LocalLanguage::menu("KILLSTREAKS")};
    for(int i=0;i<actions();++i){
        float y=actionY(i);
        const bool hot=focus==i;
        if(hot)box(x,y,181,actionHeight,1,1);
        if(hot && pad)write(x+promptInset,y+promptBaseline,a,promptScale);
        text(x+actionInset,y+actionBaseline-1,localPage?(i?LocalLanguage::menu("LAN PARTY"):LocalLanguage::menu("SPLIT SCREEN")):actionsText[i],
             160,actionScale,hot);
    }
    const char *hints[]={LocalLanguage::menu("Find a match on your local network."),LocalLanguage::menu("Host a match on your local network."),
                         LocalLanguage::menu("Customize your multiplayer classes."),LocalLanguage::menu("Select your killstreak rewards.")};
    const char *help=localPage?(focus?LocalLanguage::menu("Play a custom game over the local network."):LocalLanguage::menu("Play together on this PC.")):hints[focus];
    const float y=localPage?-104.f:19.f;
    pointerMark(localPage?x+9:x-8,y-5);
    drawHomeHelp(localPage?x+17:x,y,help,localPage?161:174);
    const float white[]={1,1,1,1};
    if(auto *bar=stock("menu_mp_bar_shadow"))
        UI_DrawHandlePic(&scrPlaceFull,seam,167,r-seam,15,2,2,white,bar);
    else box(seam,167,r-seam,15,.43f);
    if(localPage){
        if(auto *logo=stock("menu_mp_background_logo"))
            UI_DrawHandlePic(&scrPlaceFull,r-238,96,228,107,2,2,white,logo);
    }else{
        const float rx=LobbyMetrics::listX(r);
        box(rx,-184,listWidth,rowHeight,.38f);
        box(rx,-168,listWidth,rowHeight,.19f);
        drawSeatBadge(0,rx,-176);
        const char *profile=CL_ControllerIndex_GetUsername();
#ifndef KISAK_SP
        Roster::Line line;
        line.draw(rx+1,-184,0,-1,profile && *profile?profile:LocalLanguage::menu("Player 1"));
        text(rx+1+Roster::inset,-171,line.label,listWidth-Roster::inset-6,.27f);
#else
        text(rx+nameInset,-171,profile && *profile?profile:LocalLanguage::menu("Player 1"),nameWidth,.27f);
#endif
        text(rx+nameInset,-155,LocalLanguage::menu("Add controllers in Create Match"),nameWidth,.265f);

        text(r-16,159,va("1/%d %s",NexoLan::seats,UI_SafeTranslateString("OPENBLOPS_LOCAL_PLAYERS")),
             238,.62f,false,6,true,.48f);
    }
    if(localPage){
        write(seam+5,179,"COD",.246f,false,true);
        text(seam+28,179,help,r-seam-34,.245f);
    }
}
#include "bo1_lan_guest.inl"
static void browser(){
    using namespace NexoLan;
    const auto &list=visibleRooms();
    int current=list.find(selected);
    if(current<0){selected={};focus=top=0;if(list.count)selectRow(0);}
    else selectRow(current);
    modalFrame(-291,-201,582,385);
    text(listX0,-161,LocalLanguage::menu("LAN PARTY"),310,.60f,false,6);
    const float col[]={listX0,-101,23,98,listX0+listW};
    const char *labels[]={LocalLanguage::menu("HOST"),LocalLanguage::menu("MAP"),LocalLanguage::menu("PLAYERS"),LocalLanguage::menu("TYPE")};
    box(listX0,firstRow-17,listW,17,.21f);
    for(int j=0;j<4;j++){
        float x=col[j],w=col[j+1]-x;
        text(x+5,firstRow-4,labels[j],w-8,.275f);
        box(x,firstRow,w-1,visibleRows*rowStep,.085f,1);
        box(x,firstRow,1,visibleRows*rowStep,.48f);
        box(x+1,firstRow,.7f,visibleRows*rowStep,.10f,1);
    }
    for(int i=top;i<list.count && i<top+visibleRows;i++){
        const auto &r=list.rows[i];
        const float y=firstRow+(i-top)*rowStep;
        const bool hot=i==focus;
        box(listX0,y,listW,rowStep-1,hot?1.f:i%2?.12f:.24f,hot?1.f:0.f);
        auto *title=UI_GetMapDisplayName(r.map);
        const char *kind=LocalLanguage::menu("ZOMBIES");
#ifndef KISAK_SP
        kind=UI_GetGameTypeDisplayName(r.mode);
#endif
        text(col[0]+5,y+16,r.name,167,.306f,hot);
        text(col[1]+5,y+16,title && *title?title:r.map,118,.306f,hot);
        text(col[2]+5,y+16,va("%d / %d",r.players,NexoLan::seats),65,.306f,hot);
        text(col[3]+5,y+16,kind && *kind?kind:r.mode,158,.306f,hot);
    }
    if(!list.count){
        if(!*message)text(listX0,169,*status()?LocalLanguage::menu(status()):LocalLanguage::menu("Looking for local matches..."),500,.28f);
    }
    else if(!*message){
        char peer[32];selected.format(peer);
        write(listX0,169,peer,.282f,false,true);
        text(270,169,list.rows[focus].players==NexoLan::seats?LocalLanguage::menu("FULL"):va("%d / %d",focus+1,list.count),156,.282f,false,0,true);
    }
}
static void optionsPanel(const char *a,const char *b){
    modalFrame(-183,-137,366,269);
    text(-160,-111,NexoLan::Ice::active()?"NEXO P2P":LocalLanguage::menu("LAN PARTY"),295,.51f,false,6);
    const bool es=LocalLanguage::spanish();
    const char *labels[]={LocalLanguage::caption("PARTY PRIVACY","PRIVACIDAD"),LocalLanguage::caption("JOIN IN PROGRESS","UNIRSE EN CURSO"),
        LocalLanguage::caption("PASSWORD","CLAVE DE SALA"),LocalLanguage::caption("WAIT FOR","ESPERAR A")};
    for(int i=0;i<settingsRows;++i){
        const float y=settingsTop+settingsStep*i;
        const bool hot=focus==i;
        box(-160,y,320,settingsStep-2,hot?1.f:.30f,hot?1.f:0.f);
        text(-144,y+15,labels[i],177,.31f,hot);
        const char *value=i==0 && NexoLan::Ice::roomLocked()?LocalLanguage::caption("LOCKED","BLOQUEADO"):
            i==0 && NexoLan::Ice::sharedHost()?(LocalLanguage::caption("ROOM LINK","ENLACE")):i==0 && NexoLan::Ice::active()?"P2P":i==0?(room.listed?(LocalLanguage::caption("OPEN","ABIERTA")):(LocalLanguage::caption("UNLISTED","SOLO IP"))):
            i==1?(room.joinInProgress?LocalLanguage::caption("YES","SI"):LocalLanguage::menu("NO")):
            i==2?((hostSecret.used || retainedPassword())?(LocalLanguage::caption("SET","ACTIVA")):(LocalLanguage::menu("NO PASSWORD"))):
            (room.waitPlayers>1?va("%d",room.waitPlayers):(LocalLanguage::caption("OFF","NO")));
        const bool toggle=(i==0 && !NexoLan::Ice::active()) || i==1 || i==3;
        optionValue(154,y+15,value,115,hot,toggle);
    }
    const char *help=focus==3?(LocalLanguage::caption("Wait up to 90 seconds, including local players.","Espera hasta 90 s. Incluye jugadores locales.")):
        focus==2 && NexoLan::Ice::active() && NexoLan::Lobby::host() && (!NexoLan::Ice::sharedHost() || NexoLan::Ice::count())?
            (LocalLanguage::caption("Create a new room to change this password.","Crea otra sala para cambiar la clave.")):
        focus==2?(LocalLanguage::caption("Optional. Confirm a blank password to remove it.","Clave opcional. Deja el campo en blanco para quitarla.")):
        focus==1 && room.joinInProgress && NexoLan::Ice::sharedHost()?
            LocalLanguage::caption("Only paired PCs can join.","Solo PC vinculadas por invitacion."):
        focus==1?(room.joinInProgress?
            (LocalLanguage::caption("Allow new players after the match starts.","Se puede entrar con la partida en curso.")):
            (LocalLanguage::caption("Block new players after the start.","Al empezar se cierran los ingresos."))):
        NexoLan::Ice::sharedHost()?LocalLanguage::caption("The link expires when the match starts.","El enlace vence al iniciar la partida."):
        NexoLan::Ice::active()?(LocalLanguage::caption("Only paired PCs can join.","Solo PC vinculadas por invitacion.")):
        room.listed?(LocalLanguage::caption("Show this match in Find Match on the local network.","La partida aparece en la lista LAN.")):
                    (LocalLanguage::caption("Hide from Find Match. Join by IP only.","La partida solo se encuentra por IP."));
    text(-160,19,*message?message:help,320,.27f);
    char ip[32]{};
    if(!NexoLan::Ice::active())NexoLan::address(ip,Dvar_GetInt("net_port"));
    box(-160,24,320,1,.2f,1);
    write(-160,46,NexoLan::Ice::active()?(LocalLanguage::caption("PRIVATE ROOM","SALA PRIVADA")):*ip?ip:LocalLanguage::menu("No local network"),.335f,false,true);
    text(-160,65,NexoLan::Ice::sharedHost()?(NexoLan::Ice::roomLocked()?
        LocalLanguage::caption("Room locked. Reopen with a new link to invite players.","Sala bloqueada. Abrela con otro enlace para invitar."):
        LocalLanguage::caption("Copy the room link to invite players.","Copia el enlace de sala para invitar.")):(NexoLan::Ice::active() || *ip)?(LocalLanguage::caption("Start Match to accept players.","Inicia la partida para recibir jugadores.")):
        (LocalLanguage::caption("Connect Ethernet or Wi-Fi to start.","Conecta Ethernet o Wi-Fi para empezar.")),320,.273f);
    text(-160,100,va("%s  %s",a,LocalLanguage::caption("Change","Cambiar")),166,.30f);
    box(49,83,111,25,.38f);
    text(58,101,va("%s  %s",b,LocalLanguage::caption("Done","Listo")),94,.30f);
}
#include "bo1_link_panel.inl"
#include "bo1_lan_keyboard_draw.inl"
static void draw(){
    if(!showing())return;
    if(page==Page::Inspect || (NexoLan::Ice::sharedGuest() &&
       (page==Page::Name || page==Page::GuestKey || page==Page::Ready))){
        pollGuest();if(page==Page::Closed)return;
    }
    char a[12]="Enter",b[12]="Esc",x[12]="F5",y[12]="Tab";
    const int port=bo1pad::host();
    if(port>=0){label(port,0,a);label(port,1,b);label(port,2,x);label(port,3,y);}
    if(page==Page::Inspect && NexoLan::Ice::sharedGuest()){
        Online::drawVerification(b);return;
    }
    backdrop();
    if(page==Page::Link){PanelCanvas fit;linkPanel(a,b);return;}
    if(page==Page::Settings){PanelCanvas fit;optionsPanel(a,b);return;}
    if(page==Page::Inspect){
        box(-172,-36,344,72,.67f);
        const bool es=spanish();
        text(-147,-5,LocalLanguage::caption("JOIN ROOM","UNIRSE A LA SALA"),291,.48f,false,6);
        text(-147,17,requestedRoom?(LocalLanguage::caption("Checking the lobby...","Consultando la sala...")):
            NexoLan::secureState()==NexoLan::SecureState::Discovering?
            (LocalLanguage::caption("Waiting for the host to respond...","Esperando respuesta del anfitrion...")):
            (LocalLanguage::caption("Verifying the connection...","Verificando la conexion...")),294,.30f);
        text(-270,210,va("%s   %s",b,LocalLanguage::menu("Back")),90,.31f);return;
    }
    if(page==Page::Ready)guestLobby(a,port>=0);
    else if(editing()){PanelCanvas fit;Osk::form(port);return;}
    else if(page==Page::Find)browser();
    else home(a,port>=0);
    if(*message)text(-271,161,message,533);
    text(-270,210,va("%s   %s",b,LocalLanguage::menu("Back")),90,.31f);
    if(page==Page::Find){
        text(-135,210,va("%s   %s",x,LocalLanguage::menu("Refresh")),105,.31f);
        text(18,210,va("%s   %s",a,LocalLanguage::menu("Select")),94,.31f);
        text(161,210,va("%s   %s",y,LocalLanguage::menu("Join by IP")),119,.31f);
    }else text(268,210,va("%s   %s",a,LocalLanguage::menu("Select")),115,.31f,false,0,true);
}
}

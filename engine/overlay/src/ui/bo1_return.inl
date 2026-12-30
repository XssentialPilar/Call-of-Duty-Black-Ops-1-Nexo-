// Called on the main UI thread after native frontend reconstruction.
// Reacquire menus by name every time. Level-local material pointers expire.
static void returnToLobby(){
    namespace L=NexoLan::Lobby;
    if(!L::waiting() || NexoLan::gameTransportOwned())return;
    auto *dc=&UI_GetInfo(0)->uiDC;
    auto *m=Menu_GetFocused(dc);
    const char *name=m && m->window.name?m->window.name:"";
    if(!L::restore){
        if(L::host() && !room.active)L::leave();
        return;
    }
    if(!Com_IsMenuLevel(nullptr) && CL_GetLocalClientConnectionState(0)>=CA_CONNECTING)return;
#ifdef KISAK_SP
    // Opening the TV runs scripts that change onlinegame. Defer them until
    // the menu level has validated the frontend gamestate and is active.
    if(CL_GetLocalClientConnectionState(0)!=CA_ACTIVE || !Com_IsMenuLevel(nullptr))return;
    if(Named(name,"main_text")){
        static unsigned last=0;
        const auto now=GetTickCount();
        if(now-last<1500)return;
        last=now;
        for(int i=0;i<m->itemCount;++i){
            auto *it=m->items[i];
            if(it && Named(it->window.name,"main_button3")){
                Item_RunEventScript(0,dc,it,"action");return;
            }
        }
        return;
    }
    if(!Named(name,"main_online"))return;
#else
    if(!Named(name,"main_text"))return;
#endif
    L::restore=false;
    if(L::guest()){
        Party::enter(Party::Page::Ready);
        Party::selected=L::peer;
        I_strncpyz(Party::draft,L::nick,sizeof Party::draft);
        Party::requestedRoom=true;
        if(N4_BackgroundTest())BO1_Trace("LAN guest returned");
        return;
    }
    if(!returnRoom.lan || !returnRoom.active){L::leave();return;}
    Party::enter(Party::Page::Home);
    I_strncpyz(Party::draft,returnRoom.aliases.text[0],sizeof Party::draft);
    Party::create();
    if(!room.active || !room.lan){L::leave();return;}
    room=returnRoom;room.focus=0;room.picker=false;
    for(auto &held:room.last)held=7;
#ifndef KISAK_SP
    // OpenSplitLobby chose a valid fallback if the saved DLC was removed.
    if(CL_SplitScreenCanStartMap(L::last.server.map))
        Dvar_SetStringByName("ui_mapname",L::last.server.map);
    Dvar_SetStringByName("ui_gametype",L::last.server.mode);
#endif
    if(N4_BackgroundTest())BO1_Trace("LAN host returned");
}

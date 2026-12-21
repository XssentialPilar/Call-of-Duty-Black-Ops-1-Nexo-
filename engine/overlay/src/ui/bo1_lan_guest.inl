// Guest-only prejoin view. Roster data is refreshed while editing on this PC.
static void guestLobby(const char *a,bool pad){
    using namespace LobbyMetrics;
    const bool es=spanish();
    // Never infer presence from the cached map, a local draft or a stale probe.
    const bool secure=NexoLan::secureReady(selected);
    const bool closed=secure && NexoLan::roomClosed(selected);
    const auto *live=secure && !closed?currentRoom():nullptr;
    const bool waiting=live && live->inLobby;
    const bool full=live && !waiting && live->server.players>=NexoLan::seats;
    const bool canJoin=canEnter(live);
    const char *state=!secure?(es?"SIN CONEXION":"DISCONNECTED"):closed?(es?"CERRADA":"CLOSED"):
        !live?(es?"ACTUALIZANDO":"UPDATING"):waiting?(es?"EN SALA":"IN LOBBY"):
        full?(es?"LLENA":"FULL"):live->inProgress?(es?"EN CURSO":"IN PROGRESS"):
        canJoin?(es?"LISTA":"READY"):(es?"ESPERANDO":"WAITING");
    const float half=scrPlaceFull.realViewportSize[0]*scrPlaceFull.scaleRealToVirtual[0]*.5f;
    const float r=(std::min)(366.f,half-26);
    const float width=(std::min)(293.f,r-seam-34.f);
    const float rx=LobbyMetrics::listX(r,width);
    for(float edge:{seam,r}){
        box(edge,-184,1,366,.17f,1);
        box(edge,-196,3,12,.34f,1);
        box(edge==seam?edge:edge-9,-196,12,3,.34f,1);
    }
    text(seam-10,-171,NexoLan::Ice::active()?"NEXO P2P":"LAN PARTY",176,.66f,false,6,true);
    const char *rows[]={es?"UNIRSE":"JOIN MATCH",es?"CREAR UNA CLASE":"CREATE A CLASS",
        es?"RACHAS DE BAJAS":"KILLSTREAKS",es?"RANGO":"RANK DISPLAY"};
    for(int i=0;i<actions();++i){
        const bool hot=i==focus;
        const float y=actionY(i);
        if(hot)box(left,y,181,actionHeight,1,1);
        if(hot && pad && (i || canJoin))write(left+promptInset,y+promptBaseline,a,promptScale);
        text(left+actionInset,y+actionBaseline-1,rows[i],i==0?81.f:i==3?97.f:160.f,actionScale,hot);
        if(!i)text(seam-6,y+actionBaseline-2,va("(%s)",state),75,.235f,hot,0,true);
#ifndef KISAK_SP
        if(i==3){
            const char *style=rankStyle==0?(es?"AMBOS":"BOTH"):rankStyle==1?(es?"NIVEL":"LEVEL"):(es?"ICONO":"ICON");
            text(seam-5,y+actionBaseline-2,va("< %s >",style),60,.263f,hot,0,true);
        }
#endif
    }
    const char *help[]={canJoin?(es?"Entrar en la partida.":"Join the match."):
        waiting?(es?"El anfitrion inicia la partida.":"The host starts the next match."):
        full?(es?"No quedan plazas libres.":"No open slots."):
        closed?(es?"Ingreso en curso desactivado.":"Joining in progress is disabled."):
        !secure?(es?"Sin respuesta del anfitrion.":"No response from the host."):
        (es?"Consultando al anfitrion.":"Checking with the host."),
        es?"Editar tus clases.":"Edit your classes.",es?"Elegir tus rachas.":"Choose your killstreaks.",
        es?"Mostrar tu nivel, insignia o ambos.":"Show your level, icon or both."};
    text(left+3,-43,help[focus],175,.28f);
    const auto &server=live?live->server:readyServer;
    const char *title=*server.map?UI_GetMapDisplayName(server.map):nullptr;
    const char *kind="ZOMBIES";
#ifndef KISAK_SP
    kind=*server.mode?UI_GetGameTypeDisplayName(server.mode):nullptr;
#endif
    const float white[]={1,1,1,1};
    char key[80];
    snprintf(key,sizeof key,NexoLan::zombies?"preview_%s":"menu_%s_map_select_final",server.map);
    auto *img=*server.map?stock(key):nullptr;
    if(!img && *server.map){
        for(int i=0;i<sharedUiInfo.mapCount;++i)
            if(Named(sharedUiInfo.mapList[i].mapLoadName,server.map)){
                img=UI_GetLevelShot(i);break;
            }
    }
    if(img)UI_DrawHandlePic(&scrPlaceFull,left,46,174,131,2,2,white,img);
    box(left,140,174,37,.60f);
    text(seam-13,155,title && *title?title:server.map,160,.32f,false,6,true);
    text(seam-13,171,kind && *kind?kind:server.mode,160,.265f,false,0,true);
    // One row per live server entry. Headings and contents share the
    // same alignment edge. The first member is the verified primary host.
    const float right=rx+width-8.f;
    const float names=rx+(NexoLan::zombies?8.f:29.f);
    const float role=right-120.f;
    const float statusWidth=76.f;
    box(rx,-184,width,19,.48f);
    text(names,-170,es?"JUGADOR":"PLAYER",role-names-4,.265f);
    text(right,-170,es?"ESTADO":"STATUS",statusWidth,.265f,false,0,true);
    box(rx,-165,width,.65f,.22f,1);
    if(live){
        char label[NexoLan::maxName+1]{};
        const bool returned=waiting && NexoLan::Lobby::guest() && NexoLan::Lobby::seat>=0;
        const char *display=NexoLan::GuestId::assigned(draft,returned?NexoLan::Lobby::seat:-1,label);
        int self=-1;
        if(returned && display && *display){
            for(int i=0;i<server.players && i<NexoLan::seats;++i){
                if(!Named(display,live->players[i].name))continue;
                if(!i || self>=0){self=-1;break;}
                self=i;
            }
        }
        for(int i=0;i<server.players && i<NexoLan::seats;++i){
            const auto &p=live->players[i];
            const float y=rowY(-164,i);
            const float base=y+12.6f;
            box(rx,y,width,rowHeight,i%2?.24f:.39f);
            const bool mine=i==self;
            if(mine)box(rx,y,1.5f,rowHeight,.86f,1);
#ifndef KISAK_SP
            if(p.rank>0 && (!mine || rankStyle!=2))text(rx+6,base,va("%d",p.rank),14,.24f);
            if(mine && rankStyle!=1 && p.rank>0 && LiveStorage_OfflineStatsReady(0)){
                Material *icon=nullptr;
                const int prestige=LiveStats_GetPrestige(0);
                CL_GetRankIcon(p.rank-1,prestige>=0 && prestige<=15?prestige:0,&icon);
                if(icon)UI_DrawHandlePic(&scrPlaceFull,rx+15,y+2,12,12,2,2,white,icon);
            }
#endif
            text(names,base,p.name,role-names-4,.269f);
            if(!i)write(role,base,es?"ANFITRION":"HOST",.224f,false,true);
            else if(mine)write(role,base,es?"TU":"YOU",.224f,false,true);
            const char *connection=waiting?(es?"EN SALA":"IN LOBBY"):
                p.loading?(es?"CARGANDO":"LOADING"):
                !live->inProgress?(es?"ESPERANDO":"WAITING"):(es?"EN PARTIDA":"IN MATCH");
            text(right,base,connection,statusWidth,.241f,false,0,true,.92f);
        }
        // Before joining there is no server seat for this client. A local
        // loadout preview belongs in the left column, outside the roster.
#ifndef KISAK_SP
        if(!waiting && *draft){
            const bool stats=LiveStorage_OfflineStatsReady(0);
            const int rank=stats?LiveStats_GetRank(0):-1;
            float x=left+4;
            if(rank>=0 && rank<50){
                if(rankStyle!=2){text(x,7,va("%d",rank+1),14,.26f);x+=15;}
                if(rankStyle!=1){
                    Material *icon=nullptr;
                    const int prestige=LiveStats_GetPrestige(0);
                    CL_GetRankIcon(rank,prestige>=0 && prestige<=15?prestige:0,&icon);
                    if(icon){UI_DrawHandlePic(&scrPlaceFull,x,-6,15,15,2,2,white,icon);x+=18;}
                }
            }
            text(x,7,draft,seam-x-7,.27f);
        }
#endif
        text(rx+width,157,va("%d/%d %s",server.players,NexoLan::seats,es?"JUGADORES":"PLAYERS"),
             width,.60f,false,6,true,.59f);
    }else{
        text(names,-145,state,width-30,.27f,false,0,false,.75f);
    }
    box(seam,167,r-seam,15,.47f);
    const char *hint=!secure?(es?"Se perdio la conexion con el anfitrion.":"Connection to the host lost."):
        closed?(es?"El anfitrion ha cerrado el acceso.":"The host has closed access."):
        !live?(es?"Actualizando la lista de jugadores.":"Updating player list."):
        waiting?(es?"Esperando al anfitrion.":"Waiting for the host."):
        full?(es?"Partida llena.":"Match full."):
        canJoin && live->inProgress && NexoLan::zombies?
            (es?"Al unirte, observaras hasta la siguiente ronda.":"Join now to spectate until the next round."):
        canJoin?(es?"Selecciona Unirse cuando estes listo.":"Select Join Match when you are ready."):
        (es?"Esperando el inicio de la partida.":"Waiting for the match to start.");
    text(seam+7,179,hint,r-seam-15,.25f);
}

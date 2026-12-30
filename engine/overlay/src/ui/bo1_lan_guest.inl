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
    const char *state=!secure?(LocalLanguage::caption("DISCONNECTED","SIN CONEXION")):closed?(LocalLanguage::caption("CLOSED","CERRADA")):
        !live?(LocalLanguage::caption("UPDATING","ACTUALIZANDO")):waiting?(LocalLanguage::caption("IN LOBBY","EN SALA")):
        full?(LocalLanguage::caption("FULL","LLENA")):live->inProgress?(LocalLanguage::caption("IN PROGRESS","EN CURSO")):
        canJoin?(LocalLanguage::caption("READY","LISTA")):(LocalLanguage::caption("WAITING","ESPERANDO"));
    const float half=scrPlaceFull.realViewportSize[0]*scrPlaceFull.scaleRealToVirtual[0]*.5f;
    const float r=(std::min)(366.f,half-26);
    const float width=(std::min)(293.f,r-seam-34.f);
    const float rx=LobbyMetrics::listX(r,width);
    for(float edge:{seam,r}){
        box(edge,-184,1,366,.17f,1);
        box(edge,-196,3,12,.34f,1);
        box(edge==seam?edge:edge-9,-196,12,3,.34f,1);
    }
    text(seam-10,-171,NexoLan::Ice::active()?"NEXO P2P":LocalLanguage::menu("LAN PARTY"),176,.66f,false,6,true);
    const char *rows[]={LocalLanguage::caption("JOIN MATCH","UNIRSE"),LocalLanguage::caption("CREATE A CLASS","CREAR UNA CLASE"),
        LocalLanguage::caption("KILLSTREAKS","RACHAS DE BAJAS"),LocalLanguage::caption("RANK DISPLAY","RANGO"),
        LocalLanguage::caption("PLAYERCARD","TARJETA DE JUGADOR")};
    for(int i=0;i<actions();++i){
        const bool hot=i==focus;
        const float y=actionY(i);
        if(hot)box(left,y,181,actionHeight,1,1);
        if(hot && pad && (i || canJoin))write(left+promptInset,y+promptBaseline,a,promptScale);
        text(left+actionInset,y+actionBaseline-1,rows[i],i==0?81.f:i==3?97.f:160.f,actionScale,hot);
        if(!i)text(seam-6,y+actionBaseline-2,va("(%s)",state),75,.235f,hot,0,true);
#ifndef KISAK_SP
        if(i==3){
            const char *style=rankStyle==0?(LocalLanguage::caption("BOTH","AMBOS")):rankStyle==1?(LocalLanguage::caption("LEVEL","NIVEL")):(LocalLanguage::caption("ICON","ICONO"));
            const float tone=hot?0.f:1.f,color[]={tone,tone,tone,1.f};
            NexoArrows::value(seam-5,y+actionBaseline-2,style,60,.263f,color,false,hot?0:3,hot);
        }
#endif
    }
    const char *help[]={canJoin?(LocalLanguage::caption("Join the match.","Entrar en la partida.")):
        waiting?(LocalLanguage::caption("The host starts the next match.","El anfitrion inicia la partida.")):
        full?(LocalLanguage::caption("No open slots.","No quedan plazas libres.")):
        closed?(LocalLanguage::caption("Joining in progress is disabled.","Ingreso en curso desactivado.")):
        !secure?(LocalLanguage::caption("No response from the host.","Sin respuesta del anfitrion.")):
        (LocalLanguage::caption("Checking with the host.","Consultando al anfitrion.")),
        LocalLanguage::caption("Edit your classes.","Editar tus clases."),LocalLanguage::caption("Choose your killstreaks.","Elegir tus rachas."),
        LocalLanguage::caption("Show your level, icon or both.","Mostrar tu nivel, insignia o ambos."),
        LocalLanguage::caption("Edit your emblem, background and clan.","Editar el emblema, fondo y clan.")};
    text(left+3,NexoLan::zombies?-43.f:-33.f,help[focus],175,.28f);
    const auto &server=live?live->server:readyServer;
    const char *mapName=Content_MapPresent(server.map)?server.map:"";
    const char *title=*mapName?UI_GetMapDisplayName(mapName):nullptr;
    const char *kind=LocalLanguage::menu("ZOMBIES");
#ifndef KISAK_SP
    kind=*server.mode?UI_GetGameTypeDisplayName(server.mode):nullptr;
#endif
    const float white[]={1,1,1,1};
    char key[80];
    snprintf(key,sizeof key,NexoLan::zombies?"preview_%s":"menu_%s_map_select_final",mapName);
    auto *img=*mapName?stock(key):nullptr;
    if(!img && *mapName){
        for(int i=0;i<sharedUiInfo.mapCount;++i)
            if(Named(sharedUiInfo.mapList[i].mapLoadName,mapName)){
                img=UI_GetLevelShot(i);break;
            }
    }
    if(img)UI_DrawHandlePic(&scrPlaceFull,left,46,174,131,2,2,white,img);
    box(left,140,174,37,.60f);
    text(seam-13,155,title && *title?title:mapName,160,.32f,false,6,true);
    text(seam-13,171,kind && *kind?kind:server.mode,160,.265f,false,0,true);
    // One row per live server entry. Headings and contents share the
    // same alignment edge. The first member is the verified primary host.
    const float right=rx+width-8.f;
    float names=rx+8.f;
#ifndef KISAK_SP
    const float cards=rx+1.f;
    names=cards+Roster::inset;
#endif
    const float role=right-120.f;
    const float statusWidth=76.f;
    box(rx,-184,width,19,.48f);
    text(names,-170,LocalLanguage::caption("PLAYER","JUGADOR"),role-names-4,.265f);
    text(right,-170,LocalLanguage::caption("STATUS","ESTADO"),statusWidth,.265f,false,0,true);
    box(rx,-165,width,.65f,.22f,1);
    if(live){
#ifdef KISAK_SP
        char label[NexoLan::maxName+1]{};
        const bool returned=waiting && NexoLan::Lobby::guest() && NexoLan::Lobby::seat>=0;
        const char *display=NexoLan::GuestId::assigned(NexoLan::Lobby::nick,returned?NexoLan::Lobby::seat:-1,label);
        int self=-1;
        if(returned && display && *display){
            for(int i=0;i<server.players && i<NexoLan::seats;++i){
                if(!Named(display,live->players[i].name))continue;
                if(!i || self>=0){self=-1;break;}
                self=i;
            }
        }
#else
        // currentRoom() has already validated this peer and roster. A name
        // or the original game slot cannot identify a compacted lobby row.
        const int self=NexoLan::Cards::ownRow();
#endif
        for(int i=0;i<server.players && i<NexoLan::seats;++i){
            const auto &p=live->players[i];
            const float y=rowY(-164,i);
            const float base=y+12.6f;
            box(rx,y,width,rowHeight,i%2?.24f:.39f);
            const bool mine=i==self;
            if(mine)box(rx,y,1.5f,rowHeight,.86f,1);
#ifndef KISAK_SP
            Roster::Line line;
            line.draw(cards,y,-1,i,p.name,mine?rankStyle:0,p.rank);
            text(names,base,line.label,role-names-4,.269f);
#else
            text(names,base,p.name,role-names-4,.269f);
#endif
            if(!i)write(role,base,LocalLanguage::caption("HOST","ANFITRION"),.224f,false,true);
            else if(mine)write(role,base,LocalLanguage::caption("YOU","TU"),.224f,false,true);
            const char *connection=waiting?(LocalLanguage::caption("IN LOBBY","EN SALA")):
                p.loading?(LocalLanguage::caption("LOADING","CARGANDO")):
                !live->inProgress?(LocalLanguage::caption("WAITING","ESPERANDO")):(LocalLanguage::caption("IN MATCH","EN PARTIDA"));
            text(right,base,connection,statusWidth,.241f,false,0,true,.92f);
        }
        // Before joining there is no server seat for this client. A local
        // loadout preview belongs in the left column, outside the roster.
#ifndef KISAK_SP
        if(self<0 && *NexoLan::Lobby::nick){
            const float x=left+4;
            Roster::Line line;
            line.draw(x,-6,0,-1,NexoLan::Lobby::nick,rankStyle);
            text(x+Roster::inset,7,line.label,seam-x-Roster::inset-7,.27f);
        }
#endif
        text(rx+width,157,va("%d/%d %s",server.players,NexoLan::seats,LocalLanguage::caption("PLAYERS","JUGADORES")),
             width,.60f,false,6,true,.59f);
    }else{
        text(names,-145,state,width-30,.27f,false,0,false,.75f);
    }
    box(seam,167,r-seam,15,.47f);
    const char *hint=!secure?(LocalLanguage::caption("Connection to the host lost.","Se perdio la conexion con el anfitrion.")):
        closed?(LocalLanguage::caption("The host has closed access.","El anfitrion ha cerrado el acceso.")):
        !live?(LocalLanguage::caption("Updating player list.","Actualizando la lista de jugadores.")):
        waiting?(LocalLanguage::caption("Waiting for the host.","Esperando al anfitrion.")):
        full?(LocalLanguage::caption("Match full.","Partida llena.")):
        canJoin && live->inProgress && NexoLan::zombies?
            (LocalLanguage::caption("Join now to spectate until the next round.","Al unirte, observaras hasta la siguiente ronda.")):
        canJoin?(LocalLanguage::caption("Select Join Match when you are ready.","Selecciona Unirse cuando estes listo.")):
        (LocalLanguage::caption("Waiting for the match to start.","Esperando el inicio de la partida."));
    text(seam+7,179,hint,r-seam-15,.25f);
}

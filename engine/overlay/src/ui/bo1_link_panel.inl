static void linkPanel(const char *a,const char *b){
    namespace ice=NexoLan::Ice;
    using Admission::View;
    const bool closed=ice::roomLocked();
    const bool guestsView=Admission::view==View::Guests;
    const bool confirm=Admission::view==View::Confirm;
    const bool managing=guestsView || confirm;
    const char *link=closed || managing?nullptr:ice::roomCode();
    const bool expired=!link && linkReady;
    const bool failed=!link && ice::roomUnavailable();
    const auto bridge=ice::bridgeState();
    const auto usage=ice::routesInUse();
    const auto incoming=ice::inboundContact();
    const int guests=waitingPlayers();
    if(queuedRoomCopy && (closed || managing || !IN_IsForegroundWindow() || failed || expired ||
                         queuedRoomCopy!=GetClipboardSequenceNumber())){
        queuedRoomCopy=0;
        error(LocalLanguage::caption("Not copied. Select Copy when ready.","No se copio. Pulsa Copiar cuando este listo."));
    }
    if(link && queuedRoomCopy){
        const DWORD sequence=queuedRoomCopy;
        queuedRoomCopy=0;
        copyHostLink(sequence);
    }
    if(link)linkReady=true;
    const auto left=ice::remaining();
    modalFrame(-267,-180,534,356);
    const char *remove=LocalLanguage::caption("REMOVE GUEST","EXPULSAR INVITADO");
    text(-245,-153,managing?remove:LocalLanguage::caption("ROOM LINK","ENLACE DE SALA"),337,.56f,false,6);
    text(245,-156,NexoLan::zombies?"NEXO   /   ZM":"NEXO   /   MP",127,.31f,false,0,true);
    const char *route=usage.checking?va(LocalLanguage::caption("Checking route   %u","Comprobando ruta   %u"),usage.checking):
        (usage.direct || usage.turn || usage.web)?
            va("P2P  %u     /     TURN  %u     /     itty.ws  %u",usage.direct,usage.turn,usage.web):
        bridge==ice::BridgeState::Listening?LocalLanguage::caption("Encrypted bridge available","Puente cifrado disponible"):
        bridge==ice::BridgeState::Connecting?LocalLanguage::caption("Connecting to encrypted bridge...","Preparando el puente cifrado..."):
        bridge==ice::BridgeState::Unavailable?LocalLanguage::caption("Bridge unavailable","Puente no disponible"):
        LocalLanguage::caption("Share privately with your group.","Comparte el enlace en privado.");
    text(-244,-111,route,335,.30f);
    text(244,-111,managing?va("%d / %d",1+(confirm?Admission::index:focus),Admission::count):
        closed?LocalLanguage::caption("LOCKED","BLOQUEADO"):failed?LocalLanguage::caption("UNAVAILABLE","SIN RED"):
        !link?(expired?LocalLanguage::caption("EXPIRED","VENCIDO"):LocalLanguage::caption("PREPARING","PREPARANDO")):
        ice::unlimited()?LocalLanguage::caption("UNTIL MATCH START","HASTA EL INICIO"):va("%u:%02u",left/60,left%60),145,.31f,false,0,true);
    box(-245,-99,490,90,.60f);
    if(link && !hiddenLink){
        const size_t n=std::strlen(link);
        const size_t width=(std::max)(size_t(73),(n+5)/6);
        const int lines=int((n+width-1)/width);
        char part[1+(ice::maxCode+5)/6]{};
        for(int i=0;i<lines;++i){
            auto pos=i*width,len=(std::min)(width,n-pos);
            std::memcpy(part,link+pos,len);part[len]=0;
            text(-236,-50+(i-.5f*(lines-1))*13,part,472,.267f);
        }
        SecureZeroMemory(part,sizeof part);
    }else{
        const char *title=confirm?Admission::list[Admission::index].name:
            guestsView?LocalLanguage::caption("Choose a guest. All players on that PC will leave.","Elige un invitado. Saldran todos los jugadores de esa PC."):
            closed?LocalLanguage::caption("Room locked. Reopen with a new link to invite players.","Sala bloqueada. Abrela con otro enlace para invitar."):
            link?LocalLanguage::caption("Link hidden","Enlace oculto"):
            failed?LocalLanguage::caption("Check your network and create the room again.","Revisa la red y vuelve a crear la sala."):
            expired?LocalLanguage::caption("Generate a new link to invite more players.","Genera otro enlace para invitar."):
            LocalLanguage::caption("Connecting to encrypted bridge...","Preparando el puente cifrado...");
        text(-232,-61,title,460,.32f);
        text(-232,-32,confirm?LocalLanguage::caption("Remove this guest and lock the room?","Quieres expulsar al invitado y bloquear la sala?"):
            ice::bridgeOnly()?LocalLanguage::caption("PRIVATE ROUTE ONLY","SOLO RUTA PRIVADA"):
            usage.configured?"P2P   /   TURN   /   itty.ws":LocalLanguage::caption("AUTOMATIC   /   P2P + itty.ws","AUTOMATICA   /   P2P + itty.ws"),460,.27f);
    }
    if(link && !ice::unlimited())box(-245,-10,490.f*left/60.f,1,.72f,1);
    const char *labels[]={queuedRoomCopy?LocalLanguage::caption("PREPARING COPY...","PREPARANDO COPIA..."):
        LocalLanguage::caption("COPY ROOM LINK","COPIAR ENLACE DE SALA"),LocalLanguage::caption("LINK LIFETIME","VIGENCIA"),
        LocalLanguage::caption("GENERATE NEW LINK","GENERAR OTRO ENLACE"),
        hiddenLink?LocalLanguage::caption("SHOW LINK","MOSTRAR ENLACE"):LocalLanguage::caption("HIDE LINK","OCULTAR ENLACE"),
        LocalLanguage::caption("LOCK ROOM","BLOQUEAR SALA"),remove};
    for(int i=top;i<linkRows() && i<top+Admission::pageRows;i++){
        const float y=Admission::rowY+(i-top)*Admission::step;
        const bool hot=i==focus;
        const char *label=guestsView?Admission::list[i].name:
            confirm?(i?remove:LocalLanguage::caption("Cancel","Cancelar")):
            closed?(i?LocalLanguage::caption("REOPEN WITH NEW LINK","ABRIR CON OTRO ENLACE"):remove):labels[i];
        box(-245,y,490,Admission::step-2,hot?1.f:.30f,hot?1.f:0.f);
        text(-235,y+13,label,298,.29f,hot);
        if(managing || closed)continue;
        if(i==0){
            const char *activity=incoming==ice::Contact::Checking?LocalLanguage::caption("Request received","Solicitud recibida"):
                incoming==ice::Contact::Verifying?LocalLanguage::caption("Verifying entry","Verificando acceso"):
                guests?va(LocalLanguage::caption("Guests in lobby  %d","Invitados en sala  %d"),guests):
                !link?"":incoming==ice::Contact::Previous?LocalLanguage::caption("Previous request","Solicitud anterior"):
                LocalLanguage::caption("Awaiting request","Esperando solicitud");
            text(234,y+13,activity,167,.28f,hot,0,true);
        }
        if(i==1)optionValue(234,y+13,ice::unlimited()?LocalLanguage::caption("UNTIL MATCH START","HASTA EL INICIO"):
            LocalLanguage::caption("1 minute","1 minuto"),167,hot);
    }
    text(-244,119,*message?message:guestsView?"":confirm || (!closed && focus==5)?
        LocalLanguage::caption("Choose a guest. All players on that PC will leave.","Elige un invitado. Saldran todos los jugadores de esa PC."):
        closed || focus==2 || focus==4?
        LocalLanguage::caption("The old link stops working. Connected players stay in the room.","El anterior deja de servir. Los jugadores conectados siguen en la sala."):
        LocalLanguage::caption("The link expires when the match starts.","El enlace vence al iniciar la partida."),488,.28f);
    box(-245,129,490,1,.2f,1);
    text(-244,154,va("%s   %s",b,LocalLanguage::caption("Back","Volver")),157,.30f);
    text(244,154,va("%s   %s",a,LocalLanguage::caption("Select","Elegir")),157,.30f,false,0,true);
}

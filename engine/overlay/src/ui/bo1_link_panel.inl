static void linkPanel(const char *a,const char *b){
    namespace ice=NexoLan::Ice;
    const bool es=spanish();
    const char *link=ice::roomCode();
    const auto port=ice::roomPort();
    const bool changed=port==ice::PortState::Changed;
    const bool expired=!link && linkReady;
    const bool failed=!link && ice::roomUnavailable();
    const auto bridge=ice::bridgeState();
    const auto usage=ice::routesInUse();
    const bool local=link && !ice::publicRoute() && bridge==ice::BridgeState::Off;
    const auto incoming=ice::inboundContact();
    const int guests=waitingPlayers();
    if(queuedRoomCopy && (!IN_IsForegroundWindow() || changed || failed || expired ||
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
    text(-245,-153,LocalLanguage::caption("ROOM LINK","ENLACE DE SALA"),337,.56f,false,6);
    text(245,-156,NexoLan::zombies?"NEXO   /   ZM":"NEXO   /   MP",127,.31f,false,0,true);
    const char *route=ice::bridgeOnly()?
        (bridge==ice::BridgeState::Listening?(LocalLanguage::caption("Encrypted bridge only","Solo puente cifrado")):
        bridge==ice::BridgeState::Connecting?(LocalLanguage::caption("Connecting to bridge...","Conectando al puente...")):
        (LocalLanguage::caption("Bridge unavailable","Puente no disponible"))):changed?(LocalLanguage::caption("Port changed. Generate a new link.","El puerto cambio. Renueva el enlace.")):
        usage.checking?va(LocalLanguage::caption("Checking route   %u","Comprobando ruta   %u"),usage.checking):
        (usage.direct || usage.turn || usage.web)?
            va("P2P  %u     /     TURN  %u     /     itty.ws  %u",usage.direct,usage.turn,usage.web):
        bridge==ice::BridgeState::Listening?(LocalLanguage::caption("Encrypted bridge available","Puente cifrado disponible")):
        bridge==ice::BridgeState::Connecting?(LocalLanguage::caption("Connecting to encrypted bridge...","Preparando el puente cifrado...")):
        bridge==ice::BridgeState::Unavailable?(LocalLanguage::caption("Bridge unavailable. Trying direct.","Sin puente. Probando ruta directa.")):
        port==ice::PortState::Checking?(LocalLanguage::caption("Checking direct routes...","Buscando rutas directas...")):
        local?(LocalLanguage::caption("Private addresses only. No public route.","Solo direcciones privadas. Sin ruta publica.")):
        port==ice::PortState::Temporary?(LocalLanguage::caption("Temporary UDP port confirmed","Puerto UDP temporal confirmado")):
        port==ice::PortState::Unconfirmed?(LocalLanguage::caption("Public address. Inbound access unverified.","Direccion publica. Entrada sin verificar.")):
        (LocalLanguage::caption("Share privately with your group.","Comparte el enlace en privado."));
    text(-244,-111,route,335,.30f);
    text(244,-111,changed?(LocalLanguage::caption("RENEW","RENOVAR")):failed?(LocalLanguage::caption("UNAVAILABLE","SIN RED")):!link?(expired?(LocalLanguage::caption("EXPIRED","VENCIDO")):(LocalLanguage::caption("PREPARING","PREPARANDO"))):
        ice::unlimited()?(LocalLanguage::caption("NO EXPIRY","SIN LIMITE")):va("%u:%02u",left/60,left%60),145,.31f,false,0,true);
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
    }else text(-232,-48,link?(LocalLanguage::caption("Link hidden","Enlace oculto")):changed?
        (LocalLanguage::caption("Generate a new link for the available route.","Genera otro enlace para usar la ruta disponible.")):failed?
        (LocalLanguage::caption("Check your network and create the room again.","Revisa la red y vuelve a crear la sala.")):expired?
        (LocalLanguage::caption("Generate a new link to invite more players.","Genera otro enlace para invitar.")):
        (LocalLanguage::caption("Getting network address...","Obteniendo direccion de red...")),460,.32f);
    if(link && !ice::unlimited())box(-245,-10,490.f*left/60.f,1,.72f,1);
    const char *labels[]={queuedRoomCopy?(LocalLanguage::caption("PREPARING COPY...","PREPARANDO COPIA...")):
        (LocalLanguage::caption("COPY ROOM LINK","COPIAR ENLACE DE SALA")),LocalLanguage::caption("LINK LIFETIME","VIGENCIA"),
        LocalLanguage::caption("GENERATE NEW LINK","GENERAR OTRO ENLACE"),
        hiddenLink?(LocalLanguage::caption("SHOW LINK","MOSTRAR ENLACE")):(LocalLanguage::caption("HIDE LINK","OCULTAR ENLACE")),
        LocalLanguage::caption("PASTE GUEST LINK","PEGAR ENLACE DE INVITADO")};
    for(int i=0;i<linkRows();i++){
        float y=-2.f+i*20;
        const bool hot=i==focus;
        box(-245,y,490,18,hot?1.f:.30f,hot?1.f:0.f);
        text(-235,y+14,labels[i],298,.29f,hot);
        if(i==0){
            const char *activity=incoming==ice::Contact::Checking?(LocalLanguage::caption("Request received","Solicitud recibida")):
                incoming==ice::Contact::Verifying?(LocalLanguage::caption("Verifying entry","Verificando acceso")):
                guests?va(LocalLanguage::caption("Guests in lobby  %d","Invitados en sala  %d"),guests):
                !link?"":incoming==ice::Contact::Previous?(LocalLanguage::caption("Previous request","Solicitud anterior")):
                local?(LocalLanguage::caption("Private network only","Solo red privada")):
                (LocalLanguage::caption("Awaiting request","Esperando solicitud"));
            text(234,y+14,activity,167,.28f,hot,0,true);
        }
        if(i==4){
            auto state=ice::guestContact();
            text(234,y+14,state==ice::Contact::Checking?(LocalLanguage::caption("Contacting...","Contactando...")):
                state==ice::Contact::Verifying?(LocalLanguage::caption("Verifying...","Verificando...")):
                state==ice::Contact::Failed?(LocalLanguage::caption("No response","Sin respuesta")):
                (LocalLanguage::caption("Reverse connection","Conexion inversa")),167,.28f,hot,0,true);
        }
        if(i==1)optionValue(234,y+15,ice::unlimited()?(LocalLanguage::caption("No expiry","Sin limite")):
            (LocalLanguage::caption("1 minute","1 minuto")),167,hot);
    }
    if(!advancedLinks){
        box(-245,86,490,1,.18f,1);
        text(-244,101,ice::bridgeOnly()?(LocalLanguage::caption("BRIDGE ONLY   /   itty.ws","SOLO PUENTE   /   itty.ws")):usage.configured?"P2P   /   TURN   /   itty.ws":
             (LocalLanguage::caption("AUTOMATIC   /   P2P + itty.ws","AUTOMATICA   /   P2P + itty.ws")),488,.26f);
    }
    text(-244,115,!link && (expired || changed) && focus!=4?
        (LocalLanguage::caption("The previous link no longer works. Generate a new one before sharing.","El enlace anterior ya no sirve. Genera otro antes de compartir.")):
        *message?message:focus==4?
        (LocalLanguage::caption("Manual alternative. Not required for the room link.","Alternativa manual. No se necesita para el enlace de sala.")):focus==2?
        (LocalLanguage::caption("The old link stops working. Connected players stay in the room.","El anterior deja de servir. Los jugadores conectados siguen en la sala.")):
        local?(LocalLanguage::caption("Both PCs need a shared network. Internet play requires a public route.","Ambas PC necesitan una red comun. Para Internet hace falta una ruta publica.")):
        (LocalLanguage::caption("Share one room link. Your friend pastes it in Join by Link.","Comparte un solo enlace. Tu amigo lo pega en Unirse por enlace.")),488,.28f);
    box(-245,129,490,1,.2f,1);
    text(-244,154,va("%s   %s",b,LocalLanguage::caption("Back","Volver")),157,.30f);
    text(244,154,va("%s   %s",a,LocalLanguage::caption("Select","Elegir")),157,.30f,false,0,true);
}

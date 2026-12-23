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
        error(es?"No se copio. Pulsa Copiar cuando este listo.":"Not copied. Select Copy when ready.");
    }
    if(link && queuedRoomCopy){
        const DWORD sequence=queuedRoomCopy;
        queuedRoomCopy=0;
        copyHostLink(sequence);
    }
    if(link)linkReady=true;
    const auto left=ice::remaining();
    const float tint[]={NexoLan::zombies?.24f:.12f,NexoLan::zombies?.09f:.19f,NexoLan::zombies?.06f:.25f,.98f};
    if(auto *window=stock(NexoLan::zombies?"menu_mp_popup_window":"menu_mp_popup_window_small"))
        UI_DrawHandlePic(&scrPlaceFull,-267,-180,534,356,2,2,tint,window);
    else box(-267,-180,534,356,.94f);
    text(-245,-144,es?"ENLACE DE SALA":"ROOM LINK",337,.56f,false,6);
    text(245,-145,NexoLan::zombies?"NEXO   /   ZM":"NEXO   /   MP",127,.31f,false,0,true);
    box(-245,-131,490,1,.25f,1);
    const char *route=changed?(es?"El puerto cambio. Renueva el enlace.":"Port changed. Generate a new link."):
        usage.checking?va(es?"Comprobando ruta   %u":"Checking route   %u",usage.checking):
        (usage.direct || usage.turn || usage.web)?
            va("P2P  %u     /     TURN  %u     /     itty.ws  %u",usage.direct,usage.turn,usage.web):
        bridge==ice::BridgeState::Listening?(es?"Puente cifrado disponible":"Encrypted bridge available"):
        bridge==ice::BridgeState::Connecting?(es?"Preparando el puente cifrado...":"Connecting to encrypted bridge..."):
        bridge==ice::BridgeState::Unavailable?(es?"Sin puente. Probando ruta directa.":"Bridge unavailable. Trying direct."):
        port==ice::PortState::Checking?(es?"Buscando rutas directas...":"Checking direct routes..."):
        local?(es?"Solo direcciones privadas. Sin ruta publica.":"Private addresses only. No public route."):
        port==ice::PortState::Temporary?(es?"Puerto UDP temporal confirmado":"Temporary UDP port confirmed"):
        port==ice::PortState::Unconfirmed?(es?"Direccion publica. Entrada sin verificar.":"Public address. Inbound access unverified."):
        (es?"Comparte el enlace en privado.":"Share privately with your group.");
    text(-244,-111,route,335,.30f);
    text(244,-111,changed?(es?"RENOVAR":"RENEW"):failed?(es?"SIN RED":"UNAVAILABLE"):!link?(expired?(es?"VENCIDO":"EXPIRED"):(es?"PREPARANDO":"PREPARING")):
        ice::unlimited()?(es?"SIN LIMITE":"NO EXPIRY"):va("%u:%02u",left/60,left%60),145,.31f,false,0,true);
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
    }else text(-232,-48,link?(es?"Enlace oculto":"Link hidden"):changed?
        (es?"Genera otro enlace para usar la ruta disponible.":"Generate a new link for the available route."):failed?
        (es?"Revisa la red y vuelve a crear la sala.":"Check your network and create the room again."):expired?
        (es?"Genera otro enlace para invitar.":"Generate a new link to invite more players."):
        (es?"Obteniendo direccion de red...":"Getting network address..."),460,.32f);
    if(link && !ice::unlimited())box(-245,-10,490.f*left/60.f,1,.72f,1);
    const char *labels[]={queuedRoomCopy?(es?"PREPARANDO COPIA...":"PREPARING COPY..."):
        (es?"COPIAR ENLACE DE SALA":"COPY ROOM LINK"),es?"VIGENCIA":"LINK LIFETIME",
        es?"GENERAR OTRO ENLACE":"GENERATE NEW LINK",
        hiddenLink?(es?"MOSTRAR ENLACE":"SHOW LINK"):(es?"OCULTAR ENLACE":"HIDE LINK"),
        es?"PEGAR ENLACE DE INVITADO":"PASTE GUEST LINK"};
    for(int i=0;i<linkRows();i++){
        float y=-2.f+i*20;
        const bool hot=i==focus;
        box(-245,y,490,18,hot?1.f:.32f,hot?1.f:0.f);
        text(-235,y+14,labels[i],298,.29f,hot);
        if(i==0){
            const char *activity=incoming==ice::Contact::Checking?(es?"Solicitud recibida":"Request received"):
                incoming==ice::Contact::Verifying?(es?"Verificando acceso":"Verifying entry"):
                guests?va(es?"Invitados en sala  %d":"Guests in lobby  %d",guests):
                !link?"":incoming==ice::Contact::Previous?(es?"Solicitud anterior":"Previous request"):
                local?(es?"Solo red privada":"Private network only"):
                (es?"Esperando solicitud":"Awaiting request");
            text(234,y+14,activity,167,.28f,hot,0,true);
        }
        if(i==4){
            auto state=ice::guestContact();
            text(234,y+14,state==ice::Contact::Checking?(es?"Contactando...":"Contacting..."):
                state==ice::Contact::Verifying?(es?"Verificando...":"Verifying..."):
                state==ice::Contact::Failed?(es?"Sin respuesta":"No response"):
                (es?"Conexion inversa":"Reverse connection"),167,.28f,hot,0,true);
        }
        if(i==1)text(234,y+14,ice::unlimited()?(es?"<   Sin limite   >":"<   No expiry   >"):
            (es?"<   1 minuto   >":"<   1 minute   >"),167,.30f,hot,0,true);
    }
    if(!advancedLinks){
        box(-245,86,490,1,.18f,1);
        text(-244,101,usage.configured?"P2P   /   TURN   /   itty.ws":
             (es?"AUTOMATICA   /   P2P + itty.ws":"AUTOMATIC   /   P2P + itty.ws"),488,.26f);
    }
    text(-244,115,!link && (expired || changed) && focus!=4?
        (es?"El enlace anterior ya no sirve. Genera otro antes de compartir.":"The previous link no longer works. Generate a new one before sharing."):
        *message?message:focus==4?
        (es?"Alternativa manual. No se necesita para el enlace de sala.":"Manual alternative. Not required for the room link."):focus==2?
        (es?"El anterior deja de servir. Los jugadores conectados siguen en la sala.":"The old link stops working. Connected players stay in the room."):
        local?(es?"Ambas PC necesitan una red comun. Para Internet hace falta una ruta publica.":"Both PCs need a shared network. Internet play requires a public route."):
        (es?"Comparte un solo enlace. Tu amigo lo pega en Unirse por enlace.":"Share one room link. Your friend pastes it in Join by Link."),488,.28f);
    box(-245,129,490,1,.2f,1);
    text(-244,154,va("%s   %s",b,es?"Volver":"Back"),157,.30f);
    text(244,154,va("%s   %s",a,es?"Elegir":"Select"),157,.30f,false,0,true);
}

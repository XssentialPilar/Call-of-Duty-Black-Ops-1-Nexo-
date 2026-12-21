static void linkPanel(const char *a,const char *b){
    namespace ice=NexoLan::Ice;
    const bool es=spanish();
    const char *link=ice::roomCode();
    const bool expired=!link && linkReady;
    const bool failed=!link && ice::roomUnavailable();
    if(link)linkReady=true;
    const auto left=ice::remaining();
    const float tint[]={NexoLan::zombies?.24f:.12f,NexoLan::zombies?.09f:.19f,NexoLan::zombies?.06f:.25f,.98f};
    if(auto *window=stock(NexoLan::zombies?"menu_mp_popup_window":"menu_mp_popup_window_small"))
        UI_DrawHandlePic(&scrPlaceFull,-267,-180,534,356,2,2,tint,window);
    else box(-267,-180,534,356,.94f);
    text(-245,-144,es?"ENLACE DE SALA":"ROOM LINK",337,.56f,false,6);
    text(245,-145,NexoLan::zombies?"NEXO   /   ZM":"NEXO   /   MP",127,.31f,false,0,true);
    box(-245,-131,490,1,.25f,1);
    text(-244,-111,es?"Compartilo en privado con tu grupo.":"Share privately with your group.",335,.30f);
    text(244,-111,failed?(es?"SIN RED":"UNAVAILABLE"):!link?(expired?(es?"VENCIDO":"EXPIRED"):(es?"PREPARANDO":"PREPARING")):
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
    }else text(-232,-48,link?(es?"Enlace oculto":"Link hidden"):failed?
        (es?"Revisa la red y volve a crear la sala.":"Check your network and create the room again."):expired?
        (es?"Genera otro enlace para invitar.":"Generate a new link to invite more players."):
        (es?"Obteniendo direccion de red...":"Getting network address..."),460,.32f);
    if(link && !ice::unlimited())box(-245,-10,490.f*left/60.f,1,.72f,1);
    const char *labels[]={es?"COPIAR ENLACE":"COPY LINK",es?"VIGENCIA":"LINK LIFETIME",
        es?"GENERAR OTRO ENLACE":"GENERATE NEW LINK",
        hiddenLink?(es?"MOSTRAR ENLACE":"SHOW LINK"):(es?"OCULTAR ENLACE":"HIDE LINK")};
    for(int i=0;i<4;i++){
        float y=2.f+i*23;
        const bool hot=i==focus;
        box(-245,y,490,21,hot?1.f:.32f,hot?1.f:0.f);
        text(-235,y+16,labels[i],298,.30f,hot);
        if(i==1)text(234,y+16,ice::unlimited()?(es?"<   Sin limite   >":"<   No expiry   >"):
            (es?"<   1 minuto   >":"<   1 minute   >"),167,.30f,hot,0,true);
    }
    text(-244,115,*message?message:focus==2?
        (es?"El anterior deja de servir. Los jugadores conectados siguen en la sala.":"The old link stops working. Connected players stay in the room."):
        (es?"El enlace deja de funcionar al cerrar la sala.":"Closing the lobby disables this link."),488,.28f);
    box(-245,129,490,1,.2f,1);
    text(-244,154,va("%s   %s",b,es?"Volver":"Back"),157,.30f);
    text(244,154,va("%s   %s",a,es?"Elegir":"Select"),157,.30f,false,0,true);
}

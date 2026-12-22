// Host Match uses the native menu, input, fonts and clipping. Only expose
// actions available in this stage. Only locally encoded URLs can be rendered.
namespace Pair {
namespace ice=NexoLan::Ice;
using Phase=ice::Phase;
static bool open=false,hosting=false,stun=false,copied=false,passSent=false;
static bool concealed=false,personal=false,expanded=false,askName=false;
static bool waitingCopy=false;
static bool routerOnly=false,advancedJoin=false,privateOnly=false;
static ice::AddressMode addressMode(){
    return routerOnly?ice::AddressMode::RouterOnly:stun?ice::AddressMode::Internet:ice::AddressMode::Local;
}
static DWORD copySequence=0;
static Notice notice=Notice::None;
static unsigned lastRouteStart=0;
static bool hasCode(){
    if(!open)return false;
    if(ice::waitingForHost())return true;
    const auto s=ice::phase();
    return s==Phase::Pass || s==Phase::Code || s==Phase::Receipt;
}
static void discard(){
    if(open)ice::reset();
    advancedJoin=privateOnly=false;
    open=copied=passSent=expanded=waitingCopy=false;notice=Notice::None;
}
static void start(bool host){
    askName=N4_BackgroundTest() && std::getenv("NEXO_QA_LATE");
    hosting=host;open=true;concealed=copied=passSent=expanded=waitingCopy=false;notice=Notice::None;
    personal=N4_BackgroundTest() && std::getenv("NEXO_QA_ICE") && !std::getenv("NEXO_QA_SHARED");
    advancedJoin=privateOnly=false;
    stun=!N4_BackgroundTest() || std::getenv("NEXO_QA_INTERNET");
    routerOnly=false;
    row=top=0;hover=-1;status="";
}
static int rows(){
    if(!open)return standalone?2:3;
    if(ice::waitingForHost())return 2;
    const auto stage=ice::phase();
    if(stage==Phase::Idle)return !hosting && ice::active()?1:ice::active()?2:expanded?(!hosting && !personal?6:4):2;
    if(stage==Phase::Checking && advancedJoin && !personal && !hosting && ice::sharedGuest())return 2;
    if(stage==Phase::Checking || stage==Phase::Connected)return 1;
    if(stage==Phase::Blocked || stage==Phase::Failed)return hosting && ice::count()?2:1;
    if(stage==Phase::Code || stage==Phase::Pass)return 3;
    return 2;
}
static float actionY(int i){
    if(hasCode())return -109.f+i*23.f;
    if(notice!=Notice::None)return 6.f+i*36.f;
    if(open && (ice::phase()==Phase::Checking || ice::phase()==Phase::Connected))return 34.f+i*36.f;
    return (expanded && !hosting && !personal?-102.f:-76.f)+i*36.f;
}
static float actionHeight(){return hasCode()?21.f:32.f;}
static const char *option(int i){
    if(!open){
        if(i==0)return "NEXO";
        if(i==1)return "OpenBLOPS";
        return tr("JOIN BY LINK","UNIRSE POR ENLACE");
    }
    if(ice::waitingForHost())return i?tr("Cancel","Cancelar"):waitingCopy?
        tr("PREPARING COPY...","PREPARANDO COPIA..."):tr("COPY GUEST LINK","COPIAR ENLACE DE INVITADO");
    const auto s=ice::phase();
    if(s==Phase::Idle){
        if(ice::active())return i?tr("Paste another guest pass","Pegar otro pase de invitado"):
            hosting?tr("Configure match","Configurar partida"):tr("Continue to lobby","Continuar a la sala");
        if(i==1)return expanded?tr("Hide options","Ocultar opciones"):tr("More options","Mas opciones");
        if(i==2)return tr("Connection","Conexion");
        if(i==3)return tr("Invitation","Invitacion");
        if(i==4)return tr("Player name","Nombre de jugador");
        if(i==5)return tr("CREATE GUEST LINK","CREAR ENLACE DE INVITADO");
        if(!personal)return hosting?tr("CREATE LOBBY","CREAR SALA"):
            notice==Notice::None?tr("PASTE LINK","PEGAR ENLACE"):tr("PASTE LINK AGAIN","VOLVER A PEGAR ENLACE");
        return hosting?tr("Paste guest pass","Pegar pase del invitado"):tr("Create my pass","Crear mi pase");
    }
    if(s==Phase::Blocked || s==Phase::Failed)
        return !personal?tr("Try another link","Probar otro enlace"):i?tr("Configure match","Configurar partida"):hosting?tr("New exchange","Nuevo intercambio"):tr("Back","Atras");
    if(s==Phase::Checking && i==1)return tr("CREATE GUEST LINK","CREAR ENLACE DE INVITADO");
    if(s==Phase::Checking || s==Phase::Connected)return tr("Cancel","Cancelar");
    if(s==Phase::Pass || s==Phase::Code){
        if(i==2)return tr("Cancel exchange","Cancelar intercambio");
        if(s==Phase::Pass)return (i==0)!=passSent?tr("Copy my pass","Copiar mi pase"):
            tr("Paste host link","Pegar enlace del anfitrion");
        if((i==0)!=copied)return hosting?tr("Copy private link","Copiar enlace privado"):tr("Copy reply","Copiar respuesta");
        return hosting?tr("Paste guest reply","Pegar respuesta del invitado"):tr("Connect","Conectar");
    }
    if(i)return tr("Cancel exchange","Cancelar intercambio");
    if(s==Phase::Gathering)return tr("Preparing...","Preparando...");
    return ice::attempt()==1?tr("Copy retry request","Copiar pedido de reintento"):tr("Copy cancellation","Copiar cancelacion");
}
static void resetFocus(){row=top=0;hover=-1;}
static void next(){
    advancedJoin=privateOnly=false;
    ice::cancel();concealed=copied=passSent=waitingCopy=false;notice=Notice::None;resetFocus();status="";
}
static void failed(Notice why){
    ice::reset();resetFocus();status="";notice=why;expanded=false;
    concealed=copied=passSent=waitingCopy=false;
    if(N4_BackgroundTest())BO1_Trace(va("Room unavailable notice=%d",int(why)));
}
static void copyCurrent();
static void tick(){
    if(!open)return;
    if(ice::waitingForHost()){
        if(ice::pollGuestLink()){
            waitingCopy=false;
            Party::joiningRoom.start(GetTickCount());
            resetFocus();status="";concealed=false;
        }else if(!ice::waitingForHost())failed(Notice::NoReply);
        else if(waitingCopy && ice::roomCode()){
            waitingCopy=false;
            if(IN_IsForegroundWindow() && copySequence && copySequence==GetClipboardSequenceNumber())copyCurrent();
            else status=tr("Link ready. Select Copy Guest Link.","Enlace listo. Pulsa Copiar enlace de invitado.");
        }
        return;
    }
    const auto s=ice::phase();
    if(!hasCode())concealed=false;
    if(!personal && !hosting && ice::sharedGuest()){
        auto &clock=Party::joiningRoom;
        const unsigned now=GetTickCount();
        if(ice::active()){
            if(ice::count()!=1)failed(Notice::NoReply);
            return;
        }
        const bool expired=!clock.remaining(now);
        if(expired || s==Phase::Failed){
            if(expired && !clock.retry(now)){failed(Notice::NoReply);return;}
            // ICE can exhaust its probes before the final window ends.
            // Only refresh the transport, keeping the same outer deadline.
            if(!expired && now-lastRouteStart<1000u)return;
            lastRouteStart=now;
            if(!ice::retryRoomRoute(clock.remaining(now))){failed(Notice::NoReply);return;}
            if(N4_BackgroundTest())BO1_Trace(va("Shared route attempt=%d remaining_ms=%u",clock.retrying?2:1,clock.remaining(now)));
            return;
        }
    }
    if(s==Phase::Connected){
        if(ice::keep()){
            resetFocus();status="";
        }else if(!personal && !hosting){
            failed(Notice::NoReply);
        }else{next();status=tr("No available slot.","Sin plazas disponibles.");}
    }else if(s==Phase::Failed)
        status=personal?tr("Cannot connect. Check the route and try a new exchange.","Sin conexion. Revisa la ruta y reinicia el intercambio."):
            tr("Unable to open the room.","No se pudo abrir la sala.");
    else if(s==Phase::Blocked)
        status=tr("Pass closed for this lobby.","Pase cerrado para esta sala.");
    if(row>=rows())resetFocus();
}
static bool copyOut(){
    if(ice::copy()){resetFocus();status=tr("Copied. Send privately.","Copiado. Envialo en privado.");return true;}
    status=tr("Unable to copy. Check the clipboard or network.","No se pudo copiar. Revisa el portapapeles y la red.");
    return false;
}
static void copyCurrent(){
    if(ice::waitingForHost()){
        if(!ice::roomCode()){
            waitingCopy=true;copySequence=GetClipboardSequenceNumber();
            status=tr("Wait for the copy confirmation before sending.","Espera la confirmacion de copia antes de enviar.");
            return;
        }
        waitingCopy=false;
        status=ice::copyRoom()?tr("Guest link copied. Send it privately and stay here.","Enlace de invitado copiado. Envialo en privado y espera aqui."):
            tr("Not copied. Select Copy Guest Link again.","No se copio. Pulsa Copiar enlace de invitado otra vez.");
        return;
    }
    const auto s=ice::phase();
    if(!hasCode() || !copyOut())return;
    if(s==Phase::Pass)passSent=true;
    if(s==Phase::Code)copied=true;
}
static void receive(bool first){
    if(!ice::paste(hosting,stun)){
        if(first)status=tr("Paste the guest pass for this game mode.","Pega el pase del invitado para este modo.");
        else if(hosting)status=tr("Check this guest's reply.","Revisa la respuesta del invitado.");
        else status=ice::phase()==Phase::Receipt?tr("Link unreadable.","Enlace ilegible."):
            tr("Paste the private link issued for this pass and game mode.","Pega el enlace de este pase y modo de juego.");
    }else if(!first && hosting && ice::phase()==Phase::Code)
        status=tr("Retry approved. Send the same link again.","Reintento autorizado. Reenvia el mismo enlace.");
    else status="";
    resetFocus();
}
static void pasteShared(const char *fixture=nullptr){
    // Only an explicit paste with advanced options open offers the manual
    // reverse exchange. A normal paste always stays on the one-link path.
    advancedJoin=expanded;
    notice=Notice::None;expanded=false;
    lastRouteStart=GetTickCount();
    Party::joiningRoom.start(lastRouteStart);
    const bool ok=fixture && N4_BackgroundTest()?ice::joinRoom(fixture,stun):ice::pasteRoom(stun);
    privateOnly=ok && !ice::publicRoute() && ice::bridgeState()==ice::BridgeState::Off;
    status=ok?"":ice::linkMessage(spanish());
    resetFocus();
}
static void shortcut(int c){
    if(!open)return;
    const auto s=ice::phase();
    if(c==3){copyCurrent();return;}
    if(ice::waitingForHost())return;
    if(c!=22)return;
    if(!personal && s==Phase::Idle && !ice::active()){
        if(!hosting)pasteShared();
        return;
    }
    if(hosting && s==Phase::Idle){
        copied=passSent=false;receive(true);
    }else if((hosting && s==Phase::Code) || (!hosting && s==Phase::Pass))receive(false);
}
static bool choose(){
    const auto s=ice::phase();
    if(row<0 || row>=rows())return false;
    status="";
    if(ice::waitingForHost()){
        if(row==0)copyCurrent();
        else{ice::reset();next();}
        return false;
    }
    if(s==Phase::Idle){
        if(ice::active()){
            if(row==0)return ice::count()>0;
            if(!hosting)return false;
        }else if(row==1){notice=Notice::None;expanded=!expanded;return false;}
        else if(row==2){
            if(personal){routerOnly=false;stun=!stun;}
            else if(stun){stun=false;routerOnly=true;}
            else if(routerOnly)routerOnly=false;
            else stun=true;
            return false;
        }
        else if(row==3){personal=!personal;return false;}
        else if(row==4){askName=!askName;return false;}
        else if(row==5 && !hosting && !personal){
            if(ice::createGuestLink(addressMode())){
                notice=Notice::None;concealed=copied=expanded=false;resetFocus();
            }else status=tr("Unable to prepare a guest link.","No se pudo crear el enlace de invitado.");
            return false;
        }
        if(!personal){
            if(hosting){
                if(ice::createRoom(addressMode()))return true;
                status=tr("Unable to open the room. Check your network.","No se pudo abrir la sala. Revisa la red.");
            }else shortcut(22);
            return false;
        }
        copied=passSent=false;resetFocus();
        if(hosting)receive(true);
        else if(!ice::begin(false,stun))status=tr("Could not create a pass.","No se pudo crear el pase.");
        return false;
    }
    if(s==Phase::Failed || s==Phase::Blocked){
        if(!personal){next();return false;}
        if(row==1 && hosting && ice::count()){next();return true;}
        next();
        if(!hosting){discard();row=standalone?0:2;}
        return false;
    }
    if(s==Phase::Checking && row==1 && advancedJoin && !hosting && !personal){
        if(ice::reversePending(addressMode())){
            notice=Notice::None;concealed=copied=expanded=false;resetFocus();
        }else if(!ice::sharedGuest())failed(Notice::NoReply);
        return false;
    }
    if(s==Phase::Checking || s==Phase::Connected){next();return false;}
    if(s==Phase::Pass || s==Phase::Code){
        if(row==2){next();return false;}
        if((row==0)!=(s==Phase::Pass?passSent:copied))copyCurrent();
        else if(hosting || s==Phase::Pass)receive(false);
        else if(!ice::connect())status=tr("Could not connect.","No se pudo conectar.");
        else resetFocus();
    }else if(row)next();
    else if(s==Phase::Receipt)copyCurrent();
    return false;
}
static void codePanel(){
    const auto s=ice::phase();
    const bool reverse=ice::waitingForHost();
    const char *code=reverse?ice::roomCode():ice::visibleCode();
    const bool pass=s==Phase::Pass,receipt=s==Phase::Receipt;
    const auto left=reverse?ice::remaining():ice::seconds();
    const char *title=reverse?tr("GUEST LINK","ENLACE DE INVITADO"):pass?tr("1   /   YOUR PASS","1   /   TU PASE"):
        receipt?tr("CORRECTION","CORRECCION"):hosting?tr("2   /   PRIVATE LINK","2   /   ENLACE PRIVADO"):
        tr("3   /   YOUR REPLY","3   /   TU RESPUESTA");
    box(-279,-35,558,141,.55f);
    text(-271,-20,title,288,.293f);
    if(left){
        text(270,-20,va(tr("Expires in   %u:%02u","Caduca en   %u:%02u"),left/60,left%60),230,.30f,false,0,true);
        box(-279,-16,558.f*left/(reverse || ice::attempt()==1?60.f:120.f),1,.67f,1);
    }else text(270,-20,tr("PRIVATE","PRIVADO"),185,.255f,false,0,true,.7f);
    if(!code)text(-270,42,reverse?tr("Preparing guest link...","Preparando enlace de invitado..."):tr("No code available. Check the network and try again.","Sin codigo. Revisa la red y vuelve a intentarlo."),535,.3f);
    else if(concealed)text(-270,42,tr("Code hidden","Codigo oculto"),535,.3f);
    else{
        // 9 lines for the longest current URL. Reserve enough columns for
        // future payloads too, without truncating the last line.
        const size_t n=std::strlen(code);
        const size_t columns=(std::max)(size_t(78),(n+8)/9);
        const int lines=int((n+columns-1)/columns);
        char line[1+(ice::maxCode+8)/9]{};
        for(int j=0;j<lines;++j){
            const size_t offset=j*columns,len=(std::min)(columns,n-offset);
            std::memcpy(line,code+offset,len);line[len]=0;
            text(-270,49.f+(j-(lines-1)*.5f)*12.55f,line,539,.268f);
        }
        SecureZeroMemory(line,sizeof line);
    }
    const char *help=reverse?tr("Stay here. The host pastes this link under Room Link (F1).","Espera aqui. El anfitrion pega este enlace en Enlace de sala (F1)."):
        pass?tr("Send your pass to the host. Then paste their private link.","Envia tu pase al anfitrion y pega el enlace que recibas."):
        receipt?ice::attempt()==1?tr("Send this request. Wait for approval before trying again.","Envia el pedido y espera la autorizacion para reintentar."):
            tr("Send this cancellation. A new lobby is required.","Envia la cancelacion. Se necesita otra sala."):
        hosting?tr("Send the link privately. Paste the reply before time runs out.","Envia el enlace en privado. Pega la respuesta antes de que venza."):
        tr("Send your reply to the host, then select Connect.","Envia tu respuesta al anfitrion y pulsa Conectar.");
    if(reverse && code && ice::roomPort()==ice::PortState::LocalOnly)
        text(-272,120,tr("No public address. This link only lists local routes.","Sin direccion publica. Este enlace solo incluye rutas locales."),545,.27f);
    text(-272,162,help,545,.29f);
}
static const char *value(int i){
    if(!open)return i==0?tr("Room link","Enlace de sala"):i==1?tr("Native settings","Ajustes nativos"):"NEXO";
    if(ice::phase()!=Phase::Idle || ice::active())return "";
    if(i==2)return !personal && routerOnly?tr("Direct + router","Directa + router"):
        stun?(personal?"Internet + STUN":tr("Automatic","Automatica")):tr("Local addresses","Direcciones locales");
    if(i==3)return personal?tr("Individual pass","Pase individual"):tr("Shared link","Enlace compartido");
    if(i==4)return askName?tr("Ask when joining","Preguntar al entrar"):"NEXO";
    return "";
}
static void details(){
    if(open && hasCode()){codePanel();return;}
    const auto s=open?ice::phase():Phase::Idle;
    const char *help="";
    if(!open){
        help=row==1?tr("OpenBLOPS uses its own network and privacy settings.","OpenBLOPS usa su propia red y ajustes de privacidad."):
            row==2?tr("Join a private NEXO lobby.","Entra en una sala privada de NEXO."):
            tr("Create a private room with one link for your group.","Crea una sala privada con un enlace para tu grupo.");
    }else if(notice!=Notice::None){
        const char *heading=notice==Notice::NoReply?tr("NO RESPONSE","SIN RESPUESTA"):
            notice==Notice::CheckPassword?tr("COULD NOT JOIN","NO SE PUDO ENTRAR"):
            notice==Notice::Full?tr("ROOM FULL","SALA LLENA"):
            notice==Notice::JoiningClosed?tr("MATCH IN PROGRESS","PARTIDA EN CURSO"):
            tr("ROOM UNAVAILABLE","SALA NO DISPONIBLE");
        const char *message=notice==Notice::Ended?tr("The host closed the room.","El anfitrion cerro la sala."):
            notice==Notice::JoiningClosed?tr("The host disabled joining in progress.","El anfitrion desactivo el ingreso durante la partida."):
            notice==Notice::Full?tr("All seats are taken.","No quedan plazas libres."):
            notice==Notice::CheckPassword?tr("Check the password and your connection.","Revisa la clave y la conexion."):
            privateOnly?tr("This link only has private addresses. Both PCs need a shared network.","El enlace solo tiene direcciones privadas. Ambas PC necesitan una red comun."):
            tr("The host did not reply. Check that the room link is still valid.","El anfitrion no respondio. Comprueba que el enlace siga vigente.");
        text(-266,-64,heading,531,.47f,false,6);
        text(-266,-34,message,532,.33f);
        help=notice==Notice::NoReply?tr("The host can check the room route and link timer with F1.","El anfitrion puede revisar la ruta y la vigencia del enlace con F1."):
            tr("You can paste a new link or go back.","Puedes pegar otro enlace o volver.");
    }else if(s==Phase::Checking || s==Phase::Connected){
        const auto &clock=Party::joiningRoom;
        const bool retry=!personal && clock.retrying;
        const auto bridge=ice::bridgeState();
        const unsigned left=personal?ice::checkRemainingMs():clock.remaining(GetTickCount());
        const unsigned seconds=(left+999)/1000;
        text(-266,-29,hosting?tr("Waiting for the guest...","Esperando al invitado..."):
            retry?tr("No response. Retrying...","Sin respuesta. Reintentando..."):
            tr("Contacting the host...","Contactando al anfitrion..."),420,.36f);
        text(265,-29,va("%u:%02u",seconds/60,seconds%60),90,.32f,false,0,true);
        box(-266,-10,532,2,.22f,1);
        if(left)box(-266,-10,532.f*left/(personal?45000.f:float(clock.budget())),2,.84f,1);
        if(personal)help=tr("Both players must confirm the exchange.","Ambos deben confirmar el intercambio.");
        else if(advancedJoin && row==1)help=tr("Optional reverse connection. The host will need your link.","Conexion inversa opcional. El anfitrion necesitara tu enlace.");
        else if(bridge==ice::BridgeState::Unavailable)help=tr("Bridge unavailable. Trying a direct connection.","Puente no disponible. Probando ruta directa.");
        else if(bridge!=ice::BridgeState::Off)help=tr("Trying direct and encrypted routes automatically.","Buscando una ruta directa o por puente cifrado.");
        else if(privateOnly)help=tr("Private addresses only. Both PCs need a shared network.","Solo direcciones privadas. Ambas PC necesitan una red comun.");
        else help=retry?tr("Final automatic attempt. No reply link needed.","Ultimo intento automatico. No tienes que enviar otro enlace."):
            tr("Direct connection. No reply link needed.","Conexion directa. No tienes que enviar otro enlace.");
    }else if(s==Phase::Idle){
        if(ice::active())help=hosting?tr("Choose your map and privacy settings.","Elige el mapa y la privacidad."):
            tr("Choose your name to continue.","Elige tu nombre para continuar.");
        else if(row==5)help=(routerOnly || stun)?tr("Let the host connect to you. Requests one temporary UDP port.","El anfitrion se conecta a ti. Solicita un puerto UDP temporal."):
            tr("Let the host reach you using local addresses only.","El anfitrion se conecta a tus direcciones locales.");
        else if(row==4)help=tr("NEXO joins automatically. Choose Ask to enter your own name.","NEXO entra automaticamente. Elige Preguntar para usar otro nombre.");
        else if(row==2)help=routerOnly && !personal?tr("Uses your PC and local router only. No external service.","Solo tu PC y el router local. Sin servicios externos."):
            stun && !personal?tr("Direct first. Cloudflare STUN and an encrypted itty.ws bridge.","Prioriza la ruta directa. STUN de Cloudflare y puente cifrado de itty.ws."):
            stun?tr("Internet uses Cloudflare STUN to find your address.","Internet usa STUN de Cloudflare para detectar tu direccion."):
            tr("Use Direct only when both PCs can reach each other.","Usa Directa si las dos PC pueden comunicarse sin intermediarios.");
        else if(personal)help=hosting?tr("Ask the guest to send a personal pass.","Pide al invitado que te envie un pase individual."):
            tr("Create a pass and send it privately to the host.","Crea un pase y envialo en privado al anfitrion.");
        else if(stun)help=hosting?
            tr("One link for everyone. Direct or encrypted via itty.ws.","Un enlace para todos. Conexion directa o puente cifrado de itty.ws."):
            tr("Paste once. Direct or encrypted via itty.ws.","Pega el enlace una vez. Conexion directa o puente cifrado de itty.ws.");
        else help=hosting?tr("Copy your invitation from Room link in the lobby.","En la sala, abre Enlace para copiar la invitacion."):
            tr("Paste the host's link to join. No reply needed.","Pega el enlace para entrar. No tienes que enviar una respuesta.");
    }
    text(-266,142,*status?status:help,532,.32f);
}
}

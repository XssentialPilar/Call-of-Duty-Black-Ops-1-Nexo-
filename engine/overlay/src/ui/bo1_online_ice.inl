// Host Match uses the native menu, input, fonts and clipping. Only expose
// actions available in this stage. Only locally encoded URLs can be rendered.
namespace Pair {
namespace ice=NexoLan::Ice;
using Phase=ice::Phase;
static bool open=false,hosting=false,stun=false,copied=false,passSent=false;
static bool concealed=false,personal=false,expanded=false;
static Notice notice=Notice::None;
static unsigned lastRouteStart=0;
static bool hasCode(){
    if(!open)return false;
    const auto s=ice::phase();
    return s==Phase::Pass || s==Phase::Code || s==Phase::Receipt;
}
static void discard(){
    if(open)ice::reset();
    open=copied=passSent=expanded=false;notice=Notice::None;
}
static void start(bool host){
    hosting=host;open=true;concealed=copied=passSent=expanded=false;notice=Notice::None;
    personal=N4_BackgroundTest() && std::getenv("NEXO_QA_ICE") && !std::getenv("NEXO_QA_SHARED");
    stun=!N4_BackgroundTest() || std::getenv("NEXO_QA_INTERNET");
    row=top=0;hover=-1;status="";
}
static int rows(){
    if(!open)return standalone?2:3;
    const auto stage=ice::phase();
    if(stage==Phase::Idle)return !hosting && ice::active()?1:ice::active()?2:expanded?4:2;
    if(stage==Phase::Checking || stage==Phase::Connected)return 1;
    if(stage==Phase::Blocked || stage==Phase::Failed)return hosting && ice::count()?2:1;
    if(stage==Phase::Code || stage==Phase::Pass)return 3;
    return 2;
}
static float actionY(int i){
    if(hasCode())return -109.f+i*23.f;
    if(notice!=Notice::None)return 6.f+i*36.f;
    if(open && (ice::phase()==Phase::Checking || ice::phase()==Phase::Connected))return 34.f;
    return -76.f+i*36.f;
}
static float actionHeight(){return hasCode()?21.f:32.f;}
static const char *option(int i){
    if(!open){
        if(i==0)return "NEXO";
        if(i==1)return "OpenBLOPS";
        return tr("JOIN BY LINK","UNIRSE POR ENLACE");
    }
    const auto s=ice::phase();
    if(s==Phase::Idle){
        if(ice::active())return i?tr("Paste another guest pass","Pegar otro pase de invitado"):
            hosting?tr("Configure match","Configurar partida"):tr("Continue to lobby","Continuar a la sala");
        if(i==1)return expanded?tr("Hide options","Ocultar opciones"):tr("More options","Mas opciones");
        if(i==2)return tr("Connection","Conexion");
        if(i==3)return tr("Invitation","Invitacion");
        if(!personal)return hosting?tr("CREATE LOBBY","CREAR SALA"):
            notice==Notice::None?tr("PASTE LINK","PEGAR ENLACE"):tr("PASTE LINK AGAIN","VOLVER A PEGAR ENLACE");
        return hosting?tr("Paste guest pass","Pegar pase del invitado"):tr("Create my pass","Crear mi pase");
    }
    if(s==Phase::Blocked || s==Phase::Failed)
        return !personal?tr("Try another link","Probar otro enlace"):i?tr("Configure match","Configurar partida"):hosting?tr("New exchange","Nuevo intercambio"):tr("Back","Atras");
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
    ice::cancel();concealed=copied=passSent=false;notice=Notice::None;resetFocus();status="";
}
static void failed(Notice why){
    ice::reset();resetFocus();status="";notice=why;expanded=false;
    concealed=copied=passSent=false;
    if(N4_BackgroundTest())BO1_Trace(va("Room unavailable notice=%d",int(why)));
}
static void tick(){
    if(!open)return;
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
    notice=Notice::None;expanded=false;
    lastRouteStart=GetTickCount();
    Party::joiningRoom.start(lastRouteStart);
    const bool ok=fixture && N4_BackgroundTest()?ice::joinRoom(fixture,stun):ice::pasteRoom(stun);
    status=ok?"":tr("Invalid link. Copy the full link for this mode.","Enlace invalido. Copia el enlace completo para este modo.");
    resetFocus();
}
static void shortcut(int c){
    if(!open)return;
    const auto s=ice::phase();
    if(c==3){copyCurrent();return;}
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
    if(s==Phase::Idle){
        if(ice::active()){
            if(row==0)return ice::count()>0;
            if(!hosting)return false;
        }else if(row==1){notice=Notice::None;expanded=!expanded;return false;}
        else if(row==2){stun=!stun;return false;}
        else if(row==3){personal=!personal;return false;}
        if(!personal){
            if(hosting){
                if(ice::createRoom(stun))return true;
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
    const char *code=ice::visibleCode();
    const bool pass=s==Phase::Pass,receipt=s==Phase::Receipt;
    const auto left=ice::seconds();
    const char *title=pass?tr("1   /   YOUR PASS","1   /   TU PASE"):
        receipt?tr("CORRECTION","CORRECCION"):hosting?tr("2   /   PRIVATE LINK","2   /   ENLACE PRIVADO"):
        tr("3   /   YOUR REPLY","3   /   TU RESPUESTA");
    box(-279,-35,558,141,.55f);
    text(-271,-20,title,288,.293f);
    if(left){
        text(270,-20,va(tr("Expires in   %u:%02u","Caduca en   %u:%02u"),left/60,left%60),230,.30f,false,0,true);
        box(-279,-16,558.f*left/(ice::attempt()==1?60.f:120.f),1,.67f,1);
    }else text(270,-20,tr("PRIVATE","PRIVADO"),185,.255f,false,0,true,.7f);
    if(!code)text(-270,42,tr("No code available. Check the network and try again.","Sin codigo. Revisa la red y vuelve a intentarlo."),535,.3f);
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
    const char *help=pass?tr("Send your pass to the host. Then paste their private link.","Envia tu pase al anfitrion y pega el enlace que recibas."):
        receipt?ice::attempt()==1?tr("Send this request. Wait for approval before trying again.","Envia el pedido y espera la autorizacion para reintentar."):
            tr("Send this cancellation. A new lobby is required.","Envia la cancelacion. Se necesita otra sala."):
        hosting?tr("Send the link privately. Paste the reply before time runs out.","Envia el enlace en privado. Pega la respuesta antes de que venza."):
        tr("Send your reply to the host, then select Connect.","Envia tu respuesta al anfitrion y pulsa Conectar.");
    text(-272,162,help,545,.29f);
}
static const char *value(int i){
    if(!open)return i==0?tr("Room link","Enlace de sala"):i==1?tr("Native settings","Ajustes nativos"):"NEXO";
    if(ice::phase()!=Phase::Idle || ice::active())return "";
    if(i==2)return stun?"Internet":tr("Direct","Directa");
    if(i==3)return personal?tr("Individual pass","Pase individual"):tr("Shared link","Enlace compartido");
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
        const char *heading=notice==Notice::CheckPassword?tr("COULD NOT JOIN","NO SE PUDO ENTRAR"):
            notice==Notice::Full?tr("ROOM FULL","SALA LLENA"):
            notice==Notice::JoiningClosed?tr("MATCH IN PROGRESS","PARTIDA EN CURSO"):
            tr("ROOM UNAVAILABLE","SALA NO DISPONIBLE");
        const char *message=notice==Notice::Ended?tr("The host closed the room.","El anfitrion cerro la sala."):
            notice==Notice::JoiningClosed?tr("The host disabled joining in progress.","El anfitrion desactivo el ingreso durante la partida."):
            notice==Notice::Full?tr("All seats are taken.","No quedan plazas libres."):
            notice==Notice::CheckPassword?tr("Check the password and your connection.","Revisa la clave y la conexion."):
            tr("No response from the host. Check that the link is still valid.","El anfitrion no responde. Verifica que el enlace siga vigente.");
        text(-266,-64,heading,531,.47f,false,6);
        text(-266,-34,message,532,.33f);
        help=tr("You can paste a new link or go back.","Podes pegar un enlace nuevo o volver.");
    }else if(s==Phase::Checking || s==Phase::Connected){
        const auto &clock=Party::joiningRoom;
        const bool retry=!personal && clock.retrying;
        const unsigned left=personal?ice::checkRemainingMs():clock.remaining(GetTickCount());
        const unsigned seconds=(left+999)/1000;
        text(-266,-29,hosting?tr("Waiting for the guest...","Esperando al invitado..."):
            retry?tr("No response. Retrying...","Sin respuesta. Reintentando..."):
            tr("Contacting the host...","Contactando al anfitrion..."),420,.36f);
        text(265,-29,va("%u:%02u",seconds/60,seconds%60),90,.32f,false,0,true);
        box(-266,-10,532,2,.22f,1);
        if(left)box(-266,-10,532.f*left/(personal?45000.f:float(clock.budget())),2,.84f,1);
        if(personal)help=tr("Both players must confirm the exchange.","Ambos deben confirmar el intercambio.");
        else help=retry?tr("Final attempt. Cancel at any time.","Ultimo intento. Podes cancelar cuando quieras."):
            tr("One automatic retry if the host does not respond.","Si el anfitrion no responde, se reintentara una vez.");
    }else if(s==Phase::Idle){
        if(ice::active())help=hosting?tr("Choose your map and privacy settings.","Elegi el mapa y la privacidad."):
            tr("Choose your name to continue.","Elegi tu nombre para continuar.");
        else if(row==2)help=stun?tr("Internet uses Cloudflare STUN to find your address.","Internet usa STUN de Cloudflare para detectar tu direccion."):
            tr("Use Direct only when both PCs can reach each other.","Usa Directa si las dos PC pueden comunicarse sin intermediarios.");
        else if(personal)help=hosting?tr("Ask the guest to send a personal pass.","Pedi al invitado que te envie un pase individual."):
            tr("Create a pass and send it privately to the host.","Crea un pase y envialo en privado al anfitrion.");
        else help=hosting?tr("Copy your invitation from Room link in the lobby.","En la sala, abri Enlace para copiar la invitacion."):
            tr("Copy the link from the host and choose Paste link.","Copia el enlace del anfitrion y elegi Pegar enlace.");
    }
    text(-266,142,*status?status:help,532,.32f);
}
}

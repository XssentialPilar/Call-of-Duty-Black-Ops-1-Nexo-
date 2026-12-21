// Host Match uses the native menu, input, fonts and clipping. Only expose
// actions available in this stage. Clipboard data never enters renderer text.
namespace Pair {
namespace ice=NexoLan::Ice;
using Phase=ice::Phase;
static bool open=false,hosting=false,stun=false,copied=false,passSent=false;
static void discard(){
    if(open)ice::reset();
    open=copied=passSent=false;
}
static void start(bool host){
    hosting=host;open=true;stun=copied=passSent=false;
    row=top=0;hover=-1;status="";
}
static int rows(){
    if(!open)return 4;
    const auto stage=ice::phase();
    if(stage==Phase::Idle)return !hosting && ice::active()?1:2;
    if(stage==Phase::Checking)return 1;
    if(stage==Phase::Blocked || stage==Phase::Failed)return hosting && ice::count()?2:1;
    if(stage==Phase::Code && copied)return 3;
    return 2;
}
static const char *option(int i){
    if(!open){
        if(i==0)return tr("NEXO    /    HOST P2P MATCH","NEXO    /    CREAR PARTIDA P2P");
        if(i==1)return tr("OPENBLOPS    /    HOST MATCH","OPENBLOPS    /    CREAR PARTIDA");
        if(i==2)return tr("NEXO    /    JOIN BY LINK","NEXO    /    UNIRSE POR ENLACE");
        return tr("NEXO    /    SECURE LAN","NEXO    /    LAN CIFRADA");
    }
    const auto s=ice::phase();
    if(s==Phase::Idle){
        if(ice::active())return i?tr("Invite another PC","Invitar a otra PC"):
            hosting?tr("Configure match","Configurar partida"):tr("Continue to lobby","Continuar a la sala");
        if(i)return stun?tr("Network    /    Internet (STUN)","Red    /    Internet (STUN)"):
            tr("Network    /    Direct","Red    /    Directa");
        return hosting?tr("Paste guest pass","Pegar pase del invitado"):tr("Create my pass","Crear mi pase");
    }
    if(s==Phase::Blocked || s==Phase::Failed)
        return i?tr("Configure match","Configurar partida"):hosting?tr("Invite another PC","Invitar a otra PC"):tr("Back","Atras");
    if(s==Phase::Checking || s==Phase::Connected)return tr("Connecting...","Conectando...");
    if(s==Phase::Code && copied && i==1)return hosting?tr("Copy same link","Volver a copiar el enlace"):tr("Copy reply again","Volver a copiar respuesta");
    if(i)return tr("Cancel exchange","Cancelar intercambio");
    if(s==Phase::Gathering)return tr("Preparing...","Preparando...");
    if(s==Phase::Receipt)return ice::attempt()==1?tr("Copy retry request","Copiar pedido de reintento"):tr("Copy cancellation","Copiar cancelacion");
    if(s==Phase::Pass)return passSent?tr("Paste invitation link","Pegar enlace de invitacion"):tr("Copy my pass","Copiar mi pase");
    if(hosting)return copied?tr("Paste guest reply","Pegar respuesta del invitado"):tr("Copy private link","Copiar enlace privado");
    return copied?tr("Connect","Conectar"):tr("Copy reply","Copiar respuesta");
}
static void resetFocus(){row=top=0;hover=-1;}
static void next(){
    ice::cancel();copied=passSent=false;resetFocus();status="";
}
static void tick(){
    if(!open)return;
    const auto s=ice::phase();
    if(s==Phase::Connected){
        if(ice::keep()){
            resetFocus();status=tr("Direct route ready.","Ruta directa lista.");
        }else{next();status=tr("No available slot.","Sin plazas disponibles.");}
    }else if(s==Phase::Failed)
        status=tr("Cannot connect. Check the route and try a new exchange.","Sin conexion. Revisa la ruta y reinicia el intercambio.");
    else if(s==Phase::Blocked)
        status=tr("Pass closed for this lobby.","Pase cerrado para esta sala.");
    if(row>=rows())resetFocus();
}
static bool copyOut(){
    if(ice::copy()){resetFocus();status=tr("Copied. Send privately.","Copiado. Envialo en privado.");return true;}
    status=tr("Unable to copy. Check the clipboard or network.","No se pudo copiar. Revisa el portapapeles y la red.");
    return false;
}
static bool choose(){
    const auto s=ice::phase();
    if(row<0 || row>=rows())return false;
    status="";
    if(s==Phase::Idle){
        if(ice::active()){
            if(row==0)return ice::count()>0;
            if(!hosting)return false;
        }else if(row==1){stun=!stun;resetFocus();return false;}
        copied=passSent=false;resetFocus();
        if(hosting){
            if(!ice::paste(true,stun))status=tr("Check the pass, game mode and available slots.","Revisa el pase, el modo y las plazas disponibles.");
        }else if(!ice::begin(false,stun))status=tr("Could not create a pass.","No se pudo crear el pase.");
        return false;
    }
    if(s==Phase::Failed || s==Phase::Blocked){
        if(row==1 && hosting && ice::count()){next();return true;}
        next();
        if(!hosting){discard();row=2;}
        return false;
    }
    if(s==Phase::Checking || s==Phase::Connected)return false;
    if(s==Phase::Code && copied && row==1){copyOut();return false;}
    if(row){next();return false;}
    if(s==Phase::Pass){
        if(!passSent)passSent=copyOut();
        else if(!ice::paste(false,stun))
            status=ice::phase()==Phase::Receipt?tr("Link unreadable.","Enlace ilegible."):tr("Paste a link for this mode.","Pega un enlace para este modo.");
    }else if(s==Phase::Receipt){
        copyOut();
    }else if(s==Phase::Code){
        if(!copied)copied=copyOut();
        else if(hosting){
            if(!ice::paste(true,stun))status=tr("Check this guest's reply.","Revisa la respuesta del invitado.");
            else if(ice::phase()==Phase::Code)
                status=tr("Retry approved. Ask them to paste the same link.","Reintento autorizado. Debe pegar el mismo enlace.");
        }else if(!ice::connect())status=tr("Could not connect.","No se pudo conectar.");
    }
    return false;
}
static void details(){
    const char *a="",*b="",*c="";
    if(!open){
        if(row==1){
            a=tr("Open the native OpenBLOPS match settings.","Abre los ajustes de partida de OpenBLOPS.");
            b=tr("Public listings require a configured directory.","Para publicar hace falta configurar un directorio.");
            c=tr("OpenBLOPS uses its own transport without Nexo DTLS.","OpenBLOPS usa su propio protocolo sin DTLS de Nexo.");
        }else if(row==3){
            a=tr("Create a local lobby with an optional password.","Crea una sala local con clave opcional.");
            b=tr("Join from Nexo LAN by list or local address.","Unite desde LAN Nexo por lista o direccion local.");
            c="NEXO   /   LAN   /   DTLS 1.2   /   AES-128-GCM";
        }else{
            a=row==0?tr("Ask each friend for their pass. Send each one a private link.","Pedi el pase de cada amigo y enviale su enlace privado."):
                tr("Send your pass to the host to get a personal link.","Envia tu pase al anfitrion para recibir un enlace personal.");
            b=tr("Choose Internet on both PCs when playing across routers.","Entre redes, elegi Internet en ambas PC.");
            c="NEXO   /   P2P   /   DTLS 1.2   /   AES-128-GCM";
        }
    }else{
        const auto s=ice::phase();
        const auto left=ice::seconds();
        if(left){
            a=va(tr("Time left    %u:%02u    /    Attempt %u of 2","Tiempo restante    %u:%02u    /    Intento %u de 2"),left/60,left%60,ice::attempt());
            box(-272,-12,531,3,.25f,1);
            box(-272,-12,531.f*left/(ice::attempt()==1?60.f:120.f),3,.85f,1);
        }else if(s==Phase::Idle && ice::active())a=va(tr("Connected PCs    %d","PC conectadas    %d"),ice::count());
        else a=hosting?tr("Host   /   Private match","Anfitrion   /   Partida privada"):tr("Guest   /   Private match","Invitado   /   Partida privada");
        if(s==Phase::Blocked)b=tr("Only a new host lobby can accept this pass again.","Este pase requiere que el anfitrion cree otra sala.");
        else if(s==Phase::Checking)b=tr("Both players must confirm the exchange.","Ambos deben confirmar el intercambio.");
        else if(s==Phase::Receipt)b=ice::attempt()==1?
            tr("Send this request now. Wait for the host to grant 2 minutes.","Envia el pedido ahora. Espera que el anfitrion habilite 2 minutos."):
            tr("Second error. Send the cancellation to close this link.","Segundo error. Envia la cancelacion para cerrar el enlace.");
        else if(s==Phase::Idle && ice::active())b=hosting?tr("Choose a map and set an optional password in Privacy.","Elegi mapa y una clave opcional en Privacidad."):
            tr("The host must start the match before you can join.","El anfitrion debe iniciar la partida para que puedas entrar.");
        else if(s==Phase::Idle)b=hosting?tr("Ask the guest to copy and send you their pass.","Pedi al invitado que copie y te envie su pase."):
            tr("Your pass uses a private key held by Windows on this PC.","Tu pase usa una clave privada que Windows guarda en esta PC.");
        else if(s==Phase::Pass)b=passSent?tr("Send your pass. Paste the link the host sends back.","Envia tu pase. Pega el enlace que te devuelva el anfitrion."):
            tr("Share this pass only with your host.","Envia este pase solo al anfitrion.");
        else if(s==Phase::Code && hosting)b=copied?
            tr("Paste their reply or retry request before the timer ends.","Pega la respuesta o el pedido de reintento antes de que venza."):
            tr("Copy to start the one-minute timer. Send the link privately.","Al copiar empieza el minuto. Envia el enlace en privado.");
        else if(s==Phase::Code)b=copied?tr("Send your reply, then connect.","Envia la respuesta y pulsa Conectar."):
            tr("Copy the encrypted reply and send it to the host now.","Copia la respuesta cifrada y enviala ahora al anfitrion.");
        if(s==Phase::Idle && !ice::active())c=stun?
            tr("Cloudflare STUN sees your IP. No relay.","STUN de Cloudflare recibe tu IP. Sin retransmisor."):
            tr("Direct uses no external service.","La conexion directa no usa servicios externos.");
        else if(s==Phase::Code && copied && hosting)c=tr("Cancelling closes this pass for the lobby.","Cancelar cierra el pase para esta sala.");
        else if(s!=Phase::Blocked)c=tr("Keep the exchange private. Use a trusted chat.","Usa un chat privado de confianza.");
    }
    text(-272,17,a,531,.35f);text(-272,49,b,532,.30f);text(-272,79,c,532,.28f,false,0,false,.80f);
}
}

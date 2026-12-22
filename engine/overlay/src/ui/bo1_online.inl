// Draw on the stock 480-line surface. The parent menu retains its own stack,
// animation, scene and cursor. No network callback touches a game object.
namespace Online {
using Party::text;
using Party::Cue;
using Party::sound;
using Party::spanish;
static NexoOnline::Results data;
static int tab=-1,row=0,top=0,hover=-1;
static menuDef_t *parent=nullptr;
static constexpr int pageSize=10;
static std::string profile;
static const char *status="";
static unsigned lastFetch=0;
static bool entry=false,standalone=false;
static bool active(){return entry || tab>=0;}
static const char *tr(const char *en,const char *es){return spanish()?es:en;}
static const char *title(int i){
    const char *en[]={"SERVERS","HOST MATCH","FRIENDS","RECENT PLAYERS","GAME INVITES"};
    const char *es[]={"SERVIDORES","CREAR PARTIDA","AMIGOS","RECIENTES","INVITACIONES"};
    return (spanish()?es:en)[i];
}
struct Recent {char alias[32];char map[48];unsigned stamp;};
static std::vector<Recent> recent;
static void samplePlayers(){
    static DWORD sampled=0;
    if(!NexoLan::Ice::active() || !NexoLan::gameTransportOwned() || !clients || !clientConnections ||
       CL_GetLocalClientConnectionState(0)!=CA_ACTIVE || !clients[0].snap.valid ||
       !NexoLan::alias(0) || Com_IsMenuLevel(nullptr))return;
    const auto now=GetTickCount();
    if(now-sampled<500)return;
    sampled=now;
    const auto *world=CG_GetLocalClientGlobals(0);
    if(!world)return;
    for(int i=0;i<NexoLan::seats;++i){
        const auto &ci=world->bgs.clientinfo[i];
        if(!ci.infoValid || !ci.name[0] || i==clientConnections[0].clientNum)continue;
        bool local=false;
        for(int s=1;s<N4_Count() && s<4;++s)
            if(CL_IsSplitGuest(s) && i==clientConnections[s].clientNum)local=true;
        if(local)continue;
        Recent entry{};
        size_t count=0;
        for(size_t j=0;j<sizeof ci.name && ci.name[j] && count+1<sizeof entry.alias;j++){
            const unsigned char ch=ci.name[j];
            if(ch=='^' && j+1<sizeof ci.name && ci.name[j+1]>='0' && ci.name[j+1]<='9'){++j;continue;}
            if(NexoLan::nameChar(ch))entry.alias[count++]=char(ch);
        }
        if(!count)continue;
        entry.stamp=now;
        I_strncpyz(entry.map,Dvar_GetString("mapname"),sizeof entry.map);
        auto old=std::find_if(recent.begin(),recent.end(),[&](auto &x){return Named(x.alias,entry.alias) && Named(x.map,entry.map);});
        if(old!=recent.end()){old->stamp=now;continue;}
        if(recent.size()==64)recent.pop_back();
        recent.insert(recent.begin(),entry);
    }
}
static void fetch(){
    if(NexoOnline::pending())return;
    const auto now=GetTickCount();
    if(lastFetch && now-lastFetch<5000 && data.profile==profile){
        status=tr("Please wait a few seconds before refreshing.","Espera unos segundos antes de actualizar.");return;
    }
    lastFetch=now;
    if(!NexoOnline::refresh(profile.c_str()))status=tr("Directory unavailable.","Directorio no disponible.");
    else status="";
}
static void selectTab(int requested){
    tab=(requested+5)%5;top=row=0;hover=-1;status="";
    if((tab==0 || tab==2) && (!data.valid || GetTickCount()-data.stamp>=30000))fetch();
}
static bool open(int t){
    if(entry)return true;
    if(NexoLan::gameTransportOwned() || Party::showing() || room.active)return false;
    auto *dc=&UI_GetInfo(0)->uiDC;
    parent=Menu_GetFocused(dc);
    if(!parent)return false;
    selectTab(t);sound(Cue::Click);
    if(N4_BackgroundTest())BO1_Trace(va("T5 open %d parent=%s",t,parent->window.name));
    return true;
}
#include "bo1_online_ice.inl"
static void close(){
    Pair::discard();
    entry=false;standalone=false;tab=-1;parent=nullptr;hover=-1;status="";
}
#include "bo1_online_access.inl"
static void resumeLink(bool host,Notice why){
    if(!open(1))return;
    standalone=true;
    Access::index=host?0:1;
    Pair::start(host);
    if(why!=Notice::None)Pair::failed(why);
}
static void activate(bool copy);
static void frame(){
    Pair::tick();
    returnToLobby();
    samplePlayers();
    if(NexoOnline::pending() && NexoOnline::poll(data)){
        if(data.profile!=profile){data={};lastFetch=0;if(tab==0 || tab==2)fetch();return;}
        if(tab==0 || tab==2){top=row=0;hover=-1;status="";}
        if(N4_BackgroundTest())BO1_Trace(va("T5 directory valid=%d rows=%d",int(data.valid),int(data.servers.size())));
    }
    if(!active())return;
    auto *dc=&UI_GetInfo(0)->uiDC;
    if(!parent || !Menus_MenuIsInStack(dc,parent) || Menu_GetFocused(dc)!=parent ||
       NexoLan::gameTransportOwned()){close();return;}
    // A route alone is insufficient. Authenticate and fetch the roster
    // before displaying any connected state.
    if(Pair::open && !Pair::hosting && !Pair::personal &&
       NexoLan::Ice::sharedGuest() && NexoLan::Ice::active())activate(false);
}
static int count(){
    switch(tab){
        case 0:return int(data.servers.size());
        case 1:return Pair::rows();
        case 2:return int(data.friends.size());
        case 3:return int(recent.size());
        case 4:return 1;
        default:return 0;
    }
}
static void move(int n){
    if(!count())return;
    row=std::clamp(n,0,count()-1);
    top=std::clamp(top,(std::max)(0,row-pageSize+1),row);
}
static void setProfile(const char *input){
    if(!input)return;
    std::string next(input);
    for(char &c:next){
        if(c>='A' && c<='Z')c+=32;
        if(c==' ')c='-';
    }
    if(next.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyz_-")!=std::string::npos){
        status=tr("Enter the public profile slug.","Escribe el identificador de perfil.");return;
    }
    if(NexoOnline::pending()){status=tr("Wait for refresh.","Espera a que termine la consulta.");return;}
    profile=next;nexoGuest=false;data.friends.clear();data.friendsValid=false;
    lastFetch=0;fetch();
}
static void activate(bool copy){
    if(copy && tab==0 && row<count()){
        if(!data.valid || GetTickCount()-data.stamp>60000){fetch();return;}
        status=NexoOnline::copyName(data.servers[row].name.c_str())?
            tr("Server name copied. Find it in the T5 browser.","Nombre copiado. Buscalo en la lista de T5."):
            tr("Clipboard unavailable.","Portapapeles no disponible.");return;
    }
    if(tab==2 && copy){
        if(!Party::openInput(false,setProfile,profile.c_str()))status=tr("Keyboard unavailable.","Teclado no disponible.");
        return;
    }
    if(tab==3)return;
    if(tab==1){
        auto *dc=&UI_GetInfo(0)->uiDC;
        if(!parent || Menu_GetFocused(dc)!=parent || room.active || NexoLan::gameTransportOwned()){close();return;}
        const char *home=NexoLan::zombies?"main_online":"main_text";
        const char *flyout=NexoLan::zombies?"menu_xboxlive":"live_flyout";
        if(!Pair::open && (row==0 || row==2)){Pair::start(row==0);return;}
        if(Pair::open){
            const bool guest=!Pair::hosting;
            const bool autoName=!Pair::askName;
            if(!Pair::choose())return;
            if(Named(parent->window.name,flyout))Menus_CloseByName(0,dc,flyout);
            auto *focus=Menu_GetFocused(dc);
            if(!focus || !Named(focus->window.name,home))Menus_OpenByName(0,dc,home);
            focus=Menu_GetFocused(dc);
            if(!focus || !Named(focus->window.name,home)){close();return;}
            Pair::open=false;
            close();nexoGuest=true;
            Party::enter(guest?Party::Page::Find:Party::Page::Home);
            if(guest)Party::selected=NexoLan::Ice::host;
            Party::prompt(guest?Party::Action::Manual:Party::Action::Create);
            if(guest && NexoLan::Ice::sharedGuest()){
                if(N4_BackgroundTest())BO1_Trace(va("Shared route ready ms=%u",Party::joiningRoom.elapsed(GetTickCount())));
                if(!NexoLan::secureBegin(Party::selected))Party::leaveLink(Notice::NoReply);
                else if(autoName)Party::confirm();
            }
            return;
        }
        // Use the stock host action, including the game's native defaults.
        // No launcher, directory fetch or private profile is needed to configure it.
        auto *menu=Menus_FindByName(dc,flyout);
        // The entry shortcut can precede the first opening of the stock flyout.
        if(menu && standalone)Directory_MenuOpening(0,dc,menu);
        if(menu)for(int i=0;i<menu->itemCount;++i){
            auto *it=menu->items[i];
            if(!it || !(NexoLan::zombies?Named(it->window.name,"directory_zombie_host"):HasAction(it,"quickmatch")))continue;
            if(Directory_HandleMenuEvent(0,dc,it,"action")){close();return;}
        }
        status=tr("OpenBLOPS hosting is unavailable.","No se pudo abrir la sala de OpenBLOPS.");
        return;
    }
    status=NexoOnline::launch()?tr("Use the Plutonium client to continue.","Continua en el cliente de Plutonium."):
        tr("Install or update the Plutonium launcher first.","Instala o actualiza el lanzador de Plutonium.");
}
static constexpr float xs[]={-280,-191,-83,1,136,280};
static int hit(int x,int y){
    const float s=float(ScrPlace_HiResGetScale());
    const auto place=NexoFit::canvas(scrPlaceFull);
    const float px=float(ScrPlace_ApplyXinverse(&place,x/s,2));
    const float py=float(ScrPlace_ApplyYinverse(&place,y/s,2));
    if(entry)return Access::target(px,py);
    if(px< -285 || px>285)return -1;
    if(!Pair::open && !standalone && py>=-166 && py<-142)for(int i=0;i<5;++i)if(px>=xs[i] && px<xs[i+1])return 100+i;
    if(tab==1){
        for(int i=0;i<count();++i)
            if(py>=Pair::actionY(i) && py<Pair::actionY(i)+Pair::actionHeight())return i;
    }else if(py>=-103 && py<107){
        const int pick=top+int((py+103)/21);
        if(pick<count())return pick;
    }
    if(py>=186 && py<218){
        if(px< -201)return 110;
        if(px>=-165 && px< -67 && (tab==0 || tab==2))return 111;
        if(px>=-45 && px<97 && (tab==0 || tab==2 || Pair::hasCode()))return 112;
        if(px>=105 && tab!=3)return 113;
    }
    return -1;
}
static bool mouseMove(int x,int y){
    if(!active())return false;
    int i=hit(x,y);
    if(hover!=i && i!=-1)sound(Cue::Move);
    hover=i;
    if(i>=0 && i<100){
        if(entry){if(Access::index!=i)status="";Access::index=i;}
        else move(i);
    }
    return true;
}
static bool key(int k,int down){
    if(!active())return false;
    if(!down)return true;
    if(k&0x400){
        if(down==1 && Pair::open)Pair::shortcut(k&~0x400);
        return true;
    }
    if(IsGamepadKey(k))UI_GetInfo(0)->uiDC.isCursorVisible=0;
    int target=-1;
    if(k==K_MOUSE1){
        int x=0,y=0;
        if(!BO1_PointerAtClick(x,y)){
            auto &c=UI_GetInfo(0)->uiDC.cursor;
            x=int(c.x*scrPlaceFull.scaleVirtualToFull[0]*ScrPlace_HiResGetScale());
            y=int(c.y*scrPlaceFull.scaleVirtualToFull[1]*ScrPlace_HiResGetScale());
        }
        target=hit(x,y);
        if(target<0)return true;
        if(!entry && target<100){move(target);if(tab!=1 && tab!=4)return true;}
    }
    if(entry){Access::key(k,down,target);return true;}
    if(k==K_ESCAPE || k==K_BUTTON_B || k==K_MOUSE2 || target==110){
        if(down==1){
            if(Pair::open && NexoLan::Ice::phase()==NexoLan::Ice::Phase::Checking)Pair::next();
            else if(standalone && (!Pair::open || !Pair::hosting)){
                Pair::discard();standalone=false;entry=true;tab=-1;hover=-1;status="";
                // A level transition can rebuild the menu and invalidate its action.
                bool valid=false;
                if(parent)for(int i=0;i<parent->itemCount;++i)if(parent->items[i]==Access::origin)valid=true;
                if(!valid)close();
            }
            else if(Pair::open){row=Pair::hosting?0:2;Pair::discard();status="";hover=-1;}
            else close();
            sound(Cue::Back);
        }return true;
    }
    const bool left=k==K_LEFTARROW || k==K_DPAD_LEFT || k==K_BUTTON_LSHLDR || k==K_APAD_LEFT;
    const bool right=k==K_RIGHTARROW || k==K_DPAD_RIGHT || k==K_BUTTON_RSHLDR || k==K_TAB || k==K_APAD_RIGHT;
    if(!Pair::open && !standalone && (left || right || (target>=100 && target<105))){
        selectTab(target>=100?target-100:tab+(right?1:-1));sound(Cue::Move);return true;
    }
    int old=row;
    if(k==K_UPARROW || k==K_MWHEELUP || k==K_DPAD_UP || k==K_APAD_UP)move(row-1);
    if(k==K_DOWNARROW || k==K_MWHEELDOWN || k==K_DPAD_DOWN || k==K_APAD_DOWN)move(row+1);
    if(k==K_PGUP)move(row-pageSize);
    if(k==K_PGDN)move(row+pageSize);
    if(k==K_HOME)move(0);
    if(k==K_END)move(count()-1);
    if(old!=row){hover=-1;sound(Cue::Move);}
    if(down!=1)return true;
    if(Pair::hasCode() && (k==K_F2 || k==K_BUTTON_Y || target==112)){
        Pair::concealed=!Pair::concealed;sound(Cue::Click);return true;
    }
    if((k==K_F5 || k==K_BUTTON_X || target==111) && (tab==0 || tab==2)){fetch();sound(Cue::Click);}
    else if((k==K_F2 || k==K_BUTTON_Y || target==112) && (tab==0 || tab==2)){sound(Cue::Click);activate(true);}
    else if(k==K_BUTTON_A || k==K_ENTER || k==K_KP_ENTER || target==113 || (target>=0 && target<100)){
        sound(Cue::Click);activate(false);
    }
    return true;
}
static Material *panelArt(){
    auto *dc=&UI_GetInfo(0)->uiDC;
    for(auto name:{"menu_leaderboard","menu_leaderboards","menu_friends","menu_players"}){
        auto *m=Menus_FindByName(dc,name);
        if(!m)continue;
        for(int i=0;i<m->itemCount;i++){
            auto &w=m->items[i]->window;
            auto &r=w.rectClient;
            if(!w.background || r.w<300 || r.h<195)continue;
            auto *key=Material_GetName(w.background);
            if(!key || Named(key,"white") || Named(key,"black") ||
               Named(key,"menu_background_coop_blurred"))continue;
            return w.background;
        }
    }
    return Party::stock(NexoLan::zombies?"menu_zombie_lobby_frame_outer_ingame":"menu_sp_lobby_frame_outer_ingame");
}
static void draw(){
    auto &dc=UI_GetInfo(0)->uiDC;
    dc.blurRadiusOut=(std::max)(dc.blurRadiusOut,6.f);
    const float half=scrPlaceFull.realViewportSize[0]*scrPlaceFull.scaleRealToVirtual[0]*.5f;
    box(-half,-240,half*2.f,480,.76f);
    PanelCanvas fitted;
    const float white[]={1,1,1,1},red[]={.19f,.034f,.035f,.95f},blue[]={.04f,.122f,.197f,.94f};
    if(auto *art=panelArt())UI_DrawHandlePic(&scrPlaceFull,-330,-224,660,428,2,2,white,art);
    else UI_FillRect(&scrPlaceFull,-296,-200,592,382,2,2,NexoLan::zombies?red:blue);
    // Leave the native frame's alpha and rounded top corners untouched.
    // The stock texture already contains its own separator.
    if(entry){Access::draw();return;}
    const char *heading=Pair::open?(Pair::hosting?tr("CREATE ROOM","CREAR SALA"):
        tr("JOIN BY LINK","UNIRSE POR ENLACE")):title(tab);
    text(-277,-174,heading,342,.56f,false,6);
    text(276,-175,tab==1?(NexoLan::zombies?"ZOMBIES":"MULTIPLAYER"):NexoLan::zombies?"PLUTONIUM   /   T5 ZM":"PLUTONIUM   /   T5 MP",198,.28f,false,0,true,.80f);
    if(Pair::open)text(-272,-149,Pair::personal?tr("NEXO   /   INDIVIDUAL PASS","NEXO   /   PASE INDIVIDUAL"):
        tr("NEXO   /   PRIVATE MATCH","NEXO   /   PARTIDA PRIVADA"),532,.28f);
    else if(standalone)text(-272,-149,tr("SELECT A HOST","ELIGE EL TIPO DE SALA"),532,.28f);
    else for(int i=0;i<5;++i){
        float x=xs[i],w=xs[i+1]-x;
        box(x,-165,w-2,22,tab==i?.64f:.3f,hover==100+i && tab!=i?.64f:0.f);
        if(tab==i)write(x+6,-149,title(i),.292f,false,true);
        else text(x+6,-149,title(i),w-12,.292f,false,0,false,.84f);
    }
    box(-279,111,558,1,.18f,1);
    const int total=count();
    if(tab==0 || tab==2 || tab==3){
        text(-272,-113,tab==0?tr("SERVER NAME","SERVIDOR"):tr("NAME","NOMBRE"),204,.28f,false,0,false,.8f);
        text(-28,-113,tab==2?tr("PUBLIC ACTIVITY","ACTIVIDAD PUBLICA"):tr("MAP","MAPA"),159,.28f,false,0,false,.8f);
        if(tab==0){
            text(103,-113,tr("MODE","MODO"),70,.28f,false,0,false,.8f);
            text(268,-113,tr("PLAYERS","JUGADORES"),83,.28f,false,0,true,.8f);
        }else if(tab==3)text(268,-113,tr("LAST SEEN","ULTIMA VEZ"),130,.28f,false,0,true,.8f);
    }
    if(!total){
        const char *msg=NexoOnline::pending()?tr("Refreshing...","Actualizando..."):
            tab==3?tr("No recent Nexo players in this session.","Sin jugadores recientes en esta sesion de Nexo."):
            tab==2?(profile.empty()?tr("Choose Profile to check public mutual follows.","Elige Perfil para consultar seguimientos mutuos publicos."):
            data.friendsValid?tr("No public mutual follows.","Sin seguimientos mutuos publicos."):
            tr("Profile unavailable or private. Check Friends in T5.","Perfil no disponible o privado. Consulta Amigos en T5.")):
            data.valid?tr("No servers found.","No hay servidores."):tr("Directory unavailable. Try refreshing.","Directorio no disponible. Vuelve a actualizar.");
        text(-255,8,msg,510,.36f);
    }
    for(int k=top;k<total && k<top+pageSize;++k){
        const bool hot=k==row;
        if(tab==1){
            const float y=Pair::actionY(k),h=Pair::actionHeight();
            const char *value=Pair::value(k);
            box(-279,y,558,h,hot?.97f:.36f,hot?1.f:0.f);
            text(-266,y+h*.5f+5,Pair::option(k),*value?320.f:531.f,h>25?.354f:.311f,hot);
            if(*value)text(266,y+h*.5f+5,value,199,.31f,hot,0,true,hot?1.f:.85f);
            continue;
        }
        const float y=-103+21.f*(k-top);
        box(-279,y,558,20,hot?.96f:k%2?.26f:.15f,hot?1.f:0.f);
        if(tab==0){
            auto &r=data.servers[k];
            text(-272,y+15,r.name.c_str(),228,.306f,hot);
            const char *map=r.map.c_str();
            for(int i=0;i<sharedUiInfo.mapCount;++i){
                if(Named(sharedUiInfo.mapList[i].mapLoadName,map)){map=UI_GetMapDisplayName(map);break;}
            }
            text(-28,y+15,map,121,.295f,hot);
            text(103,y+15,NexoLan::zombies?"ZOMBIES":r.mode.c_str(),65,.28f,hot);
            if(r.locked)text(176,y+14,tr("KEY","CLAVE"),36,.236f,hot);
            text(268,y+15,va("%d/%d",r.players,r.capacity),50,.307f,hot,0,true);
        }else if(tab==2){
            const auto &f=data.friends[k];
            text(-272,y+15,f.name.c_str(),229,.302f,hot);
            bool unknown=f.game.empty() || !data.valid || GetTickCount()-data.stamp>60000;
            text(-28,y+15,unknown?tr("Unknown","Desconocida"):f.game.c_str(),233,.30f,hot);
        }else if(tab==3){
            const auto &p=recent[k];
            text(-272,y+15,p.alias,228,.30f,hot);text(-28,y+15,p.map,161,.3f,hot);
            text(268,y+15,va("%u min",(GetTickCount()-p.stamp)/60000),115,.30f,hot,0,true);
        }else text(-272,y+15,tr("OPEN GAME INVITES IN T5","ABRIR INVITACIONES EN T5"),520,.32f,hot);
    }
    if(tab==1){
        Pair::details();
    }
    if(tab==4){
        text(-272,-30,tr("Accept or decline invitations in the official client.","Acepta o rechaza las invitaciones en el cliente oficial."),530,.33f);
        text(-272,0,NexoLan::zombies?tr("Zombies supports invites in the lobby.","Zombies permite invitar desde la sala."):
            tr("Start the MP match before inviting players.","Inicia la partida de MP antes de invitar."),528,.307f);
    }
    if(total && (tab==0 || tab==2 || tab==3))text(268,135,va("%d / %d",row+1,total),90,.28f,false,0,true);
    const char *info=tab==0?tr("Copy the server name and select it in T5.","Copia el nombre y selecciona el servidor en T5."):
        tab==2?tr("Only public matches show activity. See T5 for presence.","Solo se muestran partidas publicas. Consulta el estado en T5."):
        tab==3?tr("NEXO   /   Current session","NEXO   /   Sesion actual"):
        tr("Invitations are private to your T5 account.","Las invitaciones son privadas de tu cuenta T5.");
    if(tab!=1)text(-272,135,*status?status:info,431,.28f);
    else if(Pair::hasCode() && *status)text(-272,135,status,530,.28f);
    char a[12]="Enter",b[12]="Esc",x[12]="F5",y[12]="F2";
    int p=bo1pad::host();
    if(p>=0){label(p,0,a);label(p,1,b);label(p,2,x);label(p,3,y);}
    auto button=[&](int id,float pos,float w,const char *sym,const char *txt){
        box(pos,188,w,25,hover==id?.47f:.79f,hover==id?.81f:0.f);
        text(pos+5,206,va("%s  %s",sym,txt),w-10,.286f);
    };
    button(110,-280,79,b,tr("Back","Atras"));
    if(tab==0 || tab==2){
        button(111,-165,98,x,tr("Refresh","Actualizar"));
        button(112,-45,142,y,tab==0?tr("Copy name","Copiar nombre"):tr("Profile","Perfil"));
    }
    if(Pair::hasCode())button(112,-45,142,y,Pair::concealed?tr("Show code","Ver codigo"):tr("Hide code","Ocultar codigo"));
    if(tab!=3)button(113,105,175,a,tab==1?tr("Select","Elegir"):
        tr("Open Plutonium","Abrir Plutonium"));
}
}

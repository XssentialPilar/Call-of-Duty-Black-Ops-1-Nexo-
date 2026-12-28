// Settings and the local host picker use the game's centred 480-unit canvas.
// No profile reads in the painting pass. The NEXO slot never follows a nickname.
namespace PlayerPage {
namespace profiles=records::localProfiles;
using Party::text;
using Party::sound;
using Party::Cue;
static menuDef_t *parent=nullptr;
static int id=0,cursor=0;
static bool saveName=true,hideAddress=false;
static bool locked(){
    return room.active || records::active || NexoLan::gameTransportOwned() ||
        NexoLan::Ice::active() || (CL_GetLocalClientConnectionState(0)>=CA_CONNECTED &&
        !(Dvar_GetBool("sv_running") && Com_IsMenuLevel(nullptr)));
}
static profiles::Names list{};
static BO1CampaignInfo campaign;
static store::Stats stats[2][8]{};
static bool available[2]{};
enum class Notice { None, Saved, Temporary, Duplicate, Failed };
static Notice notice=Notice::None;
static const char *tr(const char *en,const char *es){
    return Party::spanish()?es:en;
}
#ifdef KISAK_MP
constexpr int rowCount=6;
constexpr float pitch=17,statPitch=14.5f,campaignPitch=15.5f;
constexpr char replayOption[]="nexo_record_matches";
static int replaySetting(){
    const auto *d=Dvar_FindVar(replayOption);
    if(!d || d->type!=DVAR_TYPE_INT || unsigned(d->current.integer)>1)return -1;
    return d->current.integer;
}
#else
constexpr int rowCount=5;
constexpr float pitch=18,statPitch=15.5f,campaignPitch=16;
#endif
constexpr float x=-75, right=265, y=-115;
constexpr float helpY=y+rowCount*pitch+12,recordY=helpY+17, campaignY=recordY+5*statPitch+21.5f;
static bool active(){
    if(!parent)return false;
    if(Menu_GetFocused(&UI_GetInfo(0)->uiDC)!=parent)parent=nullptr;
    return parent!=nullptr;
}
static void open(menuDef_t *m){
    if(!m || m!=Menu_GetFocused(&UI_GetInfo(0)->uiDC))return;
    parent=m;cursor=0;notice=Notice::None;
    saveName=profiles::savesNames();
    hideAddress=profiles::privateOnline();
    profiles::preferred=profiles::automatic();
    id=profiles::preferred>0?profiles::preferred-1:0;
    profiles::load(list);
    campaign=BO1_CampaignInfo();
    for(unsigned mode=0;mode<2;++mode){
        store::Book disk;
        const bool live=records::mode==mode && (records::active || records::dirty);
        available[mode]=live || disk.load(BO1_Home(),mode);
        const auto &data=live?records::book.data:disk.data;
        memcpy(stats[mode],data.user,sizeof data.user);
    }
}
static void edited(const char *s){
    if(!s || !active() || locked())return;
    switch(profiles::renameSlot(list,id,s,saveName)){
        case profiles::Result::Ok:notice=saveName?Notice::Saved:Notice::Temporary;break;
        case profiles::Result::Duplicate:notice=Notice::Duplicate;break;
        default:notice=Notice::Failed;break;
    }
}
static const char *hint(){
    if((cursor==1 || cursor>=4) && locked())
        return tr("Leave the match and lobby to edit this setting.","Sal de la partida y la sala para cambiar esta opcion.");
    switch(notice){
    case Notice::Saved:return tr("Saved on this PC.","Guardado en este equipo.");
    case Notice::Temporary:return tr("Name changed for this session.","Nombre cambiado para esta sesion.");
    case Notice::Duplicate:return tr("Another local profile uses this name.","Otro perfil local ya usa este nombre.");
    case Notice::Failed:return tr("Could not apply this change.","No se pudo aplicar el cambio.");
    default:break;
    }
    switch(cursor){
    case 0:return tr("Browse local profiles and their records.","Consulta los perfiles locales y sus registros.");
    case 1:return saveName?tr("Rename this profile on this PC. Its records stay with it.","Cambia el nombre local sin perder los datos."):
        tr("Use a temporary name until you leave this mode.","Usa otro nombre hasta salir de este modo.");
    case 2:return tr("Choose how long to keep the next name change.","Elige la duracion del siguiente cambio de nombre.");
    case 4:return hideAddress?
        tr("Hides IP from peers. Requires itty.ws, which sees your IP.","Oculta tu IP a jugadores. Requiere itty.ws, que ve tu IP."):
        tr("Direct play can share your IP with the other player.","La ruta directa puede mostrar tu IP al otro jugador.");
#ifdef KISAK_MP
    case 5:return tr("MP only, Player 1 view. Use demo <name> in the main menu console.",
                     "Solo MP, vista de J1. En la consola del menu principal usa demo <nombre>.");
#endif
    default:return tr("Choose who hosts each local split-screen lobby.","Elige el anfitrion de cada sala local dividida.");
    }
}
static const char *slot(int i){
    return i<0?tr("ASK EVERY TIME","PREGUNTAR SIEMPRE"):va("P%d   %s",i+1,list[i]);
}
static const char *value(int row){
    switch(row){
    case 0:return slot(id);
    case 1:return locked()?tr("LOCKED","BLOQUEADO"):list[id];
    case 4:return hideAddress?tr("BRIDGE ONLY","SOLO PUENTE"):tr("AUTOMATIC","AUTOMATICA");
#ifdef KISAK_MP
    case 5:{
        const int enabled=replaySetting();
        return enabled<0?tr("UNAVAILABLE","NO DISPONIBLE"):enabled?tr("ON","SI"):tr("OFF","NO");
    }
#endif
    case 2:return saveName?tr("SAVE ON THIS PC","GUARDAR EN ESTE PC"):tr("THIS SESSION","ESTA SESION");
    default:return slot(profiles::preferred-1);
    }
}
static void title(float left,float baseline,const char *name,float width,bool alignRight=false){
    auto *f=UI_GetFontHandle(&scrPlaceFull,0,.30f);
    if(!f)return;
    float scale=.30f;
    float w=float(UI_TextWidth(name,128,f,scale));
    if(w>width){scale*=width/w;w=float(UI_TextWidth(name,128,f,scale));}
    const float amber[]={1.f,.65f,.1f,1.f};
    UI_DrawText(&scrPlaceFull,const_cast<char*>(name),128,f,alignRight?left-w:left,baseline,2,2,scale,amber,3);
}
static void draw(){
    title(x,-121,tr("PLAYER","JUGADOR"),160);
    const char *labels[]={tr("LOCAL PROFILE","PERFIL LOCAL"),tr("EDIT NAME","CAMBIAR NOMBRE"),
        tr("NAME CHANGES","CAMBIOS DE NOMBRE"),tr("SPLIT-SCREEN HOST","ANFITRION LOCAL"),
        tr("ONLINE ROUTE","RUTA ONLINE"),
#ifdef KISAK_MP
        tr("LOCAL REPLAYS","REPETICIONES LOCALES"),
#endif
    };
    static_assert(sizeof labels/sizeof labels[0]==rowCount);
    for(int i=0;i<rowCount;++i){
        const bool hot=cursor==i;
        const float t=y+pitch*i;
        const float baseline=t+pitch-4;
        bool adjustable=i!=1 && (i<4 || !locked());
#ifdef KISAK_MP
        if(i==5 && replaySetting()<0)adjustable=false;
#endif
        box(x,t,right-x,pitch-1,hot?1.f:.31f,hot?1.f:0.f);
        text(x+10,baseline,labels[i],142,.31f,hot);
        Party::optionValue(right-6,baseline,value(i),174,hot,adjustable);
    }
    text(x,helpY,hint(),right-x,.267f,false,0,false,.93f);
    title(x,recordY,tr("NEXO RECORD","REGISTRO NEXO"),150);
    title(145,recordY,tr("MULTIPLAYER","MULTIJUGADOR"),93,true);
    title(right-9,recordY,tr("ZOMBIES","ZOMBIS"),96,true);
    const char *keys[]={tr("Matches","Partidas"),tr("Best score","Mejor puntaje"),tr("Kills","Bajas"),
                         tr("Assists","Asistencias"),tr("Deaths","Muertes")};
    const unsigned store::Stats::*fields[]={&store::Stats::sessions,&store::Stats::bestScore,
        &store::Stats::kills,&store::Stats::assists,&store::Stats::deaths};
    for(int row=0;row<5;++row){
        const float t=recordY+5+row*statPitch;
        const float baseline=t+statPitch-3.5f;
        box(x,t,right-x,statPitch-.5f,row%2?.16f:.27f);
        text(x+10,baseline,keys[row],120,.275f);
        for(int k=0;k<2;k++){
            const unsigned mode=1-k;
            const auto &s=stats[mode][id];
            const auto label=!available[mode]?tr("Unavailable","Sin acceso"):
                !s.sessions? (row==0?tr("No record","Sin registro"):"-"):va("%u",s.*fields[row]);
            text(k?right-9:145,baseline,label,91,.275f,false,0,true);
        }
    }
    title(x,campaignY,tr("CAMPAIGN","CAMPA\xD1" "A"),140);
    text(right-9,campaignY,tr("Windows profile","Perfil de Windows"),174,.265f,false,0,true,.78f);
    const char *spLabels[]={tr("Continue","Continuar"),tr("Intel collected","Datos recopilados"),
                            "Five","Dead Ops Arcade"};
    const int values[]={campaign.resume,campaign.intel,campaign.five,campaign.arcade};
    for(int i=0;i<4;++i){
        const float t=campaignY+6+i*campaignPitch;
        box(x,t,right-x,15,i%2?.16f:.27f);
        text(x+10,t+12,spLabels[i],158,.275f);
        const int n=values[i];
        const char *v=n<0?"-":i==1?va("%d",n):i==0?(n?tr("Available","Disponible"):tr("No progress","Sin progreso")):
            (n?tr("Discovered","Descubierto"):tr("Not discovered","Sin descubrir"));
        text(right-9,t+12,v,143,.275f,false,0,true);
    }
}
static bool asking(){
    return profiles::prompt && room.active && !room.lan && !room.picker && visible() && !records::active;
}
static void picker(){
    Party::modalShade();
    Party::modalFrame(-174,-66,348,132);
    text(-154,-39,tr("LOCAL PROFILE","PERFIL LOCAL"),308,.48f,false,6);
    box(-154,-14,308,20,1,1);
    text(-145,2,tr("HOST","ANFITRION"),95,.31f,true);
    Party::optionValue(145,2,va("P%d   %s",records::chosen[0]+1,records::names[records::chosen[0]]),192,true);
    box(-154,23,308,19,.35f);
    text(-145,38,tr("CONFIRM","CONFIRMAR"),290,.31f);
}
static void choose(int delta){
    int next=records::chosen[0];
    for(int n=0;n<8;n++){
        next=(next+delta+8)%8;
        bool free=true;
        for(int i=1;i<room.count;i++)if(records::chosen[i]==next)free=false;
        if(free){records::chosen[0]=next;break;}
    }
}
static void select(int row){
    if(row<0 || row>=rowCount || row==cursor)return;
    cursor=row;notice=Notice::None;sound(Cue::Move);
}
static int hit(float u,float v){
    if(u<x || u>=right || v<y || v>=y+pitch*rowCount)return -1;
    int i=int((v-y)/pitch);
    return v-y-pitch*i<pitch-1?i:-1;
}
static void coords(int a,int b,float &u,float &v){
    const float s=float(ScrPlace_HiResGetScale());
    const auto &p=paused(0)?scrPlaceView[0]:scrPlaceFull;
    u=float(ScrPlace_ApplyXinverse(&p,a/s,2));
    v=float(ScrPlace_ApplyYinverse(&p,b/s,2));
}
static bool mouse(int a,int b){
    if(asking())return true;
    if(!active())return false;
    float u,v;coords(a,b,u,v);
    select(hit(u,v));
    return true;
}
static bool key(int k,int down){
    const bool prompt=asking();
    if(!prompt && !active())return false;
    if(!down)return true;
    bool left=k==K_LEFTARROW || k==K_DPAD_LEFT || k==K_APAD_LEFT;
    bool rightKey=k==K_RIGHTARROW || k==K_DPAD_RIGHT || k==K_APAD_RIGHT;
    const bool up=k==K_UPARROW || k==K_DPAD_UP || k==K_APAD_UP || k==K_MWHEELUP;
    const bool dn=k==K_DOWNARROW || k==K_DPAD_DOWN || k==K_APAD_DOWN || k==K_MWHEELDOWN;
    const bool back=k==K_BUTTON_B || k==K_ESCAPE || k==K_MOUSE2;
    bool ok=k==K_ENTER || k==K_KP_ENTER || k==K_BUTTON_A;
    if(down>1 && (back || ok || k==K_MOUSE1))return true;
    if(k==K_MOUSE1){
        int a,b;if(!BO1_PointerAtClick(a,b))return true;
        float u,v;coords(a,b,u,v);
        if(prompt){
            if(u< -154 || u>=154)return true;
            if(v>=23 && v<=42)ok=true;
            else if(v>=-14 && v<6){
                left=NexoArrows::leftHit(u,145,va("P%d   %s",records::chosen[0]+1,records::names[records::chosen[0]]),192,.31f);
                rightKey=!left;
            }
        }else{
            int row=hit(u,v);
            if(row<0){
                if(v>184){parent=nullptr;return true;}
                if(u<x && u>=-267 && v>=-134 && v<=39){
                    parent=nullptr;
                    Display_MouseMove(0,&UI_GetInfo(0)->uiDC);
                    return false;
                }
                return true;
            }
            select(row);
            left=NexoArrows::leftHit(u,right-6,value(cursor),174,.31f);
            ok=!left;
        }
    }
    if(prompt){
        if(back || ok){if(back)records::chosen[0]=0;profiles::prompt=false;room.last[0]=room.last[1]=room.last[2]=room.last[3]=7;return true;}
        if(left || up || rightKey || dn){choose(left || up?-1:1);sound(Cue::Move);}
        return true;
    }
    if(back){parent=nullptr;return true;}
    if(up || dn){select((cursor+(up?rowCount-1:1))%rowCount);return true;}
    if(!left && !rightKey && !ok)return true;
    if(down>1 && cursor>=2)return true;
    const int delta=left?-1:1;
    notice=Notice::None;
    switch(cursor){
    case 0:id=(id+delta+8)%8;break;
    case 1:
        if(!ok || locked())return true;
        if(!Party::openInput(false,edited,list[id],true))notice=Notice::Failed;
        return true;
    case 2:
        if(profiles::storeValue("SaveNames",saveName?"0":"1"))saveName=!saveName;
        else notice=Notice::Failed;
        break;
    case 4:
        if(locked())return true;
        if(profiles::storeValue("BridgeOnly",hideAddress?"0":"1")){
            hideAddress=!hideAddress;
            NexoLan::Ice::setBridgeOnly(hideAddress);
        }else notice=Notice::Failed;
        break;
    case 3:if(!profiles::setDefault((profiles::preferred+delta+9)%9))notice=Notice::Failed;break;
#ifdef KISAK_MP
    case 5:{
        const int current=replaySetting();
        if(locked() || current<0)return true;
        Dvar_SetIntByName(replayOption,1-current);
        if(replaySetting()!=1-current)notice=Notice::Failed;
        break;
    }
#endif
    }
    sound(Cue::Click);
    return true;
}
}

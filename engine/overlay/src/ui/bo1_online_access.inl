// Included inside bo1pad::Online. Only a public profile handle can be remembered.
// The official launcher owns private account sign-in, MFA and session storage.
namespace Access {
static constexpr char settings[]="Software\\Nexo\\BlackOps";
static std::string handle,saved;
static int index=0;
static constexpr int rows=3;
static constexpr Classic::Layout layout{rows,false};
static bool canSave(){return index==0 && (!handle.empty() || !saved.empty());}
static const char *valueName(){
    return N4_BackgroundTest()?va("PublicProfileTest%u",GetCurrentProcessId()):"PublicProfile";
}
static std::string load(){
    char name[NexoLan::maxName+1]{};
    DWORD size=sizeof name;
    if(RegGetValueA(HKEY_CURRENT_USER,settings,valueName(),RRF_RT_REG_SZ,nullptr,name,&size)!=ERROR_SUCCESS ||
       !size || size>sizeof name || name[size-1] || std::strlen(name)+1!=size ||
       !NexoLan::validName(name) || std::strchr(name,'.'))return {};
    return name;
}
static void remember(){
    const bool forget=!saved.empty() && (handle.empty() || saved==handle);
    if(!forget && handle.empty()){
        status=tr("Enter a profile name first.","Primero escribe el nombre del perfil.");return;
    }
    const auto result=forget?RegDeleteKeyValueA(HKEY_CURRENT_USER,settings,valueName()):
        RegSetKeyValueA(HKEY_CURRENT_USER,settings,valueName(),REG_SZ,handle.c_str(),DWORD(handle.size()+1));
    saved=load();
    if(result!=ERROR_SUCCESS || saved!=(forget?std::string():handle)){
        status=tr("Could not update this Windows profile.","No se pudo actualizar el perfil de Windows.");return;
    }
    if(forget)handle.clear();
    status=forget?tr("Saved name removed.","Nombre guardado eliminado."):
        tr("Name saved for this Windows user.","Nombre guardado para este usuario de Windows.");
}
static void entered(const char *input){
    if(!input || !entry)return;
    if(!NexoLan::validName(input) || std::strchr(input,'.')){
        status=tr("Use the profile name from your forum URL.","Usa el nombre que figura en la URL del perfil.");return;
    }
    handle=input;index=0;hover=-1;status="";
}
static void edit(){
    if(!Party::openInput(false,entered,handle.c_str()))
        status=tr("Keyboard unavailable.","Teclado no disponible.");
    else Party::Osk::all();
}
static bool begin(itemDef_s *item){
    if(!item || !item->parent || room.active || NexoLan::gameTransportOwned())return false;
    auto *dc=&UI_GetInfo(0)->uiDC;
    if(Menu_GetFocused(dc)!=item->parent || Party::showing())return false;
    if(active())return true;
    saved=load();handle=saved;
    parent=item->parent;entry=true;index=0;hover=-1;status="";
    if(auto *cl=CL_GetLocalClientGlobals(0)){
        std::memset(cl->mouseDx,0,sizeof cl->mouseDx);std::memset(cl->mouseDy,0,sizeof cl->mouseDy);
    }
    sound(Cue::Click);
    return true;
}
static void proceed(bool guest){
    auto *dc=&UI_GetInfo(0)->uiDC;
    if(!parent || Menu_GetFocused(dc)!=parent || !Menus_MenuIsInStack(dc,parent)){close();return;}
    if(!guest && handle.empty()){edit();return;}
    std::string slug=guest?std::string():handle;
    for(auto &letter:slug){
        if(letter>='A' && letter<='Z')letter+=32;
        if(letter==' ')letter='-';
    }
    if(profile!=slug){data={};lastFetch=0;}
    profile=slug;nexoGuest=guest;
    entry=false;
    selectTab(0);
}
static int target(float px,float py){
    return layout.hit(px,py,index==0,canSave());
}
static void key(int k,int down,int target){
    const int previous=index;
    if(k==K_UPARROW || k==K_DPAD_UP || k==K_APAD_UP || k==K_MWHEELUP)index=(index+rows-1)%rows;
    if(k==K_DOWNARROW || k==K_DPAD_DOWN || k==K_APAD_DOWN || k==K_MWHEELDOWN || k==K_TAB)index=(index+1)%rows;
    if(index!=previous){status="";hover=-1;sound(Cue::Move);}
    if(down!=1)return;
    if(k==K_ESCAPE || k==K_BUTTON_B || k==K_MOUSE2 || target==110){sound(Cue::Back);close();return;}
    if(k==K_F5 || k==K_BUTTON_X || target==111){sound(Cue::Click);remember();return;}
    if(k==K_F2 || k==K_BUTTON_Y || target==112){sound(Cue::Click);edit();return;}
    if(target>=0 && target<rows)index=target;
    else if(target!=113 && k!=K_ENTER && k!=K_KP_ENTER && k!=K_BUTTON_A)return;
    sound(Cue::Click);
    switch(index){
        case 0:proceed(false);break;
        case 1:proceed(true);break;
        case 2:status=NexoOnline::launch()?tr("Continue in Plutonium.","Continua en Plutonium."):
            tr("Install the official Plutonium launcher first.","Instala el lanzador oficial de Plutonium.");break;
    }
}
static void draw(){
    layout.frame("PLUTONIUM");
    layout.choice(0,index==0,tr("PUBLIC PROFILE","PERFIL PUBLICO"),handle.empty()?tr("Enter name","Escribir nombre"):handle.c_str());
    layout.choice(1,index==1,tr("BROWSE AS GUEST","EXPLORAR COMO INVITADO"),"");
    layout.choice(2,index==2,tr("OPEN PLUTONIUM","ABRIR PLUTONIUM"),"");
    const char *hint=index==0?tr("Browse servers with your public profile name.","Busca servidores con tu nombre de perfil publico."):
        index==1?tr("Browse without signing in. A T5 account is needed to play.","Explora sin iniciar sesion. Para jugar necesitas una cuenta T5."):
        tr("Manage your account in the official launcher.","Administra tu cuenta desde el lanzador oficial.");
    layout.finish(*status?status:hint,index==0,canSave(),!saved.empty() && (handle.empty() || saved==handle));
}
}

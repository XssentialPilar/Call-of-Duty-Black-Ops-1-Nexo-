// Included inside bo1pad::Online. Only a public profile handle can be remembered.
// The official launcher owns private account sign-in, MFA and session storage.
namespace Access {
static constexpr char settings[]="Software\\Nexo\\BlackOps";
static std::string handle,saved;
static int index=0;
static itemDef_s *origin=nullptr;
static bool forwarding=false;
static constexpr int rows=5;
static float y(int i){return -112.f+35.f*i+(i>=2?37.f:0.f);}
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
    handle=input;index=2;hover=-1;status="";
}
static void edit(){
    if(!Party::openInput(false,entered,handle.c_str()))
        status=tr("Keyboard unavailable.","Teclado no disponible.");
    else Party::Osk::all();
}
static bool begin(itemDef_s *item){
    if(forwarding || !item || !item->parent || room.active || NexoLan::gameTransportOwned())return false;
    auto *dc=&UI_GetInfo(0)->uiDC;
    if(Menu_GetFocused(dc)!=item->parent || Party::showing())return false;
    if(active())return true;
    saved=load();handle=saved;
    origin=item;parent=item->parent;entry=true;index=0;hover=-1;status="";
    if(auto *cl=CL_GetLocalClientGlobals(0)){
        std::memset(cl->mouseDx,0,sizeof cl->mouseDx);std::memset(cl->mouseDy,0,sizeof cl->mouseDy);
    }
    sound(Cue::Click);
    return true;
}
static void proceed(bool guest){
    auto *dc=&UI_GetInfo(0)->uiDC;
    if(!parent || !origin || Menu_GetFocused(dc)!=parent || !Menus_MenuIsInStack(dc,parent)){close();return;}
    bool present=false;
    for(int i=0;i<parent->itemCount;i++)if(parent->items[i]==origin){present=true;break;}
    if(!present){close();return;}
    if(!guest && handle.empty()){edit();return;}
    std::string slug=guest?std::string():handle;
    for(auto &letter:slug){
        if(letter>='A' && letter<='Z')letter+=32;
        if(letter==' ')letter='-';
    }
    if(profile!=slug){data={};lastFetch=0;}
    profile=slug;nexoGuest=guest;
    auto *item=origin;
    close();
    // Run the game's original event. Do not duplicate its TV animation,
    // MP startup flags, sounds or the remaining entries of the submenu.
    forwarding=true;
    Item_RunEventScript(0,dc,item,"action");
    forwarding=false;
}
static int target(float px,float py){
    if(px< -280 || px>280)return -1;
    if(py>=186 && py<=215){
        if(px< -201)return 110;
        if(index==2 && (!handle.empty() || !saved.empty()) && px>=-182 && px< -31)return 111;
        if(index==2 && px>=-16 && px<109)return 112;
        if(px>=125)return 113;
    }
    for(int i=0;i<rows;i++)if(py>=y(i) && py<y(i)+31)return i;
    return -1;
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
        case 0:case 1:
            entry=false;standalone=true;selectTab(1);
            if(index==1)Pair::start(false);
            break;
        case 2:proceed(false);break;
        case 3:proceed(true);break;
        case 4:status=NexoOnline::launch()?tr("Continue in Plutonium.","Continua en Plutonium."):
            tr("Install the official Plutonium launcher first.","Instala el lanzador oficial de Plutonium.");break;
    }
}
static void draw(){
    text(-272,-170,"ONLINE",272,.58f,false,6);
    text(272,-175,NexoLan::zombies?"ZOMBIES":"MULTIPLAYER",245,.30f,false,0,true,.86f);
    text(-270,-120,tr("PRIVATE MATCH","PARTIDA PRIVADA"),530,.276f,false,0,false,.86f);
    text(-270,-13,"PLUTONIUM   /   T5",530,.276f,false,0,false,.86f);
    const char *labels[]={tr("HOST MATCH","CREAR PARTIDA"),tr("JOIN BY LINK","UNIRSE POR ENLACE"),
        tr("PUBLIC PROFILE","PERFIL PUBLICO"),tr("BROWSE AS GUEST","EXPLORAR COMO INVITADO"),
        tr("OPEN PLUTONIUM","ABRIR PLUTONIUM")};
    const char *values[]={"NEXO   /   OpenBLOPS","NEXO",handle.empty()?tr("Enter name","Escribir nombre"):handle.c_str(),
        tr("Servers","Servidores"),tr("Official launcher","Lanzador oficial")};
    for(int i=0;i<rows;++i){
        const bool hot=index==i;
        box(-279,y(i),558,31,hot?.97f:.36f,hot?1.f:0.f);
        text(-268,y(i)+21,labels[i],310,.35f,hot);
        text(268,y(i)+21,values[i],210,.31f,hot,0,true,hot?1.f:.84f);
    }
    const char *hints[]={
        tr("Create a private lobby and invite your friends.","Crea una sala privada e invita a tus amigos."),
        tr("Copy the host's link, then paste it to join.","Copia el enlace del anfitrion y pegalo para entrar."),
        tr("Browse with your public Plutonium name.","Explora con tu nombre publico de Plutonium."),
        tr("Browse servers without a profile. Playing on T5 requires an account.","Explora sin perfil. Para jugar en T5 necesitas una cuenta."),
        tr("Sign in and manage your account in the official launcher.","Inicia sesion y gestiona tu cuenta en el lanzador oficial.")};
    box(-279,119,558,1,.22f,1);
    text(-268,149,*status?status:hints[index],536,.315f);
    char a[12]="Enter",b[12]="Esc",x[12]="F5",yKey[12]="F2";
    const int p=bo1pad::host();
    if(p>=0){label(p,0,a);label(p,1,b);label(p,2,x);label(p,3,yKey);}
    auto button=[&](int id,float start,float w,const char *symbol,const char *caption){
        box(start,187,w,25,hover==id?.82f:.72f,hover==id?.55f:0.f);
        text(start+6,205,va("%s  %s",symbol,caption),w-12,.28f);
    };
    button(110,-280,79,b,tr("Back","Volver"));
    if(index==2 && (!handle.empty() || !saved.empty()))button(111,-182,151,x,!saved.empty() && (handle.empty() || saved==handle)?tr("Forget name","Olvidar nombre"):tr("Save name","Guardar nombre"));
    if(index==2)button(112,-16,125,yKey,tr("Edit name","Editar nombre"));
    button(113,125,155,a,tr("Select","Elegir"));
}
}

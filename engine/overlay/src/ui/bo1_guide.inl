// Native settings panel. Control names are read from the current bindings.
Material *chartTicket(Material *white,int model);
struct FrontView { Family family; int chart; const char *title; };
static constexpr FrontView fronts[]={
    {Xbox,0,"XBOX 360"}, {Xbox,6,"XBOX ONE"}, {Xbox,7,"XBOX SERIES"},
    {DS3,1,"DUALSHOCK 3"}, {DS4,2,"DUALSHOCK 4"}, {DS4,8,"DUALSHOCK 4 V2"},
    {DualSense,3,"DUALSENSE"}, {DualSense,5,"DUALSENSE EDGE"},
    {SwitchPro,9,"SWITCH PRO"},
    {JoyCon,10,"JOY-CON  /  PAIR"},
    {SwitchPro2,11,"SWITCH 2 PRO"},
    {JoyCon2,12,"JOY-CON 2  /  PAIR"},
    {WiiUPro,13,"WII U PRO"},
    {WiiUGamePad,14,"WII U GAMEPAD"},
    {SteamDeck,15,"STEAM DECK"},
    {SteamController,16,"STEAM CONTROLLER"},
    {SteamController2,17,"STEAM CONTROLLER 2"}
};
static constexpr int pageCount=int(sizeof fronts/sizeof fronts[0]);
static_assert(pageCount==sizeof promptKeys/sizeof *promptKeys && pageCount==sizeof promptTypes/sizeof *promptTypes);
static_assert([](){for(int i=0;i<pageCount;++i)if(fronts[i].family!=promptTypes[i])return false;return true;}());
static bool guideOpen=false,guideMore=false,guideSaveError=false;
static int guideIndex=0,guidePort=-1,guideSource=-1,guideDetected=-1;
static int frontFor(int port) {
    if(unsigned(port)>=4)return 0;
    if(promptPrefs().page[port]>=0)return promptPrefs().page[port];
    const int page=detectedLayout(port);
    return page>=0 && page<pageCount?page:0;
}
// A click on Settings can switch the input to mouse before we draw.
// Remember only a still-connected controller. Never reassign a locked seat.
static int previewPort(int port) {
    if(unsigned(port)<4 && GPad_IsActive(port)){lastPhysicalPad=port;return port;}
    if(room.active || CL_SplitScreenSessionRequested())return -1;
    if(unsigned(lastPhysicalPad)<4 && GPad_IsActive(lastPhysicalPad))return lastPhysicalPad;
    lastPhysicalPad=-1;
    // With multiple pads and no input history, wait for an intentional
    // press. Port zero isn't necessarily the player using the keyboard.
    int only=-1;
    for(int i=0;i<4;++i)if(GPad_IsActive(i)){
        if(only>=0)return -1;
        only=i;
    }
    return only;
}
static void guidePageFor(int port) {
    guidePort=port;guideMore=guideSaveError=false;
    guideDetected=port>=0?detectedLayout(port):-1;
    guideIndex=guideSource=frontFor(port);
}
static bool guideTarget(int port){
    return port==guidePort && guideSource==frontFor(port) &&
        guideDetected==(port>=0?detectedLayout(port):-1);
}
static void applyHud(bool automatic){
    const int port=previewPort(host());
    // A different pad's first press selects it, never commits the
    // preview from the previous player, even between two paint passes.
    if(!guideTarget(port)){guidePageFor(port);return;}
    if(port<0)return;
    guideSaveError=!promptPrefs().save(port,automatic?-1:guideIndex);
    if(!guideSaveError){
        guidePageFor(port);
        UI_PlaySound(UI_GetInfo(0)->uiDC.contextIndex,const_cast<char*>("uin_navigation_click"));
    }
    if(N4_BackgroundTest())
        BO1_Trace(va("QA button HUD pad=%d mode=%s page=%d saved=%d",port+1,
                     automatic?"auto":"manual",guideSource,int(!guideSaveError)));
}
namespace GuideHud {
constexpr float top=162.f,height=24.f,left=-276.f,manual=-102.f,automatic=120.f,right=276.f;
constexpr float gap=2.f;
static int hit(float x,float y){
    if(y<top || y>=top+height)return K_NONE;
    if(x>=manual && x<automatic-gap)return K_F3;
    if(x>=automatic && x<right)return K_F4;
    return K_NONE;
}
}
constexpr int firstPage[]={0,3,8,14};
constexpr const char* padBrands[]={"XBOX","PLAYSTATION","NINTENDO","STEAM"};
static int currentBrand(){
    for(int i=3;i>0;--i)if(guideIndex>=firstPage[i])return i;
    return 0;
}
static void nextGuidePage(int direction) {
    guideIndex=(guideIndex+direction+pageCount)%pageCount;
    guideMore=guideSaveError=false;
}
static void frontPicture(int index,float x,float y,float width){
    auto *chart=chartTicket(sharedUiInfo.assets.whiteMaterial,fronts[index].chart);
    if(!chart)return;
    float fg[]={1,1,1,1};
    // The source canvas is 1536 x 1024. Undo the power-of-two GPU packing.
    const float height=width*(2.f/3.f);
    UI_DrawHandlePic(&scrPlaceFull,x-width*.5f,y-height*.5f,width,height,2,2,fg,chart);
}
static const char *frontTitle(int index,int port) {
    if(unsigned(port)<4 && promptPrefs().page[port]<0 && index==frontFor(port)){
        const auto *name=modelName(port);
        if(Named(name,"DS4 Adapter"))return "DUALSHOCK 4  /  USB";
        if(Named(name,"Classic PS"))return "CLASSIC PS";
        if(Named(name,"Steam Input"))return "STEAM INPUT";
        if(Named(name,"Xbox compatible"))return LocalLanguage::menu("XBOX COMPATIBLE");
        if(Named(name,"Xbox Elite 2"))return "XBOX ELITE SERIES 2";
        if(Named(name,"Xbox Elite"))return "XBOX ELITE";
        if(Named(name,"Xbox Adaptive"))return "XBOX ADAPTIVE";
        if(Named(name,"Xbox One S"))return "XBOX ONE S";
        if(Named(name,"Joy-Con L") || Named(name,"Joy-Con R") ||
           Named(name,"Joy-Con 2 L") || Named(name,"Joy-Con 2 R"))return LocalLanguage::menu("PAIR BOTH JOY-CON");
        if(Named(name,"Controller") && index==0)return LocalLanguage::menu("STANDARD LAYOUT");
    }
    return fronts[index].title;
}
static void frontCaption(float x,float y,const char *title,float scale,bool right=false,float span=510.f){
    const float a=right?x-span:x-.5f*span;
    cellText(a,a+span,y,title,scale,false,true,right?1.f:.5f);
}
static const char *guideRowTitle(const itemDef_s *item){
    if(Named(item->window.name,"bo1_pad_layout"))return LocalLanguage::menu("CONTROLLER LAYOUT");
    return nullptr;
}
static bool guideMenu() {
    auto *m=Menu_GetFocused(&UI_GetInfo(0)->uiDC);
    if(!m || !m->window.name || Display_KeyBindPending())return false;
    const char *page=m->window.name;
    if(Named(page,"controls_multi"))return true;
    if(I_strnicmp(page,"options_",8))return false;
    page+=8;
    // The original hidden shortcuts stay available at the Settings root.
    // Layout buttons live only on Controls and its native subpages.
    return Named(page,"new_pc") || Named(page,"controls_new_pc") || Named(page,"gamepad") ||
           Named(page,"look") || Named(page,"move") || Named(page,"shoot") ||
           Named(page,"invehicle") || Named(page,"misc") || Named(page,"coop");
}
static bool openPadOptions(){
    if(!guideMenu())return false;
    UiContext *dc=&UI_GetInfo(0)->uiDC;
    auto *pad=Menus_FindByName(dc,"options_gamepad");
    if(!pad){ BO1_Trace("options_gamepad missing");return false; }
    if(pad==Menu_GetFocused(dc))return true;
    ensureBindings();
    return Menus_OpenByName(0,dc,"options_gamepad")!=0;
}
static bool openGuidePage(){
    if(!guideMenu())return false;
    ensureBindings();
    guidePageFor(previewPort(host()));
    guideOpen=true;
    return true;
}
static bool guideKey(int k,int down){
    // Outside the layout, all pointer input belongs to native menu items.
    if(!guideOpen && k!=K_F1 && k!=K_BUTTON_Y && k!=K_F2 && k!=K_BUTTON_X)return false;
    if(!guideMenu()) {guideOpen=false;return false;}
    if(!down)return guideOpen;
    if(!guideOpen){
        if(down!=1)return true;
        return k==K_F2 || k==K_BUTTON_X ? openPadOptions() : openGuidePage();
    }
    bool toggle=(k==K_F1 || k==K_BUTTON_Y) && down==1;
    if(k==K_MOUSE1) {
        int x,y;
        if(BO1_PointerAtClick(x,y)){
            float scale=float(ScrPlace_HiResGetScale());
            const auto place=NexoFit::canvas(scrPlaceFull);
            float u=float(ScrPlace_ApplyXinverse(&place,x/scale,2));
            float v=float(ScrPlace_ApplyYinverse(&place,y/scale,2));
            if(guideOpen && u>=-276 && u<276 && v>=-151 && v< -126){
                guideIndex=firstPage[int((u+276)/138)];guideMore=guideSaveError=false;
                return true;
            }
            if(guideOpen && v>=83 && v<=103 && u>=-124 && u<=124 && motionState(guidePort)>=0)k=K_F5;
            else if(guideOpen && v>=GuideHud::top)k=GuideHud::hit(u,v);
            else if(guideOpen && v>132 && u>=-276 && u<276){
                if(u<-150)k=K_LEFTARROW;
                else if(u>150)k=K_RIGHTARROW;
                else if(u<0 && fronts[guideIndex].family>=SwitchPro)k=K_F2;
                else toggle=true;
            }
        }
    }
    if(toggle || k==K_ESCAPE || k==K_BUTTON_B || k==K_MOUSE2)guideOpen=false;
    else if(k==K_F5 || k==K_BUTTON_RSTICK){
        if(down==1 && guideTarget(previewPort(host())) && guideIndex==guideSource)toggleMotion(guidePort);
    }
    else if(k==K_F2 || k==K_BUTTON_X){
        if(down==1 && fronts[guideIndex].family>=SwitchPro)guideMore=!guideMore;
    }else if(k==K_ENTER || k==K_KP_ENTER || k==K_BUTTON_A ||
             k==K_F3 || k==K_F4 || k==K_BUTTON_LTRIG || k==K_BUTTON_RTRIG){
        if(down==1)applyHud(k==K_F4 || k==K_BUTTON_RTRIG);
    }
    else if(k==K_BUTTON_LSHLDR || k==K_UPARROW || k==K_DPAD_UP || k==K_APAD_UP){guideIndex=firstPage[(currentBrand()+3)%4];guideMore=guideSaveError=false;}
    else if(k==K_BUTTON_RSHLDR || k==K_DOWNARROW || k==K_DPAD_DOWN || k==K_APAD_DOWN || k==K_TAB){guideIndex=firstPage[(currentBrand()+1)%4];guideMore=guideSaveError=false;}
    else if(k==K_LEFTARROW || k==K_APAD_LEFT || k==K_DPAD_LEFT || k==K_MWHEELUP)nextGuidePage(-1);
    else if(k==K_RIGHTARROW || k==K_APAD_RIGHT || k==K_DPAD_RIGHT || k==K_MWHEELDOWN)nextGuidePage(1);
    return true;
}
static const char *actionTitle(const char *cmd) {
    if(!cmd || !*cmd)return LocalLanguage::menu("Unassigned");
    static constexpr const char *titles[][2]={
        {"+gostand","Jump"},{"+stance","Stance"},{"+usereload","Use / Reload"},
        {"weapnext","Switch"},{"+scores","Scores"},{"togglemenu","Menu"},
        {"+smoke","Tactical"},{"+frag","Equipment"},{"+speed_throw","Aim"},
        {"+toggleads_throw","Toggle aim"},{"+attack","Fire"},{"+breath_sprint","Sprint"},
        {"+melee","Melee"},{"+actionslot 1","Slot 1"},{"+actionslot 2","Slot 2"},
        {"+actionslot 3","Slot 3"},{"+actionslot 4","Slot 4"}};
    for(const auto &s:titles) if(match(cmd,s[0]))return LocalLanguage::menu(s[1]);
    return LocalLanguage::menu("Custom");
}
// Read focus from the native choice, including keyboard and D-pad focus.
// The high-resolution front and the legend are one composition for all pads.
static void inlineDiagram(int source){
    const int index=frontFor(source);
    auto *dc=&UI_GetInfo(0)->uiDC;
    auto *menu=Menu_GetFocused(dc);
    bool sticks=false,keys=false;
    for(int i=0;i<menu->itemCount;++i){
        auto *it=menu->items[i];
        if(!it || it->type!=10 || !it->dvar || !Window_HasFocus(dc->contextIndex,&it->window))continue;
        sticks=Named(it->dvar,"gpad_sticksConfig");
        keys=Named(it->dvar,"gpad_buttonsConfig");
        break;
    }
    frontPicture(index,0,106,sticks||keys?173:184);
    frontCaption(0,184,frontTitle(index,source),.29f);
    if(!sticks && !keys)return;
    const auto model=fronts[index].family;
    for(int side=0;side<2;++side){
        const float x=side?110.f:-253.f;
        if(sticks){
            auto &a=gaGlobs[0].virtualAxes;
            const auto horizontal=side?GPAD_PHYSAXIS_RSTICK_X:GPAD_PHYSAXIS_LSTICK_X;
            const auto vertical=side?GPAD_PHYSAXIS_RSTICK_Y:GPAD_PHYSAXIS_LSTICK_Y;
            const bool move=a[GPAD_VIRTAXIS_FORWARD].physicalAxis==vertical;
            const bool strafe=a[GPAD_VIRTAXIS_SIDE].physicalAxis==horizontal;
            const bool inverted=Dvar_GetBool("input_invertPitch");
            const char *up=inverted?"Look down":"Look up",*down=inverted?"Look up":"Look down";
            char icon[12];buttonLabel(model,side?11:10,icon);
            write(x,78,icon,.39f);
            cellText(x+25,x+142,76,LocalLanguage::menu(side?"RIGHT STICK":"LEFT STICK"),.29f,false,true);
            box(x,83,142,1,.45f,.75f);
            const char *dirs[]={"UP","DOWN","LEFT / RIGHT"};
            const char *desc[]={move?"Forward":up,move?"Back":down,strafe?"Strafe":"Turn"};
            for(int j=0;j<3;++j){
                cellText(x,x+62,104+21.f*j,LocalLanguage::menu(dirs[j]),.24f,false,true);
                cellText(x+67,x+142,104+21.f*j,LocalLanguage::menu(desc[j]),.27f);
            }
        }else{
            constexpr int ids[2][8]={{6,8,10,4,12,13,14,15},{7,9,11,5,3,1,0,2}};
            for(int j=0;j<8;++j){
                const int key=ids[side][j];
                const float y=57.f+j*17.f;
                char icon[12];buttonLabel(model,key,icon);
                write(x,y+2,icon,.34f);
                cellText(x+26,x+142,y,actionTitle(Key_GetBinding(0,buttons[key],0)),.27f);
            }
        }
    }
}
namespace GuideHud {
static void caption(float x,float baseline,float width,const char *s,float scale,bool selected=false){
    cellText(x-width*.5f,x+width*.5f,baseline,s,scale,selected,false,.5f);
}
static void choice(float x,float w,const char *key,const char *text,bool selected){
    box(x,top,w,height,1.f,selected?.94f:.14f);
    caption(x+w*.5f,top+17,w-12,va("%s   %s",key,text),.285f,selected);
}
static void draw(int source,int port){
    box(left,top,manual-left-gap,height,1.f,.105f);
    caption((left+manual-gap)*.5f,top+17,manual-left-12,
            LocalLanguage::menu("BUTTON HUD"),.285f);
    if(source<0){
        box(manual,top,right-manual,height,1.f,.105f);
        caption((manual+right)*.5f,top+17,right-manual-12,
                LocalLanguage::menu("Connect a controller and press a button."),.28f);
        return;
    }
    const int saved=promptPrefs().page[source];
    char apply[12]="Enter",reset[12]="F4";
    if(port==source){label(source,0,apply);label(source,9,reset);}
    choice(manual,automatic-manual-gap,apply,
           guideSaveError?LocalLanguage::menu("Save failed"):
           saved==guideIndex?LocalLanguage::menu("MANUAL"):va("%s   /   %s",LocalLanguage::menu("MANUAL"),LocalLanguage::menu("Use this model")),
           saved==guideIndex && !guideSaveError);
    choice(automatic,right-automatic,reset,LocalLanguage::menu("AUTO"),saved<0);
}
}
static void drawGuide(){
    if(!guideMenu()){guideOpen=false;return;}
    int port=host();
    int source=previewPort(port);
    if(!guideOpen) {
        if(Named(Menu_GetFocused(&UI_GetInfo(0)->uiDC)->window.name,"options_gamepad"))
            inlineDiagram(source);
        return;
    }
    if(!guideTarget(source))guidePageFor(source);
    PanelCanvas fitted;
    const Family guideModel=fronts[guideIndex].family;
    box(-289,-193,578,386,1.f,.045f);
    for(int i=0;i<4;++i){
        const float x=-276.f+i*138.f;
        const bool hot=currentBrand()==i;
        box(x,-151,137,24,1.f,hot?.94f:.105f);
        auto *font=UI_GetFontHandle(&scrPlaceFull,0,.295f);
        if(font)write(x+68.5f-.5f*UI_TextWidth(padBrands[i],0,font,.295f),-134,padBrands[i],.295f,hot);
    }
    box(-276,131,552,1,.48f,.6f);
    cellText(-268,source>=0?-72.f:72.f,-164,LocalLanguage::menu("CONTROLLER LAYOUT"),.47f);
    if(source>=0){
        const char *state=guideIndex!=guideSource?"PREVIEW":promptPrefs().page[source]<0?"AUTO":"MANUAL";
        frontCaption(0,-165,va("%s %d   /   %s",LocalLanguage::menu("PAD"),source+1,LocalLanguage::menu(state)),.255f,false,128.f);
    }
    frontCaption(266,-164,frontTitle(guideIndex,source),.36f,true,186.f);
    if(guideMore && guideModel>=SwitchPro){
        constexpr const char *extras[][8]={
            {"Home","Capture","Left","Right","ZL","ZR","Plus","Minus"},
            {"Left SL","Right SR","Left SR","Right SL","Home","Capture","Menu","Scores"},
            {"GL","GR","GameChat","Home","Capture","Left","Right","Plus"},
            {"Left SL","Right SR","Left SR","Right SL","GameChat","Home","Capture","Menu"},
            {"Home","Power","Left","Right","ZL","ZR","Plus","Minus"},
            {"Home","TV","Power","Left","Right","ZL","ZR","Plus"},
            {"L4","R4","L5","R5","Left click","Right click","Quick access","Steam"},
            {"Left grip","Right grip","Left pad","Right pad","Steam","Left trigger","Right trigger","Stick"},
            {"L4","R4","L5","R5","Left click","Right click","Quick access","Steam"}
        };
        box(-130,-108,260,190,.95f,.09f);
        frontCaption(0,-86,LocalLanguage::menu("HARDWARE KEYS"),.30f,false,245.f);
        for(int i=0;i<8;++i){
            const float x=i%2?6.f:-120.f,y=-54+29.f*(i/2);
            char icon[12];buttonLabel(guideModel,24+i,icon);
            write(x,y,icon,.39f);cellText(x+25,x+114,y-2,LocalLanguage::menu(extras[guideModel-SwitchPro][i]),.264f);
        }
        frontCaption(0,65,LocalLanguage::menu(twinPads(guideModel)?"PAD CLICKS  /  L3 + R3":joyPair(guideModel)?"USE BOTH JOY-CON":"SYSTEM KEYS DEPEND ON DRIVER"),.228f,false,246.f);
    }else frontPicture(guideIndex,0,-11,266);
    if(guideIndex==guideSource && motionState(source)>=0){
        char key[12]="F5";if(port>=0)label(port,11,key);
        frontCaption(0,99,va("%s   %s   /   %s",key,LocalLanguage::menu("GYRO ON LEFT TRIGGER"),LocalLanguage::menu(motionState(source)?"ON":"OFF")),.25f,false,264.f);
    }
    if(guideModel>=SwitchPro){
        const int count=rearKeys(guideModel);
        if(count){
            for(int j=0;j<count;++j){
                const float x=(j-count*.5f)*125.f;
                char icon[12];buttonLabel(guideModel,24+j,icon);
                write(x,119,icon,.385f);
                cellText(x+26,x+120,117,actionTitle(Key_GetBinding(0,buttons[rearAlias[j]],0)),.275f,false,true);
            }
        }else{
            const char *hint=guideModel==WiiUGamePad ? "GAMEPAD ADAPTER REQUIRED" : "B  /  SELECT       A  /  BACK";
            frontCaption(0,117,LocalLanguage::menu(hint),.26f);
        }
    }
    if(fronts[guideIndex].chart==5){
        // The rear and Fn buttons belong to the hardware profile. They
        // aren't game bindings, so keep them out of the gameplay legend.
        const int ids[]={62,64,66,68};
        for(int i=0;i<4;++i){
            char icon[12];encode(24+ids[i],icon);
            write(-50.f+28.f*i,123,icon,.42f);
        }
    }
    static constexpr int order[]={6,8,10,4,12,13,14,15, 7,9,11,5,3,1,0,2};
    for(int i=0;i<16;i++){
        int j=order[i];
        float y=-98.f+26.f*(i%8),x=i<8?-273.f:149.f;
        char icon[12]{};
        buttonLabel(guideModel,j,icon);
        write(x,y,icon,.43f);
        cellText(x+29,x+128,y-2,actionTitle(Key_GetBinding(0,buttons[j],0)),.31f);
    }
    constexpr float navScale=.30f,navBaseline=154.f,edge=265.f;
    if(auto *font=UI_GetFontHandle(&scrPlaceFull,0,navScale)){
        const char *earlier=LocalLanguage::menu("Previous"),*later=LocalLanguage::menu("Next");
        char prev[192],next[192];
        snprintf(prev,sizeof prev,"%s",earlier);
        snprintf(next,sizeof next,"%s",later);
        float inset=0.f;
        if(port>=0){
            // Retain the actual D-pad prompts on the active controller.
            char l[12],r[12];label(port,14,l);label(port,15,r);
            snprintf(prev,sizeof prev,"%s   %s",l,earlier);
            snprintf(next,sizeof next,"%s   %s",later,r);
        }else{
            const float color[]={1,1,1,1};
            inset=float(UI_TextHeight(font,navScale));
            NexoArrows::pair(-edge+inset,edge-inset,navBaseline-inset*.5f,inset,color);
        }
        cellText(-edge+inset,-152,navBaseline,prev,navScale);
        cellText(152,edge-inset,navBaseline,next,navScale,false,false,1.f);
    }
    char back[12]="Esc",more[12]="F2";
    if(port>=0){label(port,1,back);label(port,2,more);}
    const bool extras=guideModel>=SwitchPro;
    GuideHud::caption(extras?75.f:0.f,navBaseline,142,va("%s   %s",back,LocalLanguage::menu("Close")),navScale);
    if(extras){
        const char *action=LocalLanguage::menu(guideMore?"Front view":"Extra buttons");
        GuideHud::caption(-75,navBaseline,142,va("%s   %s",more,action),navScale);
    }
    GuideHud::draw(source,port);
}

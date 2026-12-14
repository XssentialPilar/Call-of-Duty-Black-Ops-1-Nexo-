// Native settings panel. Control names are read from the current bindings.
Material *chartTicket(Material *white,int model);
struct FrontView { Family family; int chart; const char *title; };
static constexpr FrontView fronts[]={
    {Xbox,0,"XBOX 360"}, {Xbox,6,"XBOX ONE"}, {Xbox,7,"XBOX SERIES"},
    {DS3,1,"DUALSHOCK 3"}, {DS4,2,"DUALSHOCK 4"}, {DS4,8,"DUALSHOCK 4 V2"},
    {DualSense,3,"DUALSENSE"}, {DualSense,5,"DUALSENSE EDGE"}
};
static constexpr int pageCount=int(sizeof fronts/sizeof fronts[0]);
static bool guideOpen=false;
static int guideIndex=0,guidePort=-1,guideSource=-1;
static int frontFor(int port) {
    if(port<0)return 0;
    const Family type=family(port);
    const char *model=modelName(port);
    if(type==DS3)return 3;
    if(type==DS4)return Named(model,"DualShock 4 V2")?5:4;
    if(type==DualSense)return Named(model,"DualSense Edge")?7:6;
    if(Named(model,"Xbox Series"))return 2;
    return Named(model,"Xbox One")?1:0;
}
// A click on Settings can switch the input to mouse before we draw.
// Remember only a still-connected controller. Never reassign a locked seat.
static int previewPort(int port) {
    if(port>=0)lastPhysicalPad=port;
    if(port>=0 || room.active || CL_SplitScreenSessionRequested())return port;
    if(lastPhysicalPad>=0 && GPad_IsActive(lastPhysicalPad))return lastPhysicalPad;
    lastPhysicalPad=-1;
    for(int i=0;i<4;++i)if(GPad_IsActive(i))return i;
    return -1;
}
static void guidePageFor(int port) {
    guidePort=port;
    guideIndex=guideSource=frontFor(port);
}
static void nextGuidePage(int direction) {
    guideIndex=(guideIndex+direction+pageCount)%pageCount;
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
    if(port>=0 && index==frontFor(port)){
        const auto *name=modelName(port);
        if(Named(name,"DS4 Adapter"))return "DUALSHOCK 4  /  USB";
        if(Named(name,"Classic PS"))return "CLASSIC PS";
        if(Named(name,"Controller") && index==0)return "STANDARD LAYOUT";
    }
    return fronts[index].title;
}
static void frontCaption(float x,float y,const char *title,float scale,bool right=false){
    auto *font=UI_GetFontHandle(&scrPlaceFull,0,scale);
    if(!font)return;
    float width=float(UI_TextWidth(title,0,font,scale));
    write(x-(right?width:width*.5f),y,title,scale,false,true);
}
static bool guideMenu() {
    auto *m=Menu_GetFocused(&UI_GetInfo(0)->uiDC);
    if(!m || !m->window.name || Display_KeyBindPending())return false;
    return Named(m->window.name,"options_new_pc") || Named(m->window.name,"options_controls_new_pc") ||
           Named(m->window.name,"options_game") || Named(m->window.name,"options_gamepad");
}
static bool openPadOptions(){
    UiContext *dc=&UI_GetInfo(0)->uiDC;
    auto *pad=Menus_FindByName(dc,"options_gamepad");
    if(!pad){ BO1_Trace("options_gamepad missing");return false; }
    ensureBindings();
    return Menus_OpenByName(0,dc,"options_gamepad")!=0;
}
static bool guideKey(int k,int down){
    if(!guideOpen && k!=K_F1 && k!=K_BUTTON_Y && k!=K_F2 && k!=K_BUTTON_X && k!=K_MOUSE1)return false;
    if(!guideMenu()) {guideOpen=false;return false;}
    if(!down)return guideOpen;
    if(!guideOpen && (k==K_F2 || k==K_BUTTON_X))return openPadOptions();
    bool toggle=k==K_F1 || k==K_BUTTON_Y;
    if(k==K_MOUSE1) {
        int x,y;
        if(BO1_PointerAtClick(x,y)){
            float scale=float(ScrPlace_HiResGetScale());
            float u=float(ScrPlace_ApplyXinverse(&scrPlaceFull,x/scale,2));
            float v=float(ScrPlace_ApplyYinverse(&scrPlaceFull,y/scale,2));
            if(!guideOpen && u>6 && u<118 && v>-187 && v<-160)return openPadOptions();
            toggle=u>122 && u<274 && v>-187 && v<-160;
            if(guideOpen && v>135 && v<174){
                if(u<-120)k=K_LEFTARROW;
                else if(u>120)k=K_RIGHTARROW;
                else toggle=true;
            }
        }
    }
    if(!guideOpen){
        if(!toggle)return false;
        ensureBindings();
        guidePageFor(previewPort(host()));
        guideOpen=true;
    } else if(toggle || k==K_ESCAPE || k==K_BUTTON_B || k==K_MOUSE2)guideOpen=false;
    else if(k==K_LEFTARROW || k==K_APAD_LEFT || k==K_DPAD_LEFT || k==K_MWHEELUP)nextGuidePage(-1);
    else if(k==K_RIGHTARROW || k==K_APAD_RIGHT || k==K_DPAD_RIGHT || k==K_MWHEELDOWN)nextGuidePage(1);
    return true;
}
static const char *actionTitle(const char *cmd) {
    if(!cmd || !*cmd)return "Unassigned";
    static constexpr const char *titles[][2]={
        {"+gostand","Jump"},{"+stance","Stance"},{"+usereload","Use / Reload"},
        {"weapnext","Switch"},{"+scores","Scores"},{"togglemenu","Menu"},
        {"+smoke","Tactical"},{"+frag","Equipment"},{"+speed_throw","Aim"},
        {"+toggleads_throw","Toggle aim"},{"+attack","Fire"},{"+breath_sprint","Sprint"},
        {"+melee","Melee"},{"+actionslot 1","Slot 1"},{"+actionslot 2","Slot 2"},
        {"+actionslot 3","Slot 3"},{"+actionslot 4","Slot 4"}};
    for(const auto &s:titles) if(match(cmd,s[0]))return s[1];
    return "Custom";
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
            write(x+25,76,side?"RIGHT STICK":"LEFT STICK",.29f,false,true);
            box(x,83,142,1,.45f,.75f);
            const char *dirs[]={"UP","DOWN","LEFT / RIGHT"};
            const char *desc[]={move?"Forward":up,move?"Back":down,strafe?"Strafe":"Turn"};
            for(int j=0;j<3;++j){
                write(x,104+21.f*j,dirs[j],.24f,false,true);
                write(x+65,104+21.f*j,desc[j],.27f);
            }
        }else{
            constexpr int ids[2][8]={{8,6,10,4,12,13,14,15},{9,7,11,5,3,1,0,2}};
            for(int j=0;j<8;++j){
                const int key=ids[side][j];
                const float y=57.f+j*17.f;
                char icon[12];buttonLabel(model,key,icon);
                write(x,y+2,icon,.34f);
                write(x+26,y,actionTitle(Key_GetBinding(0,buttons[key],0)),.27f);
            }
        }
    }
}
static void drawGuide(){
    if(!guideMenu()){guideOpen=false;return;}
    int port=host();
    int source=previewPort(port);
    if(!guideOpen) {
        char key[16]="F1",hint[80];
        if(port>=0)label(port,3,key);
        snprintf(hint,sizeof hint,"%s   CONTROLLER LAYOUT",key);
        box(122,-187,152,23,.48f);
        write(131,-171,hint,.29f);
        if(!Named(Menu_GetFocused(&UI_GetInfo(0)->uiDC)->window.name,"options_gamepad")){
            strcpy_s(key,"F2");if(port>=0)label(port,2,key);
            snprintf(hint,sizeof hint,"%s   GAMEPAD",key);
            box(6,-187,112,23,.48f);
            write(16,-171,hint,.29f);
        } else {
            inlineDiagram(source);
        }
        return;
    }
    if(source!=guidePort || guideSource!=frontFor(source))guidePageFor(source);
    const Family guideModel=fronts[guideIndex].family;
    box(-289,-193,578,386,1.f,.045f);
    box(-276,-144,552,1,.48f,.6f);
    box(-276,131,552,1,.48f,.6f);
    write(-268,-158,"CONTROLLER LAYOUT",.47f);
    frontCaption(266,-158,frontTitle(guideIndex,source),.36f,true);
    frontPicture(guideIndex,0,-9,255);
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
        float y=-114.f+31.f*(i%8),x=i<8?-273.f:146.f;
        char icon[12]{};
        buttonLabel(guideModel,j,icon);
        write(x,y,icon,.45f);
        write(x+30,y-2,actionTitle(Key_GetBinding(0,buttons[j],0)),.31f);
    }
    char prev[48]="<   Previous",next[48]="Next   >";
    if(port>=0) {
        char l[12],r[12];label(port,14,l);label(port,15,r);
        snprintf(prev,sizeof prev,"%s   Previous",l);
        snprintf(next,sizeof next,"Next   %s",r);
    }
    write(-265,161,prev,.30f);
    write(198,161,next,.30f);
    char back[12]="Esc",s[36];
    if(port>=0)label(port,1,back);
    snprintf(s,sizeof s,"%s   Back",back);
    write(-27,161,s,.30f);
}

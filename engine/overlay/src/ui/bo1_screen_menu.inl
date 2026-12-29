// One selector per pause context. Never send a guest's settings key to P1.
namespace MonitorMenu {
struct Picker { bool open=false,audio=false; int cursor=0,first=0; unsigned generation=0; };
static Picker state[4];
// In pause, Credits and Defaults vary by mode. Follow the last visible
// settings button using the same origin for hit testing and drawing.
static float firstMonitorRow(){
    float y=-39.f;
    auto *menu=Menu_GetFocused(&UI_GetInfo(0)->uiDC);
    if(menu)for(int i=0;i<menu->itemCount;++i){
        auto *it=menu->items[i];
        if(!it || it->type!=3)continue;
        const auto &r=it->window.rectClient;
        if(r.x+r.w<0 && r.w==170 && r.h==17 && r.horzAlign==2 && r.vertAlign==2 &&
           r.y>=-58 && r.y<=18 && Item_IsVisible(0,0,it))y=(std::max)(y,r.y+r.h+2.f);
    }
    return y;
}
static float footer(int n){return -105.f+45.f*(std::max)(1,(std::min)(n,5));}
static const rectDef_s *soundRow(){
    auto *m=Menu_GetFocused(&UI_GetInfo(0)->uiDC);
    if(m && Named(m->window.name,"options_sound"))for(int i=m->itemCount-1;i>=0;--i){
        auto *it=m->items[i];
        if(it && Named(it->dvar,"ui_sd_xa2_device_name"))return &it->window.rectClient;
    }
    return nullptr;
}
static bool settings(int k) {
    if(!paused(k))return false;
    auto *top=Menu_GetFocused(&UI_GetInfo(0)->uiDC);
    return top && (Named(top->window.name,"options_new_pc") || Named(top->window.name,"options_sound"));
}
static int optionsCount(const Picker &s){return s.audio?PlayerAudio::count():PlayerDisplay::count();}
static int active(const Picker &s,int k){return s.audio?PlayerAudio::current(k):PlayerDisplay::current(k);}
static void sync(int k) {
    auto &s=state[k];
    const unsigned generation=s.audio?PlayerAudio::revision():PlayerDisplay::revision();
    if(s.generation!=generation){
        s.generation=generation;
        s.cursor=(std::max)(0,active(s,k));s.first=0;
    }
    s.first=(std::max)(s.cursor-4,(std::min)(s.cursor,s.first));
}
static bool input(int k,unsigned edge) {
    auto &s=state[k];
    if(!settings(k)){s={};return false;}
    if(edge&(64|128)){
        const bool audio=(edge&128)!=0;
        s.open=!s.open || audio!=s.audio;
        s.audio=audio;
        if(s.open){
            if(audio)PlayerAudio::scan();else PlayerDisplay::scan();
            s.generation=0;s.cursor=s.first=0;sync(k);
        }
        return true;
    }
    if(!s.open)return false;
    sync(k);
    const int n=optionsCount(s);
    if(edge&2)s.open=false;
    else if(n>0){
        if(edge&1){
            if(s.audio)PlayerAudio::choose(k,s.cursor);else PlayerDisplay::choose(k,s.cursor);
            if(N4_BackgroundTest())BO1_Trace(va("Choose %s J%d index=%d",s.audio?"audio":"display",k+1,s.cursor));
        } else if(s.audio && (edge&48)){
            PlayerAudio::adjust(k,(edge&16)?-1:1);
        } else if(edge&(4|16))s.cursor=(s.cursor+n-1)%n;
        else if(edge&(8|32))s.cursor=(s.cursor+1)%n;
    }
    sync(k);return true;
}
static bool hostKey(int key,int down) {
    auto &s=state[0];
    if(!settings(0)){s={};return false;}
    if(!down)return s.open;
    if(key==K_F4 || key==K_BUTTON_LSHLDR){if(down==1)input(0,128);return true;}
    if(key==K_F3 || key==K_BUTTON_RSHLDR){if(down==1)input(0,64);return true;}
    if(key==K_MOUSE1){
        int x,y;
        if(!BO1_PointerAtClick(x,y))return s.open;
        const float scale=float(ScrPlace_HiResGetScale());
        const float u=float(ScrPlace_ApplyXinverse(&scrPlaceView[0],x/scale,2));
        const float v=float(ScrPlace_ApplyYinverse(&scrPlaceView[0],y/scale,2));
        if(!s.open){
            if(auto *r=soundRow())
                if(u>=r->x && u<r->x+r->w && v>=r->y && v<r->y+r->h)return input(0,128);
            if(u< -266 || u>=-96)return false;
            const float rowTop=firstMonitorRow();
            if(v>=rowTop && v<rowTop+17)return input(0,64);
            return v>=rowTop+19 && v<rowTop+36 && input(0,128);
        }
        sync(0);
        const float end=footer(optionsCount(s));
        const float localY=v-(121.f-end)*.5f;
        if(localY>=-105 && localY<end && u>=-252 && u<252){
            const int i=s.first+int((localY+105)/45);
            if(i<optionsCount(s)){s.cursor=i;input(0,1);}
        }
        if(s.audio && localY>=end+4 && localY<end+31 && u>=72 && u<=252)
            input(0,u<162?16:32);
        if(localY>=end+32 && localY<=end+67 && u>=-252 && u<252)input(0,2);
        return true;
    }
    if(!s.open)return false;
    if(key==K_ESCAPE || key==K_MOUSE2 || key==K_BUTTON_B)input(0,2);
    else if(key==K_ENTER || key==K_BUTTON_A)input(0,1);
    else if(key==K_LEFTARROW || key==K_DPAD_LEFT || key==K_APAD_LEFT)input(0,16);
    else if(key==K_RIGHTARROW || key==K_DPAD_RIGHT || key==K_APAD_RIGHT)input(0,32);
    else if(key==K_UPARROW || key==K_DPAD_UP || key==K_APAD_UP || key==K_MWHEELUP)input(0,4);
    else if(key==K_DOWNARROW || key==K_DPAD_DOWN || key==K_APAD_DOWN || key==K_MWHEELDOWN)input(0,8);
    return true;
}
static void draw(int k) {
    auto &s=state[k];
    if(!settings(k)){s={};return;}
    const ScreenPlacement previous=scrPlaceFull;
    scrPlaceFull=scrPlaceView[0];
    const bool es=LocalLanguage::spanish();
    const int pad=N4_Port(k);
    char sound[16]="F4",more[16]="F3",ok[16]="Enter",back[16]="Esc",line[192];
    if(pad>=0){label(pad,6,sound);label(pad,7,more);label(pad,0,ok);label(pad,1,back);}
    const char *audioTitle=LocalLanguage::caption("PLAYER AUDIO","AUDIO DEL JUGADOR");
    if(!s.open){
        const float rowTop=firstMonitorRow();
        box(-266,rowTop,170,17,.33f);
        write(-263,rowTop+12.5f,more,.30f,false,true);
        write(-239,rowTop+12.5f,LocalLanguage::caption("PLAYER DISPLAY","PANTALLA DEL JUGADOR"),es?.265f:.30f);
        box(-266,rowTop+19,170,17,.33f);
        write(-263,rowTop+31.5f,sound,.30f,false,true);
        write(-239,rowTop+31.5f,audioTitle,es?.265f:.30f);
        if(auto *r=soundRow()){
            box(r->x,r->y,r->w,r->h,.43f);
            snprintf(line,sizeof line,"%s   %s   /   %c%d",sound,audioTitle,es?'J':'P',k+1);
            write(r->x+6,r->y+12.5f,line,.29f,false,true);
            const int device=PlayerAudio::current(k);
            const char *name=PlayerAudio::pending(k)?(LocalLanguage::caption("Connecting...","Conectando...")):
                device>=0 && device<PlayerAudio::count()?PlayerAudio::item(device).name:"--";
            snprintf(line,sizeof line,"%.46s   %d%%",name,PlayerAudio::level(k));
            write(r->x+6,r->y+29.f,line,.26f);
        }
        scrPlaceFull=previous;return;
    }
    sync(k);
    const int n=optionsCount(s);
    const float end=footer(n);
    const float w=scrPlaceFull.realViewportSize[0]*scrPlaceFull.scaleRealToVirtual[0];
    const float h=scrPlaceFull.realViewportSize[1]*scrPlaceFull.scaleRealToVirtual[1];
    box(-w*.5f,-h*.5f,w,h,.97f,.024f);
    const float dy=(121.f-end)*.5f;
    box(-285,dy-193,570,265+end,1.f,.065f);
    box(-285,dy-193,570,52,1.f,.115f);
    write(-253,dy-158,s.audio?audioTitle:LocalLanguage::caption("PLAYER DISPLAY","PANTALLA DEL JUGADOR"),.48f);
    snprintf(line,sizeof line,"%c%d    /    %d",es?'J':'P',k+1,N4_Count());
    write(178,dy-159,line,.38f,false,true);
    snprintf(line,sizeof line,s.audio?(LocalLanguage::caption("AUDIO OUTPUTS     %d","SALIDAS DE AUDIO     %d")):LocalLanguage::caption("AVAILABLE DISPLAYS     %d","PANTALLAS DISPONIBLES     %d"),n);
    write(-251,dy-116,line,.28f,false,true);
    for(int i=s.first;i<n && i<s.first+5;++i){
        const bool selected=i==s.cursor;
        const float y=dy-105.f+45.f*(i-s.first);
        box(-252,y,504,43,selected?1.f:.95f,selected?.97f:(i%2?.16f:.12f));
        if(s.audio){
            const auto &d=PlayerAudio::item(i);
            snprintf(line,sizeof line,"%d    %.48s",i+1,d.name);
            write(-241,y+18,line,.30f,selected);
            write(-241,y+35,d.primary?(LocalLanguage::caption("Windows default","Predeterminada de Windows")):
                (LocalLanguage::caption("Stereo output","Salida estereo")),.26f,selected);
        }else{
            const auto &d=PlayerDisplay::screen(i);
            snprintf(line,sizeof line,"%d    %.34s",d.number,d.name);
            write(-241,y+18,line,.34f,selected);
            snprintf(line,sizeof line,"%d x %d    %s%s",d.width,d.height,
                es && !strcmp(d.port,"Internal")?"Interna":d.port,
                d.main?(LocalLanguage::caption("    /    Primary","    /    Principal")):"");
            write(-241,y+35,line,.26f,selected);
        }
        char who[56]="";
        for(int p=0;p<N4_Count();++p)if(active(s,p)==i){
            char token[9];snprintf(token,sizeof token,"%c%d  ",es?'J':'P',p+1);strcat_s(who,token);
        }
        write(109,y+18,who,.31f,selected,!selected);
        if(i==active(s,k))write(109,y+35,s.audio && PlayerAudio::pending(k)?"...":LocalLanguage::caption("CURRENT","EN USO"),.26f,selected,!selected);
    }
    if(s.audio){
        const bool failed=PlayerAudio::error(k);
        const char *hint=!n?(LocalLanguage::caption("No outputs available.","No hay salidas disponibles.")):
            failed?(LocalLanguage::caption("Output unavailable. Using default audio.","Salida no disponible. Se usa la principal.")):
            PlayerAudio::pending(k)?(LocalLanguage::caption("Connecting...","Conectando...")):
            (LocalLanguage::caption("Current output volume","Volumen de la salida en uso"));
        write(-243,dy+end+20,hint,.28f,false,failed);
        if(n){
            box(72,dy+end+4,180,26,.85f,.16f);
            const float gold[]={1.f,.72f,.28f,1.f};
            snprintf(line,sizeof line,"%d%%",PlayerAudio::level(k));
            // Center on the same point used by hostKey to split decrease/increase.
            NexoArrows::value(162,dy+end+22,line,180,.32f,gold,true);
        }
    }else if(PlayerDisplay::error())write(-243,dy+end+20,LocalLanguage::caption("Display unavailable. View restored.","Salida no disponible. Vista restaurada."),.29f,false,true);
    else if(n==1)write(-243,dy+end+20,LocalLanguage::caption("For another screen, choose Extend in Windows (Win + P).","Para usar otra pantalla, elige Extender en Windows (Win + P)."),.29f);
    else write(-243,dy+end+20,LocalLanguage::caption("Players on the same display share its space.","Los jugadores de cada pantalla comparten su espacio."),.29f);
    snprintf(line,sizeof line,"%s  %s      %s  %s",ok,LocalLanguage::caption("Select","Elegir"),back,LocalLanguage::caption("Back","Volver"));
    write(-243,dy+end+52,line,.34f);
    snprintf(line,sizeof line,"%d / %d",n?s.cursor+1:0,n);write(195,dy+end+52,line,.32f);
    scrPlaceFull=previous;
}
}

// Shared 480-line coordinates for the Zombies menu, mouse targets and roster.
// Keep the native level picker, live backdrop and selected map material.
static constexpr float zmLeft=-84.f, zmButtonX=zmLeft-180.5f, zmFirst=-167.f;
static constexpr float zmCardX=-284.f, zmCardY=21.f, zmCardW=202.f, zmCardH=135.f;
static float zmRight() {
    const float half=scrPlaceFull.realViewportSize[0]*scrPlaceFull.scaleRealToVirtual[0]*.5f;
    return (std::min)(380.f,half-12.f);
}
static void zmText(float x,float baseline,const char *text,float scale,float limit,
                   bool right=false,int face=0,bool dark=false,float alpha=1.f) {
    auto *font=UI_GetFontHandle(&scrPlaceFull,face,scale);
    if(!text || !*text || !font)return;
    int w=UI_TextWidth(text,256,font,scale);
    if(w>limit) {
        scale*=limit/w;
        w=UI_TextWidth(text,256,font,scale);
    }
    const float tone=dark ? 0.f : 1.f;
    const float color[]={tone,tone,tone,alpha};
    UI_DrawText(&scrPlaceFull,const_cast<char*>(text),256,font,right?x-w:x,baseline,
                2,2,scale,color,0);
}
static void zmFrame(float right) {
    // The room sits above the live background. Leave the centre transparent.
    const float wash[]={.67f,.086f,.012f,.032f};
    UI_FillRect(&scrPlaceFull,0,0,640,480,4,4,wash);
    for(float x : {zmLeft,right}) {
        const float sign=x==zmLeft ? 1.f : -1.f;
        box(x,-183,1,365,.105f,1);
        box(x,-195,3,12,.29f,1);
        box(x+(sign>0 ? 3.f : -9.f),-195,9,3,.29f,1);
    }
    for(int k=0;k<15;++k)
        box(zmLeft+1,167.f+k,right-zmLeft-1,1,.11f+.14f*std::fabs(k-7.f)/7.f);
}
static void roster() {
    using namespace LobbyMetrics;
    char line[160],icon[12]{};
    const float x=listX(zmRight()), top=-183.f;
    snprintf(line,sizeof line,"%d player(s) in party.",room.count);
    zmText(x,top-.9f,line,.261f,235);
    int open=0;
    for(int i=0;i<4;++i) {
        const float y=rowY(top,i);
        const float centerY=y+rowHeight*.5f;
        const char *text=nullptr;
        if(i<room.count) {
            text=connected(room.ports[i]) ? records::names[records::chosen[i]]
                                          : UI_SafeTranslateString("OPENBLOPS_LOCAL_RECONNECT");
        } else {
            while(open<4 && (room.seat(open)>=0 || !connected(open))) ++open;
            if(open<4) {
                label(open++,0,icon);
                snprintf(line,sizeof line,"Press %s To Play",icon);
                text=line;
            } else if(i==room.count) text=UI_SafeTranslateString("OPENBLOPS_LOCAL_CONNECT");
            else break;
        }
        // Alternate warm, translucent grey strips on both occupied and open rows.
        const float deep[]={.39f,.365f,.355f,.40f};
        const float pale[]={.73f,.68f,.655f,.28f};
        UI_FillRect(&scrPlaceFull,x,y,listWidth,rowHeight,2,2,i%2 ? pale : deep);
        drawSeatBadge(i,x,centerY);
        zmText(x+nameInset,nameY(centerY,nameScale),text,nameScale,nameWidth);
    }
    if(room.needPad)write(x,rowY(top,5),"Connect players before starting",.28f,false,true);
    snprintf(line,sizeof line,"%d/4 %s",room.count,UI_SafeTranslateString("OPENBLOPS_LOCAL_PLAYERS"));
    zmText(x+listWidth,158,line,.262f,235,true);
}

static void zmCard() {
    const float white[]={1,1,1,1};
    if(room.previewImage)
        UI_DrawHandlePic(&scrPlaceFull,zmCardX,zmCardY,zmCardW,zmCardH,2,2,white,room.previewImage);
    // Keep the existing left-aligned two-line caption and amber mode label.
    box(zmCardX,zmCardY+85,zmCardW,50,.69f);
    auto *title=UI_GetMapDisplayName(room.map);
    zmText(zmCardX+9,zmCardY+107,title && *title ? title : room.map,.34f,182);
    write(zmCardX+9,zmCardY+126,"ZOMBIES",.245f,false,true);
}
static bool soloSupported() { return !Named(room.map,"zombietron"); }
static void soloInfo(){
    const float x=LobbyMetrics::listX(zmRight());
    const int n=soloSupported() && aiEnabled?allies:0;
    if(options){
        const char *details[]={
            "Fight alongside AI teammates.",
            "Choose up to three survivors.",
            "Set reaction speed and tactics."
        };
        box(x,-183,LobbyMetrics::listWidth,45,.32f);
        write(x+8,-166,"SOLO",.26f,false,true);
        zmText(x+8,-146,room.focus && !aiEnabled?"Enable survivors to change this option.":details[room.focus],.283f,LobbyMetrics::listWidth-16);
        zmText(x+LobbyMetrics::listWidth,158,va("%d/4",n+1),.262f,235,true);
        return;
    }
    zmText(x,-184.f,"SURVIVORS",.29f,212);
    for(int i=0;i<=n;++i){
        const float y=LobbyMetrics::rowY(-183.f,i);
        box(x,y,LobbyMetrics::listWidth,LobbyMetrics::rowHeight,i%2?.15f:.28f);
        zmText(x+12,y+13,i?"AI Survivor":records::names[records::chosen[0]],.26f,148);
        if(i)zmText(x+LobbyMetrics::listWidth-10,y+13,va("%d",i),.26f,32,true);
    }
    zmText(x+LobbyMetrics::listWidth,158,va("%d/4",n+1),.262f,235,true);
    if(!soloSupported())zmText(x,-72,"Solo only",.29f,205);
}
static void zmControls() {
    using namespace LobbyMetrics;
    zmFrame(zmRight());
    zmText(zmLeft-9,-170,options?"AI SURVIVORS":solo?"SOLO":"SPLIT SCREEN",.65f,171,true,6);
    char icon[12]{};
    int port=room.ports[0];
    if(port>=0)label(port,0,icon);
    for(int k=0;k<(solo?3:2);++k) {
        const float y=zmFirst+actionStep*k;
        const bool selected=room.focus==k;
        if(selected) {
            box(zmButtonX,y,zmLeft-zmButtonX,actionHeight,1,1);
            if(port>=0 && (!options || k==0 || aiEnabled))write(zmButtonX+promptInset,y+promptBaseline,icon,promptScale);
        }
        if(options){
            const char *labels[]={"RECRUIT","REGULAR","HARDENED","VETERAN"};
            const char *titles[]={"BOTS","COUNT","SKILL"};
            const char *value=k==0?(aiEnabled?"ON":"OFF"):k==1?va("%d",allies):labels[training];
            const float alpha=(k && !aiEnabled)?.52f:1.f;
            zmText(zmButtonX+actionInset,y+actionBaseline,titles[k],actionScale,60,false,0,selected,alpha);
            zmText(zmLeft-5,y+actionBaseline,va("<  %s  >",value),actionScale,93,true,0,selected,alpha);
        }else{
            const char *line=k==2?"AI SURVIVORS":k?UI_SafeTranslateString("OPENBLOPS_CHANGE_MAP"):"START MATCH";
            zmText(zmButtonX+actionInset,y+actionBaseline,line,actionScale,161,false,0,selected,k==2 && !soloSupported()?.45f:1.f);
        }
    }
    zmCard();
    if(port>=0)label(port,1,icon);
    char back[80];
    snprintf(back,sizeof back,"%s  Back",port<0 ? "Esc" : icon);
    write(zmButtonX,210,back,.315f);
}
static int hit(float x,float y) {
    if(x>=zmButtonX && x<zmLeft) {
        mouseMinus=x>=zmLeft-98 && x<zmLeft-21;
        for(int k=0;k<(solo?3:2);++k) {
            const float top=zmFirst+k*LobbyMetrics::actionStep;
            if(y>=top && y<top+LobbyMetrics::actionHeight)return k;
        }
        if(y>=193 && y<=214 && x<zmButtonX+85)return 4;
    }
    if(!options && x>=zmCardX && x<zmCardX+zmCardW && y>=zmCardY && y<zmCardY+zmCardH)return 1;
    return -1;
}

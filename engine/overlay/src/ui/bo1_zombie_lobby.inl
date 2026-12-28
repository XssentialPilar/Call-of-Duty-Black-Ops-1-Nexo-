// Shared 480-line coordinates for the Zombies menu, mouse targets and roster.
// Keep the native level picker, live backdrop and selected map material.
// Preserve ordinary split and solo geometry. LAN uses the wider private-match column.
static float zmSeam(){
    const float half=scrPlaceFull.realViewportSize[0]*scrPlaceFull.scaleRealToVirtual[0]*.5f;
    return room.lan?(std::max)(-124.f,211.f-half):-84.f;
}
static constexpr float zmFirst=-169.f;
static float zmCardLeft(){return room.lan?zmSeam()-192.f:-278.f;}
static constexpr float zmCardY=46.f, zmCardW=181.f, zmCardH=135.f;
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
    const float zmLeft=zmSeam();
    const float wash[]={.74f,.18f,.044f,room.lan?.097f:.032f};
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
    if(!room.lan)zmText(x,top-.9f,line,.261f,235);
    const int total=room.count+waitingPlayers();
    int open=0;
    for(int i=0;i<4;++i) {
        const float y=rowY(top,i);
        const float centerY=y+rowHeight*.5f;
        const char *text=nullptr;
        if(i<room.count) {
            text=connected(room.ports[i]) ? room.display(i)
                                          : UI_SafeTranslateString("OPENBLOPS_LOCAL_RECONNECT");
        } else if(i<total){
            if(NexoLan::Ice::sharedHost())text=visitor(i-room.count);
            else{
                snprintf(line,sizeof line,"%s   (%s)",visitor(i-room.count),NexoLan::Ice::active()?"P2P":"LAN");
                text=line;
            }
        } else {
            while(open<4 && (room.seat(open)>=0 || !connected(open))) ++open;
            if(open<4) {
                label(open++,0,icon);
                snprintf(line,sizeof line,"Press %s To Play",icon);
                text=line;
            } else if(i==total && !NexoLan::Ice::sharedHost()) text=UI_SafeTranslateString("OPENBLOPS_LOCAL_CONNECT");
            else break;
        }
        // Alternate warm, translucent grey strips on both occupied and open rows.
        const float deep[]={.39f,.365f,.355f,.40f};
        const float pale[]={.73f,.68f,.655f,.28f};
        UI_FillRect(&scrPlaceFull,x,y,listWidth,rowHeight,2,2,i%2 ? pale : deep);
        drawSeatBadge(i,x,centerY);
        const float baseline=nameY(centerY,nameScale,true);
        if(NexoLan::Ice::sharedHost() && ((!i && connected(room.ports[0])) || (i>=room.count && i<total))){
            const bool es=Dvar_GetInt("loc_language")==LANGUAGE_SPANISH;
            zmText(x+nameInset,baseline,text,nameScale,nameWidth-65);
            zmText(x+listWidth-7,baseline,i?(es?"EN SALA":"IN LOBBY"):(es?"ANFITRION":"HOST"),.238f,61,true);
        }else if(room.lan && !i && connected(room.ports[0])){
            float scale=nameScale;
            auto *font=UI_GetFontHandle(&scrPlaceFull,0,scale);
            const int width=font?UI_TextWidth(text,256,font,scale):0;
            if(width>nameWidth)scale*=nameWidth/width;
            write(x+nameInset,baseline,text,scale,false,true);
        }else zmText(x+nameInset,baseline,text,nameScale,nameWidth);
    }
    if(room.lan && std::strncmp(room.map,"zombie_",7))
        zmText(x,rowY(top,5),"Choose a co-op Zombies map.",.27f,235);
    if(room.needPad)write(x,rowY(top,5),"Connect players before starting",.28f,false,true);
    snprintf(line,sizeof line,"%d/4 %s",total,UI_SafeTranslateString("OPENBLOPS_LOCAL_PLAYERS"));
    if(room.lan){
        if(!NexoLan::Ice::sharedHost())zmText(x+listWidth,133,NexoLan::Ice::active()?va("P2P   /   %d PC",partyComputers()):room.listed?"PARTY PRIVACY: OPEN":"PARTY PRIVACY: UNLISTED",.295f,235,true);
        zmText(x+listWidth,159,line,.65f,235,true,6,false,.42f);
    }else zmText(x+listWidth,158,line,.262f,235,true);
}

static void zmCard() {
    const float white[]={1,1,1,1};
    if(room.previewImage)
        UI_DrawHandlePic(&scrPlaceFull,zmCardLeft(),zmCardY,zmCardW,zmCardH,2,2,white,room.previewImage);
    if(room.lan){
        auto *title=UI_GetMapDisplayName(room.map);
        box(zmCardLeft(),zmCardY+99,zmCardW,36,.46f);
        zmText(zmCardLeft()+zmCardW-7,zmCardY+113,title && *title?title:room.map,.38f,169,true,6);
        zmText(zmCardLeft()+zmCardW-7,zmCardY+129,"ZOMBIES",.27f,188,true);
        return;
    }
    box(zmCardLeft(),zmCardY+85,zmCardW,50,.69f);
    auto *title=UI_GetMapDisplayName(room.map);
    zmText(zmCardLeft()+9,zmCardY+107,title && *title ? title : room.map,.34f,182);
    write(zmCardLeft()+9,zmCardY+126,"ZOMBIES",.245f,false,true);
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
    const float zmLeft=zmSeam(),zmButtonX=zmLeft-181.f;
    zmFrame(zmRight());
    if(room.lan){
        lanFooter(zmLeft,zmRight(),true);
        if(NexoLan::Ice::sharedHost()){
            const bool es=Dvar_GetInt("loc_language")==LANGUAGE_SPANISH;
            write(zmLeft+4,179,"NEXO",.25f,false,true);
            zmText(zmLeft+66,179,va("%d PC",partyComputers()),.25f,60);
            const bool ready=room.count+waitingPlayers()>=2;
            zmText(zmLeft+153,179,ready?(es?"Lista para iniciar":"Ready to start"):
                (es?"Falta otro jugador":"Waiting for one more player"),.26f,zmRight()-zmLeft-160);
        }else{
        write(zmLeft+4,179,"COD",.25f,false,true);
        zmText(zmLeft+26,179,"Zombies! Play back to back with friends in co-op to survive endless waves of the undead. Good luck.",.253f,zmRight()-zmLeft-35);
        }
    }
    zmText(zmLeft-9,-170,options?"AI SURVIVORS":solo?"SOLO":NexoLan::Ice::sharedHost()?"NEXO P2P":room.lan?"PRIVATE MATCH":"SPLIT SCREEN",room.lan?.71f:.65f,room.lan?187.f:171.f,true,6);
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
            const float tone=selected?0.f:1.f,color[]={tone,tone,tone,alpha};
            NexoArrows::value(zmLeft-5,y+actionBaseline,value,93,actionScale,color,false,0,selected && (!k || aiEnabled));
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
    const float zmLeft=zmSeam(),zmButtonX=zmLeft-181.f;
    if(x>=zmButtonX && x<zmLeft) {
        mouseMinus=x>=zmLeft-98 && x<zmLeft-21;
        for(int k=0;k<(solo?3:2);++k) {
            const float top=zmFirst+k*LobbyMetrics::actionStep;
            if(y>=top && y<top+LobbyMetrics::actionHeight)return k;
        }
        if(y>=193 && y<=214 && x<zmButtonX+85)return 4;
    }
    if(!options && x>=zmCardLeft() && x<zmCardLeft()+zmCardW && y>=zmCardY && y<zmCardY+zmCardH)return 1;
    return -1;
}

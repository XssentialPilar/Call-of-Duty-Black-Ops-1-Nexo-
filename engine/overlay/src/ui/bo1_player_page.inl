// Settings and the local host picker use the game's centred 480-unit canvas.
// No profile reads in the painting pass. The NEXO slot never follows a nickname.
namespace PlayerPage {
namespace profiles=records::localProfiles;
using Party::text;
using Party::sound;
using Party::Cue;
static menuDef_t *parent=nullptr;
static int id=0,cursor=0;
static bool saveName=true,hideAddress=false,language=false;
static int rows();
static bool locked(){
    return room.active || records::active || NexoLan::gameTransportOwned() ||
        NexoLan::Ice::active() || (CL_GetLocalClientConnectionState(0)>=CA_CONNECTING &&
        !(Dvar_GetBool("sv_running") && Com_IsMenuLevel(nullptr)));
}
static profiles::Names list{};
static BO1CampaignInfo campaign;
static store::Stats stats[2][8]{};
static bool available[2]{};
enum class Notice { None, Saved, Temporary, Duplicate, Failed };
static Notice notice=Notice::None;
static const char *tr(const char *en,const char *es){
    const int language=LocalLanguage::current(LocalLanguage::Game);
    if(language<0)return Party::spanish()?es:en;
    if(language==6 || LocalLanguage::extensions(language)){
        auto translated=LocalLanguage::menu(en);
        if(translated!=en)return translated;
    }
    if(language==LocalLanguage::latinAmerica){
        if(!strcmp(en,"SAVE ON THIS PC"))return "GUARDAR EN ESTA PC";
        if(!strcmp(en,"ONLINE ROUTE"))return "RUTA EN L\315NEA";
        if(!strcmp(en,"MP RANK"))return "RANGO MJ";
        return es;
    }
    if(language==6)return es;
    if(language==0 || language==7 || language>=LocalLanguage::count)return en;
    static constexpr int column[]={-1,0,0,1,1,2,-1,-1,3,4,5,6,7,6,8,9,10,11,12};
    struct Entry{const char *en;const char *value[13];};
    static constexpr Entry table[]={
#include "bo1_profile_translations.inc"
    };
    for(const auto &item:table)if(!strcmp(item.en,en))return item.value[column[language]];
    return LocalLanguage::menu(en);
}
#ifdef KISAK_MP
static int mpRank=0,mpBalance=0;
static unsigned mpXP=0;
constexpr int rowCount=7;
constexpr float pitch=15.5f,statPitch=15.f;
constexpr char replayOption[]="nexo_record_matches";
static int replaySetting(){
    const auto *d=Dvar_FindVar(replayOption);
    if(!d || d->type!=DVAR_TYPE_INT || unsigned(d->current.integer)>1)return -1;
    return d->current.integer;
}
#else
constexpr int rowCount=5;
constexpr float pitch=18.f,statPitch=17.f;
#endif
constexpr float x=-75, right=265, y=-115;
// Use one pair of text edges on every section and the same optical
// centre for the label and value. All positions are in the 480-unit canvas.
constexpr float inset=10.f,startText=x+inset,endText=right-inset;
constexpr float helpY=y+rowCount*pitch+8.f,recordY=helpY+17.5f;
constexpr float recordTop=recordY+10.f,campaignY=recordTop+5*statPitch+10.f;
constexpr float campaignTop=campaignY+10.f;
static_assert(campaignTop+4*statPitch<=185.f);
static bool active(){
    if(!parent)return false;
    if(Menu_GetFocused(&UI_GetInfo(0)->uiDC)!=parent)parent=nullptr;
    return parent!=nullptr;
}
static int rows(){return language?3:rowCount;}
static void open(menuDef_t *m,bool languages=false){
    if(!m || m!=Menu_GetFocused(&UI_GetInfo(0)->uiDC))return;
    parent=m;cursor=0;notice=Notice::None;
    language=languages;
    if(language){cursor=1;LocalLanguage::scan();return;}
    saveName=profiles::savesNames();
    hideAddress=profiles::privateOnline();
    profiles::preferred=profiles::automatic();
    // The split host selector is independent from the primary PC account.
    id=0;
    profiles::load(list);
    campaign=BO1_CampaignInfo();
#ifdef KISAK_MP
    mpRank=mpBalance=0;
    if(LiveStorage_OfflineStatsReady(0)){
        mpXP=LiveStats_GetXp(0);
        mpRank=LiveStats_GetRank(0)+1;
        mpBalance=LiveStats_GetCurrency(0);
    }
#endif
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
    if((cursor==1 || cursor>=3) && locked())
        return tr("Leave the match and lobby to edit this setting.","Sal de la partida y la sala para cambiar esta opci\363n.");
    switch(notice){
    case Notice::Saved:return tr("Saved on this PC.","Guardado en este equipo.");
    case Notice::Temporary:return tr("Name changed for this session.","Nombre cambiado para esta sesi\363n.");
    case Notice::Duplicate:return tr("Another local profile uses this name.","Otro perfil local ya usa este nombre.");
    case Notice::Failed:return tr("Could not apply this change.","No se pudo aplicar el cambio.");
    default:break;
    }
    switch(cursor){
    case 0:return tr("Browse local profiles and their records.","Consulta los perfiles locales y sus registros.");
    case 1:return saveName?tr("Rename this profile on this PC. Its records stay with it.","Cambia el nombre local sin perder los datos."):
        tr("Use a temporary name until you close the game.","Usa un nombre temporal hasta cerrar el juego.");
    case 2:return tr("Choose how long to keep the next name change.","Elige la duracion del siguiente cambio de nombre.");
    case 4:return hideAddress?
        tr("Hides IP from peers. Requires itty.ws, which sees your IP.","Oculta tu IP a jugadores. Requiere itty.ws, que ve tu IP."):
        tr("Direct play can share your IP with the other player.","La ruta directa puede mostrar tu IP al otro jugador.");
#ifdef KISAK_MP
    case 6:return tr("All local players. Earned rank and purchases stay unchanged.",
                     "Todos los jugadores locales. Conservas tu rango y tus compras.");
    case 5:return tr("MP only, Player 1 view. Use demo <name> in the main menu console.",
                     "Solo MP, vista de J1. En la consola del men\372 principal usa demo <nombre>.");
#endif
    default:return tr("Choose who hosts each local split-screen lobby.","Elige el anfitri\363n de cada sala local dividida.");
    }
}
static const char *slot(int i){
    return i<0?tr("ASK EVERY TIME","PREGUNTAR SIEMPRE"):va("P%d   %s",i+1,list[i]);
}
// Display order is independent of the persisted track ids.
static constexpr LocalLanguage::Kind tracks[]={LocalLanguage::Voice,LocalLanguage::Game,LocalLanguage::Subtitle};
constexpr float trackStride=84.f,trackHeight=19.f;
static float trackTop(int row){return y+row*trackStride;}
static const char *value(int row){
    if(language){
        const auto k=tracks[row];
        const int n=LocalLanguage::current(k);
        return LocalLanguage::selectable(k,n)?LocalLanguage::label(n):tr("UNAVAILABLE","NO DISPONIBLE");
    }
    switch(row){
    case 0:return slot(id);
    case 1:return locked()?tr("LOCKED","BLOQUEADO"):list[id];
    case 4:return hideAddress?tr("PRIVATE ROUTE ONLY","SOLO RUTA PRIVADA"):tr("AUTOMATIC","AUTOM\301TICA");
#ifdef KISAK_MP
    case 6:return BG_UnlockablesHasFullAccess()?tr("ON","S\315"):tr("OFF","NO");
    case 5:{
        const int enabled=replaySetting();
        return enabled<0?tr("UNAVAILABLE","NO DISPONIBLE"):enabled?tr("ON","S\315"):tr("OFF","NO");
    }
#endif
    case 2:return saveName?tr("SAVE ON THIS PC","GUARDAR EN ESTE PC"):tr("THIS SESSION","ESTA SESI\323N");
    default:return slot(profiles::preferred-1);
    }
}
// All columns measure and render with the same font and scale. Numbers
// belong to their own cells. A longer label cannot push a value off-grid.
struct Grid {
    enum Align { Left, Middle, Right };
    Font_s *font=nullptr;
    float scale;
    explicit Grid(float requested):font(UI_GetFontHandle(&scrPlaceFull,0,requested)),scale(requested){}
    static float base(float centre,Font_s *face,float size){
        const auto *cap=face?R_GetCharacterGlyph(face,'H'):nullptr;
        if(!cap || !cap->pixelHeight)return centre+size*23.f;
        return centre-(static_cast<signed char>(cap->y0)+.5f*cap->pixelHeight)*
            float(R_NormalizedTextScale(face,size));
    }
    float width(const char *s)const{
        return font && s?float(UI_TextWidth(s,0,font,scale)):0.f;
    }
    void fit(float space,const char *s){
        for(int i=0;i<3;++i){
            const float w=width(s);
            if(w<=space-1 || w<=0 || space<=1)break;
            scale*=(space-1)/w;
        }
    }
    void cell(float a,float b,float centre,const char *s,Align alignment,bool heading=false,float alpha=1.f)const{
        if(!s || !*s || !font || b<=a+1.f)return;
        const float w=width(s);
        const float offset=alignment==Left?0.f:alignment==Middle?.5f:1.f;
        const float start=a+(std::max)(0.f,b-a-w)*offset;
        const float baseline=base(centre,font,scale);
        const float color[]={1.f,heading?.65f:1.f,heading?.1f:1.f,alpha};
        UI_DrawText(&scrPlaceFull,const_cast<char*>(s),0x7fffffff,font,start,baseline,2,2,scale,color,3);
    }
};
static void note(float centre,const char *s){
    Grid detail(.275f);
    detail.fit(endText-startText,s);
    detail.cell(startText,endText,centre,s,Grid::Left,false,.90f);
}
static void section(float centre,const char *heading,const char *value=nullptr){
    Grid title(.29f),detail(.275f);
    const float span=endText-startText;
    float available=span;
    if(value){
        const float need=title.width(heading)+detail.width(value)+12.f;
        if(need>span){
            const float factor=(span-14.f)/(need-12.f);
            title.scale*=factor;detail.scale*=factor;
        }
        detail.fit(span-12.f,value);
        available=span-detail.width(value)-12.f;
        detail.cell(startText+available+12.f,endText,centre,value,Grid::Right,false,.90f);
    }
    title.fit(available,heading);
    title.cell(startText,startText+available,centre,heading,Grid::Left,true);
}
static constexpr int languageOrder[]={0,6,19,1,3,5,14,16,15,9,8,17,10,11,18,2,4,7,12,13};
static int nextLanguage(int row,int step){
    const auto kind=tracks[row];
    const int now=LocalLanguage::current(kind);
    for(int n=1;n<=LocalLanguage::count;++n){
        const auto &order=languageOrder;
        static_assert(sizeof(order)/sizeof(*order)==LocalLanguage::count);
        int pos=0;
        while(pos<LocalLanguage::count && order[pos]!=now)++pos;
        int i=order[(pos+step*n+2*LocalLanguage::count)%LocalLanguage::count];
        if(LocalLanguage::selectable(kind,i))return i;
    }
    return now;
}
static const char *settingCaption(int row){
    if(language)return LocalLanguage::trackText(row);
    const char *labels[]={tr("LOCAL PROFILE","PERFIL LOCAL"),tr("EDIT NAME","CAMBIAR NOMBRE"),
        tr("NAME CHANGES","CAMBIOS DE NOMBRE"),tr("SPLIT-SCREEN HOST","ANFITRI\323N LOCAL"),
        tr("ONLINE ROUTE","RUTA ONLINE"),
#ifdef KISAK_MP
        tr("LOCAL REPLAYS","REPETICIONES LOCALES"),
        tr("UNLOCK ALL","DESBLOQUEAR TODO"),
#endif
    };
    static_assert(sizeof labels/sizeof labels[0]==rowCount);
    return labels[row];
}
// Measure both halves of a row as a group. Give the longer string the
// unused space on either side before changing size. Focus only changes
// colour and icon visibility, never the value position or its click target.
struct SettingLine {
    const char *caption,*selection;
    Font_s *font=nullptr;
    float scale=.31f,valueSpace=174.f;
    static constexpr float gap=9.f,begin=startText,end=right-6;
    explicit SettingLine(int row):caption(settingCaption(row)),selection(value(row)){
        const float total=end-begin-gap;
        for(int pass=0;pass<6;++pass){
            font=UI_GetFontHandle(&scrPlaceFull,0,scale);
            if(!font)return;
            const float name=float(UI_TextWidth(caption,0,font,scale))+2.f;
            const float need=float(UI_TextWidth(selection,0,font,scale))+2.f*UI_TextHeight(font,scale)+2.f;
            valueSpace=(std::max)(4.f,total-name);
            if(need<=valueSpace)return;
            scale*=(total-2.f)/(need+name);
        }
    }
    void draw(float centre,bool hot,bool arrows)const{
        if(!font)return;
        const float baseline=Grid::base(centre,font,scale);
        const float c=hot?0.f:1.f,color[]={c,c,c,1.f};
        text(begin,baseline,caption,end-begin-gap-valueSpace,scale,hot);
        NexoArrows::value(end,baseline,selection,valueSpace,scale,color,false,hot?0:3,hot && arrows);
    }
    bool previous(float mouse)const{
        return NexoArrows::leftHit(mouse,end,selection,valueSpace,scale);
    }
};
static void drawLanguages(){
    LocalLanguage::refresh();
    const char *labels[]={tr("VOICES","VOCES"),tr("GAME TEXT","TEXTOS DEL JUEGO"),tr("SUBTITLES","SUBT\315TULOS")};
    const bool disabled=locked();
    for(int i=0;i<3;++i){
        const auto k=tracks[i];
        const int now=LocalLanguage::current(k);
        int pos=0,total=0;
        if(LocalLanguage::selectable(k,now)){
            for(int j:languageOrder)if(LocalLanguage::selectable(k,j)){
                ++total;
                if(j==now)pos=total;
            }
        }
        const float top=trackTop(i);
        const bool hot=cursor==i;
        if(i)box(x,top-29,right-x,1,.16f,1.f);
        // Identify the *selected track*, not the boot language or the
        // availability of an unrelated voice, subtitle or text package.
        const char *origin=LocalLanguage::installed(k,now)?LocalLanguage::menu("Original"):"NEXO";
        section(top-10.f,labels[i],!pos?nullptr:total>1?va("%s    %d / %d",origin,pos,total):origin);
        box(x,top,right-x,trackHeight,hot?1.f:.31f,hot?1.f:0.f);
        SettingLine(i).draw(top+.5f*trackHeight,hot,!disabled && total>1);
        const unsigned hint=total<=1 && k!=LocalLanguage::Game?(k==LocalLanguage::Voice?6:7):3+i;
        note(top+trackHeight+10.f,LocalLanguage::trackText(hint));
    }
    const char *message=disabled?tr("Leave the match and lobby to edit this setting.","Sal de la partida y la sala para cambiar esta opci\363n."):
        notice==Notice::Failed?tr("Could not save the language. Check file permissions.","No se pudo guardar. Revisa los permisos del archivo."):
        notice==Notice::Saved?tr("Saved on this PC.","Guardado en este equipo."):"";
    if(*message)note(trackTop(2)+62.f,message);
}
static void accountHeader(){
    const char *player=tr("PLAYER","JUGADOR");
#ifdef KISAK_MP
    if(mpRank>0){
        char rank[96],funds[48],points[48];
        snprintf(rank,sizeof rank,"%s %d",tr("MP RANK","RANGO MJ"),mpRank);
        snprintf(funds,sizeof funds,"%d CP",mpBalance);
        snprintf(points,sizeof points,"%u XP",mpXP);
        const char *cells[]={player,rank,funds,points};
        Grid grid(.29f);
        constexpr float margin=inset,gap=15.f;
        const float budget=right-x-margin*2-3*gap-5.f;
        for(int pass=0;pass<3;++pass){
            float natural=0;
            for(const char *v:cells)natural+=grid.width(v);
            if(natural<=budget)break;
            grid.scale*=budget/natural;
        }
        float end=right-margin;
        for(int i=3;i>=1;--i){
            const float begin=end-grid.width(cells[i])-1.f;
            grid.cell(begin,end,y-10.f,cells[i],Grid::Right,i==1);
            if(i>1)box(begin-gap*.5f,y-15.f,.8f,10.f,.23f,1.f);
            end=begin-gap;
        }
        grid.cell(startText,end,y-10.f,player,Grid::Left,true);
        return;
    }
#endif
    section(y-10.f,player);
}
static void recordGrid(){
    const char *head[]={tr("NEXO RECORD","REGISTRO NEXO"),tr("MULTIPLAYER","MULTIJUGADOR"),tr("ZOMBIES","ZOMBIS")};
    const char *keys[]={tr("Matches","Partidas"),tr("Best score","Mejor puntaje"),tr("Kills","Bajas"),
                         tr("Assists","Asistencias"),tr("Deaths","Muertes")};
    const unsigned store::Stats::*fields[]={&store::Stats::sessions,&store::Stats::bestScore,
        &store::Stats::kills,&store::Stats::assists,&store::Stats::deaths};
    char numbers[2][5][16]{};
    const char *values[2][5]{};
    Grid heading(.29f),body(.275f);
    for(int k=0;k<2;++k){
        const unsigned mode=1-k;
        const auto &s=stats[mode][id];
        for(int row=0;row<5;++row){
            snprintf(numbers[k][row],sizeof numbers[k][row],"%u",s.*fields[row]);
            values[k][row]=!available[mode]?(row==0?tr("Unavailable","Sin acceso"):"-"):
                !s.sessions?(row==0?tr("No record","Sin registro"):"-"):numbers[k][row];
        }
    }
    constexpr float gap=6.f;
    float need=heading.width(head[0]);
    for(auto *v:keys)need=(std::max)(need,body.width(v));
    const float label=(std::clamp)(need+20.f,112.f,146.f);
    const float modeWidth=(right-x-label)*.5f;
    const float starts[]={startText,x+label+gap,right-modeWidth+gap};
    const float ends[]={x+label-gap,right-modeWidth-gap,right-gap};
    for(int i=0;i<3;++i)heading.fit(ends[i]-starts[i],head[i]);
    for(int i=0;i<3;++i)heading.cell(starts[i],ends[i],recordY,head[i],i?Grid::Middle:Grid::Left,true);
    for(int row=0;row<5;++row){
        body.fit(ends[0]-starts[0],keys[row]);
        for(int k=0;k<2;++k)body.fit(ends[k+1]-starts[k+1],values[k][row]);
    }
    for(int row=0;row<5;++row){
        const float t=recordTop+row*statPitch;
        const float baseline=t+statPitch*.5f;
        box(x,t,right-x,statPitch-.5f,row%2?.16f:.27f);
        body.cell(starts[0],ends[0],baseline,keys[row],Grid::Left);
        for(int k=0;k<2;++k)body.cell(starts[k+1],ends[k+1],baseline,values[k][row],Grid::Middle);
    }
    for(int i=1;i<=2;++i)box(starts[i]-gap,recordTop,.65f,5*statPitch-.5f,.12f,1.f);
}
// Draw only on the isolated QA home. Exercise real T5 font metrics,
// scale conversion and the unmodified material for every menu face.
// Exercise both Latin-1 and UTF-8 in an isolated, read-only menu session.
static void accentQA(){
    static bool measured=false;
    box(-300.f,-177.f,600.f,350.f,1.f,0.f);
    for(int j=0;j<8;++j){
        const int face=j<7?j:0;
        const float scale=j==7?.275f:(j==6?.56f:.43f);
        const float line=-139.f+j*42.f;
        auto *font=UI_GetFontHandle(&scrPlaceFull,face,scale);
        if(!font || !font->glyphs || font->glyphCount<96)continue;
        if(!measured){
            for(const unsigned ch:{65,67,69,72,73,78,79,85,97,101,105,110,111,117,
                    193,201,205,209,211,214,218,220,225,233,237,241,243,246,250,252}){
                const auto *g=R_GetCharacterGlyph(font,ch);
                BO1_Trace(va("Accent %d %s px=%d cp=%u g=%u x=%d y=%d w=%u h=%u dx=%u uv=%.5f,%.5f,%.5f,%.5f",
                    j,font->fontName,font->pixelHeight,ch,unsigned(g->letter),int(g->x0),int(g->y0),
                    unsigned(g->pixelWidth),unsigned(g->pixelHeight),unsigned(g->dx),g->s0,g->t0,g->s1,g->t1));
            }
        }
        if(std::getenv("NEXO_QA_CAPTIONS")){
            const char *sample="Precisi\303\263n  Misi\303\263n  Acci\303\263n";
            const char *phrase="Opci\303\263n  \303\232ltima  Espa\303\261ol";
            const char *upper=UI_ToUpper(sample);
            if(!measured)BO1_Trace(va("Caps compare %d %s %s",j,font->fontName,
                !strcmp(upper,"PRECISI\303\223N  MISI\303\223N  ACCI\303\223N")?"PASS":"FAIL"));
            text(-292.f,line,upper,282.f,scale,false,face);
            text(0.f,line,UI_ToUpper(phrase),289.f,scale,false,face);
        }else{
            text(-292.f,line,"O\303\223O o\303\263o O\323O o\363o",184.f,scale,false,face);
            text(-98.f,line,"A\301 E\311 I\315 O\323 U\332 N\321 U\334",186.f,scale,false,face);
            text(96.f,line,"a\341 e\351 i\355 o\363 u\372 n\361 u\374",194.f,scale,false,face);
        }
    }
    measured=true;
}
static void spacingQA(){
    static bool measured=false;
    box(x,y,right-x,290.f,1.f,0.f);
    for(int j=0;j<8;++j){
        const int face=j<7?j:0;
        const float scale=j==7?.275f:(j==6?.56f:.34f);
        const float line=y+23.f+j*35.f;
        auto *font=UI_GetFontHandle(&scrPlaceFull,face,scale);
        if(!font || !font->glyphs || font->glyphCount<96)continue;
        if(!measured){
            for(const unsigned ch:{'H','I','i','l','P','T','M','N','1'}){
                const auto *g=R_GetCharacterGlyph(font,ch);
                BO1_Trace(va("Type row=%d %s px=%d c=%c x=%d y=%d w=%u h=%u dx=%u",
                    j,font->fontName,font->pixelHeight,ch,int(g->x0),int(g->y0),
                    unsigned(g->pixelWidth),unsigned(g->pixelHeight),unsigned(g->dx)));
            }
        }
        text(x+6.f,line,"HIHIH  III  MI  TI  PI  NI  DI  RI",right-x-9.f,scale,false,face);
        if(j!=6)text(x+6.f,line+15.f,"PARTIDA  INICIO  MISION  INVITAR  Idioma",right-x-9.f,.27f,false,face);
    }
    measured=true;
}
static void draw(){
    if(language){drawLanguages();return;}
    if(N4_BackgroundTest() && std::getenv("NEXO_QA_REVIVE")){
        static Material sample=[](){
            auto *white=Material_RegisterHandle("white",7);
            if(!white)N4_TestFailure("No white material");
            Material m=*white;
            m.info.name="waypoint_revive";
            return m;
        }();
        static const float rgb[]={1.f,1.f,1.f,1.f};
        float left=40.f;
        for(int size:{24,32,48,64,128}){
            R_AddCmdDrawStretchPic(left,40.f,float(size),float(size),0,0,1,1,rgb,&sample);
            left+=size+12.f;
        }
        return;
    }
    if(N4_BackgroundTest() && std::getenv("NEXO_QA_ACCENTS")){accentQA();return;}
    if(N4_BackgroundTest() && std::getenv("NEXO_QA_TYPE")){spacingQA();return;}
    accountHeader();
    for(int i=0;i<rowCount;++i){
        const bool hot=cursor==i;
        const float t=y+pitch*i;
        const float centre=t+.5f*(pitch-1.f);
        bool adjustable=i!=1 && (i<3 || !locked());
#ifdef KISAK_MP
        if(i==5 && replaySetting()<0)adjustable=false;
#endif
        box(x,t,right-x,pitch-1,hot?1.f:.31f,hot?1.f:0.f);
        SettingLine(i).draw(centre,hot,adjustable);
    }
    note(helpY,hint());
    recordGrid();
    section(campaignY,tr("CAMPAIGN","CAMPA\xD1" "A"),tr("Windows profile","Perfil de Windows"));
    const char *spLabels[]={tr("Continue","Continuar"),tr("Intel collected","Datos recopilados"),
                            "Five","Dead Ops Arcade"};
    const int values[]={campaign.resume,campaign.intel,campaign.five,campaign.arcade};
    Grid body(.275f);
    const char *status[4]{};
    float widest=0;
    for(int i=0;i<4;++i){
        const int n=values[i];
        const char *v=n<0?"-":i==1?va("%d",n):i==0?(n?tr("Available","Disponible"):tr("No progress","Sin progreso")):
            (n?tr("Discovered","Descubierto"):tr("Not discovered","Sin descubrir"));
        status[i]=v;
        widest=(std::max)(widest,body.width(v));
    }
    float available=endText-startText-10.f;
    float labelWidth=0;
    for(auto *key:spLabels)labelWidth=(std::max)(labelWidth,body.width(key));
    if(labelWidth+widest>available)
        body.scale*=(available-2.f)/(labelWidth+widest);
    for(int i=0;i<4;++i){
        const float top=campaignTop+i*statPitch,centre=top+.5f*statPitch;
        box(x,top,right-x,statPitch-.5f,i%2?.16f:.27f);
        const float split=endText-body.width(status[i]);
        body.cell(startText,split-9.f,centre,spLabels[i],Grid::Left);
        body.cell(split-1.f,endText,centre,status[i],Grid::Right);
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
    text(-145,2,tr("HOST","ANFITRI\323N"),95,.31f,true);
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
    if(row<0 || row>=rows() || row==cursor)return;
    cursor=row;notice=Notice::None;sound(Cue::Move);
}
static int hit(float u,float v){
    if(language){
        if(u>=x && u<right)for(int i=0;i<3;++i)
            if(v>=trackTop(i) && v<trackTop(i)+trackHeight)return i;
        return -1;
    }
    if(u<x || u>=right || v<y || v>=y+pitch*rows())return -1;
    int i=int((v-y)/pitch);
    return v-y-pitch*i<pitch-1?i:-1;
}
static void coords(int a,int b,float &u,float &v){
    const float s=float(ScrPlace_HiResGetScale());
    const auto &p=paused(0) && !asking()?scrPlaceView[0]:scrPlaceFull;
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
                if((u<x && u>=-267 && v>=-134 && v<=48) || (v>=-161 && v< -141)){
                    parent=nullptr;
                    Display_MouseMove(0,&UI_GetInfo(0)->uiDC);
                    return false;
                }
                return true;
            }
            select(row);
            left=SettingLine(cursor).previous(u);
            ok=!left;
        }
    }
    if(prompt){
        if(back || ok){if(back)records::chosen[0]=0;profiles::prompt=false;room.last[0]=room.last[1]=room.last[2]=room.last[3]=7;return true;}
        if(left || up || rightKey || dn){choose(left || up?-1:1);sound(Cue::Move);}
        return true;
    }
    if(back){parent=nullptr;return true;}
    if(up || dn){select((cursor+(up?rows()-1:1))%rows());return true;}
    if(!left && !rightKey && !ok)return true;
    if(down>1 && (language || cursor>=2))return true;
    const int delta=left?-1:1;
    notice=Notice::None;
    if(language){
        if(locked())return true;
        const auto kind=tracks[cursor];
        const int next=nextLanguage(cursor,delta);
        if(next!=LocalLanguage::current(kind)){
            notice=BO1_ChooseMenuLanguage(kind,next)?Notice::Saved:Notice::Failed;
            sound(Cue::Click);
        }
        return true;
    }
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
    case 3:if(locked())return true; if(!profiles::setDefault((profiles::preferred+delta+9)%9))notice=Notice::Failed;break;
#ifdef KISAK_MP
    case 6:{
        if(locked())return true;
        const bool enabled=BG_UnlockablesHasFullAccess();
        if(profiles::storeValue("MPUnlockAll",enabled?"0":"1"))
            BO1_SetFullAccess(!enabled);
        else notice=Notice::Failed;
        break;
    }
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

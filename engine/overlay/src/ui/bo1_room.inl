#include "bo1_buttons.h"
#include "ui_localvars.h"
#include <universal/com_files.h>
#include "ui_atoms.h"
#include "ui_main_pc.h"
#include <win32/win_gamepad.h>
#include <qcommon/com_clients.h>
#include <gfx_d3d/r_font.h>
#include <gfx_d3d/r_material.h>
#include <database/db_registry.h>

#include <win32/win_input.h>
extern bool BO1_PointerAtClick(int &,int &);
void N4_SetRoom(int count,const int *ports);
#include "bo1_progress.inl"
namespace bo1pad {
static bool preview() {
    static const bool active=N4_BackgroundTest() && Named(std::getenv("BO1_MENU_TRACE"),"splitpads");
    return active;
}
static Family family(int port) {
    if (port<0 || port>=4) return Xbox;
    struct Catalog {
        Family type[4]{};
        Catalog() {
            char path[MAX_PATH];
            if (std::snprintf(path,sizeof path,"%s\\mandos.ini",BO1_Home())>=MAX_PATH) return;
            for(int p=0;p<4;++p) {
                char field[]="XInput0",s[32]{};
                field[6]+=p;
                GetPrivateProfileStringA("Prompts",field,"Xbox",s,sizeof s,path);
                if (Named(s,"DS3") || Named(s,"PS3")) type[p]=DS3;
                else if (Named(s,"DS4") || Named(s,"PS4") || Named(s,"DS4V2") || Named(s,"DualShock 4")) type[p]=DS4;
                else if (Named(s,"DualSense") || Named(s,"PS5") || Named(s,"DualSense Edge") || Named(s,"Edge")) type[p]=DualSense;
            }
        }
    };
    static const Catalog catalog;
    return catalog.type[port]==Xbox ? detected(port) : catalog.type[port];
}
Family promptFamily(int port){return family(port);}
// Same order as MW3 Native Split Screen's split_pad_icons.hpp, mapped by T5 key.
constexpr int buttons[] = {K_BUTTON_A,K_BUTTON_B,K_BUTTON_X,K_BUTTON_Y,K_BUTTON_BACK,
    K_BUTTON_START,K_BUTTON_LSHLDR,K_BUTTON_RSHLDR,K_BUTTON_LTRIG,K_BUTTON_RTRIG,
    K_BUTTON_LSTICK,K_BUTTON_RSTICK,K_DPAD_UP,K_DPAD_DOWN,K_DPAD_LEFT,K_DPAD_RIGHT};
static void buttonLabel(Family type,int index,char *out) {
    encode(keyTile(type,index),out);
}
static void label(int port,int index,char *out){buttonLabel(family(port),index,out);}
// The PC menu's actions switch illustration groups but leave the old bindings
// until the next profile load. Apply only the chosen half of a known layout.
static const char *const defaults[]={
    "+gostand","+stance","+usereload","weapnext","+scores","togglemenu",
    "+smoke","+frag","+speed_throw","+attack","+breath_sprint","+melee",
    "+actionslot 1","+actionslot 2","+actionslot 3","+actionslot 4"
};
void applyLayout(bool sticks,bool migrate) {
    if(sticks){
        auto *layout=Dvar_GetString("gpad_sticksConfig");
        const bool legacy=Named(layout,"thumbstick_legacy");
        const bool both=Named(layout,"thumbstick_southpaw");
        const bool rev=Named(layout,"thumbstick_legacysouthpaw");
        if(!legacy && !both && !rev && !Named(layout,"thumbstick_default"))return;
        auto *g=&gaGlobs[0];
        if(migrate){
            if(!legacy && !both && !rev)return;
            auto &a=g->virtualAxes;
            if(a[GPAD_VIRTAXIS_FORWARD].physicalAxis!=GPAD_PHYSAXIS_LSTICK_Y ||
               a[GPAD_VIRTAXIS_SIDE].physicalAxis!=GPAD_PHYSAXIS_LSTICK_X ||
               a[GPAD_VIRTAXIS_PITCH].physicalAxis!=GPAD_PHYSAXIS_RSTICK_Y ||
               a[GPAD_VIRTAXIS_YAW].physicalAxis!=GPAD_PHYSAXIS_RSTICK_X)return;
        }
        const bool swapX=legacy || both, swapY=rev || both;
        Gamepad_BindAxis(g,swapX?GPAD_PHYSAXIS_RSTICK_X:GPAD_PHYSAXIS_LSTICK_X,GPAD_VIRTAXIS_SIDE,GPAD_MAP_SQUARED);
        Gamepad_BindAxis(g,swapY?GPAD_PHYSAXIS_RSTICK_Y:GPAD_PHYSAXIS_LSTICK_Y,GPAD_VIRTAXIS_FORWARD,GPAD_MAP_SQUARED);
        Gamepad_BindAxis(g,swapX?GPAD_PHYSAXIS_LSTICK_X:GPAD_PHYSAXIS_RSTICK_X,GPAD_VIRTAXIS_YAW,GPAD_MAP_LINEAR);
        Gamepad_BindAxis(g,swapY?GPAD_PHYSAXIS_LSTICK_Y:GPAD_PHYSAXIS_RSTICK_Y,GPAD_VIRTAXIS_PITCH,GPAD_MAP_LINEAR);
        return;
    }
    const char *layout=Dvar_GetString("gpad_buttonsConfig");
    const char *cmd[16];
    for(int i=0;i<16;++i){
        cmd[i]=defaults[i];
        if(migrate && !Named(Key_GetBinding(0,buttons[i],0),cmd[i]))return;
    }
    if(Named(layout,"buttons_experimental") || Named(layout,"buttons_nomad")){
        std::swap(cmd[1],cmd[11]);
        if(Named(layout,"buttons_nomad"))cmd[8]="+toggleads_throw";
    }else if(Named(layout,"buttons_lefty")){
        std::swap(cmd[6],cmd[7]);std::swap(cmd[8],cmd[9]);std::swap(cmd[10],cmd[11]);
    }else if(Named(layout,"buttons_charlie")){
        cmd[8]=cmd[7];cmd[7]="+toggleads_throw";
    }else if(migrate || !Named(layout,"buttons_default"))return;
    for(int i=0;i<16;++i)Key_SetBinding(0,buttons[i],cmd[i],0);
}
static bool showingDiagram=false;
// Convert literal T5 button glyphs at the point where UI text is queued.
// Pre-encoded material commands must never be interpreted as key codes.
char *translate(char *text,char *buf,int cap) {
    if(showingDiagram || !text || !*text) return text;
    const int p=(CL_SplitGuestDrawingMenu() || (CL_SplitScreenSessionRequested() && N4_Slot()>0))
        ? N4_Port(N4_Slot()) : host();
    if(p<0)return text;
    const Family current=family(p);
    int n=0;
    bool changed=false;
    for(const char *s=text;*s;++s) {
        if(n+9>=cap)return text;
        if(*s=='^' && (s[1]==1 || s[1]==2)){
            if(!tagged(s+1))return text;
            std::memcpy(buf+n,s,8);s+=7;n+=8;continue;
        }
        int j=0;
        if(static_cast<unsigned char>(*s)<=23) {
            for(;j<16 && buttons[j]!=*s;++j) {}
            if(j<16) {buttonLabel(current,j,buf+n);n+=8;changed=true;continue;}
        } else if(*s>=K_APAD_UP && *s<=K_APAD_RIGHT) {
            buttonLabel(current,16+*s-K_APAD_UP,buf+n);n+=8;changed=true;continue;
        }
        buf[n++]=*s;
    }
    buf[n]=0;
    return changed ? buf : text;
}
static bool match(const char *p,const char *cmd) {
    if (!p || !*p || !cmd || !*cmd) return false;
    size_t n=std::strlen(cmd);
    while (*p) {
        p+=std::strspn(p," \t;");
        size_t len=std::strcspn(p,";");
        while(len && (p[len-1]==' ' || p[len-1]=='\t')) --len;
        if(len==n && !_strnicmp(p,cmd,n)) return true;
        p+=std::strcspn(p,";");
    }
    return false;
}
static bool lookup(int port,const char *cmd,char *out,int bank) {
    if(port<0 || !cmd || !*cmd || !out || unsigned(bank)>1) return false;
    const char *alias=nullptr;
    if(Named(cmd,"+activate") || Named(cmd,"+reload")) alias="+usereload";
    if(Named(cmd,"+sprint") || Named(cmd,"+holdbreath")) alias="+breath_sprint";
    if(Named(cmd,"+speed_throw")) alias="+toggleads_throw";
    if(Named(cmd,"+melee_breath")) alias="+holdbreath";
    for(int b=bank;b<2;++b)
        for(int pass=0;pass<(alias ? 2 : 1);++pass)
            for(int i=0;i<16;++i)
                if(match(Key_GetBinding(0,buttons[i],b),pass ? alias : cmd)) {
                    label(port,i,out);
                    return true;
                }
    return false;
}
bool binding(int client,const char *cmd,char *out,int bank) {
    if(!CL_SplitScreenSessionRequested()) return lookup(host(),cmd,out,bank);
    const int slot=CL_SplitGuestDrawingMenu() ? N4_Slot() : client;
    if(slot<0 || slot>=N4_Count() || (slot && !CL_IsSplitGuest(slot))) return false;
    return lookup(N4_Port(slot),cmd,out,bank);
}

struct Room {
    bool active=false, picker=false, needPad=false;
    int count=1, ports[4]={-1,-1,-1,-1}, focus=0;
    bool checked=false;
    Material *previewImage=nullptr;
    unsigned last[4]={7,7,7,7};
    char map[64]="zombie_theater";
    int seat(int port) const {
        for(int k=0;k<count;++k) if(ports[k]==port) return k;
        return -1;
    }
    void sample(int p,bool present,unsigned held) {
        int k=seat(p);
        if (!present) {last[p]=7;return;}
        unsigned edge=held&~last[p];
        last[p]=held;
        if(k<0 && count<4 && edge==1 && !(held&2)) {
            records::select(count);
            ports[count++]=p;
            needPad=false;
        } else if(k>0 && (edge&2)) {
            for(int j=k+1;j<count;++j) {ports[j-1]=ports[j];records::chosen[j-1]=records::chosen[j];}
            ports[--count]=-1;
        } else if(k>0 && edge==4) records::rotate(k,count);
    }
};
static Room room;
static int primary=-1, lastPhysicalPad=-1;
// Only the main thread changes seat menus. The server reads atomic bits.
static LONG votes=0;
#include "bo1_pause.inl"
static LONG required=0;
static bool startHeld[4]{};
static bool escapeHeld=false;
bool locked(int port) {
    if(room.active) return room.seat(port)>=0;
    if(CL_SplitScreenSessionRequested())
        for(int i=0;i<N4_Count();i++) if(N4_Port(i)==port) return true;
    return false;
}
int host() {
    if(room.active) return room.ports[0];
    if(CL_SplitScreenSessionRequested()) return N4_Port(0);
    return primary;
}
// A keyboard-only first run can precede both the gamepad and its
// default layout. Respect partially customised banks, including unbound A.
void ensureBindings() {
    bool hasAxis=false;
    for(const auto &axis : gaGlobs[0].virtualAxes)
        if(axis.physicalAxis!=GPAD_PHYSAXIS_NONE)hasAxis=true;
    if(!hasAxis) Cbuf_AddText(0,"bindgpsticksconfigs\n");
    for(int key:buttons){
        const char *assigned=Key_GetBinding(0,key,0);
        if(assigned && *assigned)return;
    }
    Cbuf_AddText(0,"bindgpbuttonsconfigs\n");
}
static void selectHost(int p) {
    if(room.active || CL_SplitScreenSessionRequested()) return;
    if(primary==p && Dvar_GetBool("gpad_enabled")==bool(p>=0)) return;
    if(primary>=0 && primary!=p) pulse(primary,0,0,0);
    primary=p;
    if(p>=0)lastPhysicalPad=p;
    Dvar_SetBoolByName("gpad_enabled",p>=0);
    if(p>=0)ensureBindings();
}
// Carry the last input through the menu handoff, never a confirmed room.
int handoffPad() {
    const int p=host();
    return p<0 || room.active || CL_SplitScreenSessionRequested()?0:((int(family(p))<<4)|(p+1));
}
static int pendingPad=-1;
void resumePad(int token){pendingPad=token;}
bool keyboard(bool intentional) {
    if(intentional)pendingPad=-1;
    if(preview() && !std::getenv("BO1_QA_VIRTUAL")) return true;
    if(room.active || CL_SplitScreenSessionRequested()) return host()<0;
    if(intentional && gpad_enabled) selectHost(-1);
    return true;
}
bool paused(int slot) {return unsigned(slot)<4 && (InterlockedCompareExchange(&votes,0,0)&(1L<<slot));}
bool unanimous() {
    const LONG needed=InterlockedCompareExchange(&required,0,0);
    return needed && InterlockedCompareExchange(&votes,0,0)==needed;
}
void clearVotes() {
    InterlockedExchange(&required,0);InterlockedExchange(&votes,0);
    escapeHeld=false;
    for(auto &seat:seats)releaseSeat(seat);
    for(auto &h:startHeld) h=true;
}
static bool playing() {
    return CL_SplitScreenSessionRequested() && clients && clients[0].snap.valid &&
        CL_GetLocalClientConnectionState(0)==CA_ACTIVE && CL_SplitGuestHasViewport();
}
static bool hostMenu(){
    return Key_IsCatcherActive(0,16) && !CL_SplitGuestOwnsMenu() &&
           Menu_GetFocused(&UI_GetInfo(0)->uiDC)!=nullptr;
}
static void menuState(int slot,bool open) {
    const LONG bit=1L<<slot;
    InterlockedExchange(&required,(1L<<N4_Count())-1);
    if(open) InterlockedOr(&votes,bit);
    else InterlockedAnd(&votes,~bit);
    if(!open)releaseSeat(seats[slot]);
    if(open && N4_Port(slot)>=0 && !preview())pulse(N4_Port(slot),0,0,0);
}
static void syncPause(){
    if(!votes)return;
    if(!playing()){clearVotes();return;}
    if(required!=((1L<<N4_Count())-1)){clearVotes();return;}
    if(paused(0) && !hostMenu())menuState(0,false);
    for(int k=1;k<N4_Count();++k)
        if(paused(k) && (!guestAlive(k) || !CL_IsSplitGuest(k)))menuState(k,false);
}
static void vote(int slot) {
    if(!playing() || slot<0 || slot>=N4_Count() || CL_SplitGuestOwnsMenu())return;
    if(slot){menuState(slot,!paused(slot) && openGuest(slot));return;}
    if(paused(0)){
        if(hostMenu())UI_SetActiveMenu(0,UIMENU_NONE);
        menuState(0,false);
    }else if(!Key_IsCatcherActive(0,16)){
        UI_SetActiveMenu(0,UIMENU_INGAME);
        menuState(0,hostMenu() && Named(Menu_GetFocused(&UI_GetInfo(0)->uiDC)->window.name,pauseRoot));
        // Zombies may pause on opening the host panel. Only a full set of
        // menus can stop the shared clocks in a local split session.
        if(!unanimous())Dvar_SetIntByName("cl_paused",0);
    }
}
bool pauseKey(int key,int down) {
    if(key!=K_ESCAPE)return false;
    if(!down){escapeHeld=false;return false;}
    if(!playing())return false;
    if(escapeHeld)return true;
    if(Key_IsCatcherActive(0,16)){
        if(!paused(0))return false;
        auto *top=Menu_GetFocused(&UI_GetInfo(0)->uiDC);
        // Close the same root as Start. Nested settings still use native Back.
        if(!top || (!Named(top->window.name,"class") && !Named(top->window.name,"pausedmenu")))
            return false;
    }
    escapeHeld=true;
    vote(0);return true;
}
static void guestKey(int k,unsigned edge){
    bool close=false;
    const char *target=nullptr;
    {
        SeatScope scope(k);
        auto &dc=scope.dc;
        auto *m=Menu_GetFocused(&dc);
        if(!m)return;
        if(edge&2){
            if(dc.openMenuCount==1)close=true;
            else {
                m->window.dynamicFlags[0]=0;
                --dc.openMenuCount;
                dc.menuStack[dc.openMenuCount-1].menu->window.dynamicFlags[0]|=6;
            }
        }else if(edge&4)Menu_SetPrevCursorItem(0,&dc,m,0);
        else if(edge&8)Menu_SetNextCursorItem(0,&dc,m,0,0);
        else {
            const int ix=m->cursorItem[0];
            if(ix<0 || ix>=m->itemCount)return;
            auto *it=m->items[ix];
            if(restricted(it) || ((it->dvarFlags&3) && !Item_EnableShowViaDvar(it,1)) || !Item_IsVisible(0,0,it) || !Window_HasFocus(0,&it->window))return;
            // Never run a root action script in the shared command buffer.
            if(dc.openMenuCount==1){
                if(!(edge&1))return;
                if(HasAction(it,"close pausedmenu") || HasAction(it,"\"back\""))close=true;
                else if(HasAction(it,"options_new_pc"))target="options_new_pc";
#ifndef KISAK_SP
                else if(HasAction(it,"open players"))target="players";
                else if(HasAction(it,"menu_friends"))target="menu_friends";
                else if(HasAction(it,"open callvote"))target="callvote";
                else if(HasAction(it,"scriptMenuResponse")){
                    for(auto response:{"changeclass_custom","changeclass_barebones","changeclass_marines","changeclass_opfor","changeteam"})
                        if(HasAction(it,response)){
                            close=CL_SplitGuestPauseResponse(response);
                            break;
                        }
                }
#endif
            }else if(it->dvar && (it->type==10 || it->type==9 || it->type==13 || it->type==11)){
                Item_HandleKey(0,&dc,it,(edge&16)?K_LEFTARROW:K_RIGHTARROW,1);
            }else if(edge&1){
                for(auto name:{"options_controls_new_pc","options_graphics","options_gamepad","options_sound","options_voice","options_game","options_multiplayer","options_view","options_move","options_combat","options_interact","options_coop"})
                    if(HasAction(it,name)){target=name;break;}
            }
        }
    }
    if(close)menuState(k,false);
    else if(target){
        auto &s=seats[k];
        auto &dc=s.context;
        if(dc.openMenuCount>=12)return;
        auto *next=Menus_FindByName(&dc,target);
        if(!next && dc.menuCount<32 && addPage(s,target,false))next=&s.pages.back().menu;
        if(!next)return;
        for(int i=0;i<dc.openMenuCount;i++)if(dc.menuStack[i].menu==next)return;
        SeatScope scope(k);
        auto &ui=scope.dc;
        ui.menuStack[ui.openMenuCount-1].menu->window.dynamicFlags[0]&=~2;
        ui.menuStack[ui.openMenuCount++]={next,0};
        next->window.dynamicFlags[0]=6;
        Menu_UpdatePosition(0,next);
        Menu_FocusFirstSelectableItem(0,&ui,next);
    }
}
static void guestMenuInput(int k,int p){
    auto &seat=seats[k];
    unsigned held=(GPad_GetButton(p,GPAD_A)>.2?1:0)|(GPad_GetButton(p,GPAD_B)>.2?2:0)|
        (GPad_GetButton(p,GPAD_UP)>.2 || GPad_GetStick(p,GPAD_LY)>.6?4:0)|
        (GPad_GetButton(p,GPAD_DOWN)>.2 || GPad_GetStick(p,GPAD_LY)<-.6?8:0)|
        (GPad_GetButton(p,GPAD_LEFT)>.2 || GPad_GetStick(p,GPAD_LX)<-.6?16:0)|
        (GPad_GetButton(p,GPAD_RIGHT)>.2 || GPad_GetStick(p,GPAD_LX)>.6?32:0);
    unsigned edge=held&~seat.held;
    seat.held=held;
    if(edge&60)seat.repeat=cls.realtime+350;
    else if(!edge && (held&60) && cls.realtime>=seat.repeat){edge=held&60;seat.repeat=cls.realtime+140;}
    if(edge)guestKey(k,edge);
}
void poll() {
    if(preview() && !std::getenv("BO1_QA_VIRTUAL")) return;
    if(!room.active && !CL_SplitScreenSessionRequested()) {
        if(pendingPad>=0) {
            const int value=pendingPad;pendingPad=-1;
            const int p=(value&15)-1;
            int next=-1;
            if(unsigned(p)<4) {
                if(GPad_IsActive(p) && int(family(p))==(value>>4))next=p;
                else for(int i=0;i<4;++i)if(GPad_IsActive(i) && int(family(i))==(value>>4)) {
                    if(next!=-1){next=-1;break;}
                    next=i;
                }
            }
            selectHost(next);
        }
        if(primary>=0 && !GPad_IsActive(primary)) selectHost(-1);
        for(int p=0;p<4;++p)
            if(GPad_IsActive(p) && intent(p)) {selectHost(p);break;}
        return;
    }
    if(Dvar_GetBool("gpad_enabled")!=(host()>=0))
        Dvar_SetBoolByName("gpad_enabled",host()>=0);
    syncPause();
    if(!playing()) return;
    for(int k=0;k<N4_Count();++k) {
        int p=N4_Port(k);
        if(p<0 || !GPad_IsActive(p)) {
            if(k && paused(k))menuState(k,false);
            startHeld[k]=true;seats[k].held=~0u;continue;
        }
        const bool start=GPad_GetButton(p,GPAD_START)>.2;
        if(start && !startHeld[k])vote(k);
        startHeld[k]=start;
        if(k && paused(k))guestMenuInput(k,p);
    }
}
static bool connected(int p) {
    return p<0 || (p<4 && ((preview() && !std::getenv("BO1_QA_VIRTUAL")) || GPad_IsActive(p)));
}
static void begin() {
    finishProfiles();
    records::setup();
    room=Room{};
    room.active=true;
    if(preview() && std::getenv("BO1_QA_VIRTUAL") && !std::getenv("BO1_QA_MIXED")) {
        room.active=false;
        testDevices(0,true);poll();testDevices(0,false);
        room.active=true;
    }
    int p=primary;
    if(preview() && !std::getenv("BO1_QA_VIRTUAL")) room.ports[0]=std::getenv("BO1_QA_MIXED") ? -1 : 0;
    else if(p>=0 && Dvar_GetBool("gpad_enabled") && connected(p)) room.ports[0]=p;
}
bool reserved(int port) {return port!=host();}
static bool commit() {
    if (!room.active) return false;
    room.needPad=room.count<2;
    for(int k=0;k<room.count;++k)
        if(!connected(room.ports[k])) room.needPad=true;
    if(room.needPad) return false;

    room.active=false;
    return true;
}
void freeze() { clearVotes(); records::begin(); N4_SetRoom(room.count,room.ports); }
static bool visible() {
    if(!room.active) return false;
    auto *m=Menu_GetFocused(&UI_GetInfo(0)->uiDC);
#ifdef KISAK_SP
    return zombieSelection && m && Named(m->window.name,"levels_zombie");
#else
    return splitLobby && m==&splitLobby->menu;
#endif
}
static void box(float x,float y,float w,float h,float a,float l=0) {
    float c[]={l,l,l,a};
    UI_FillRect(&scrPlaceFull,x,y,w,h,2,2,c);
}
static void write(float x,float y,const char *text,float scale=.30f,bool black=false,bool gold=false) {
    float v=black ? 0.f : 1.f;
    float c[]={v,gold?.72f:v,gold?.28f:v,1.f};
    if(auto *font=UI_GetFontHandle(&scrPlaceFull,0,scale))
        UI_DrawText(&scrPlaceFull,const_cast<char *>(text),256,font,x,y,2,2,scale,c,0);
}
static const char *actionTitle(const char *cmd);
float pauseBlur(int slot) {
    if(slot<=0 || !paused(slot))return 0.f;
    const float r=seats[slot].context.blurRadiusOut;
    return r>0.f?r:6.f;
}
static bool confirmed() {
    return unanimous() && sv_paused && cl_paused &&
        sv_paused->current.integer && cl_paused->current.integer;
}
void drawPause(int slot) {
    if(slot<=0 || slot>=N4_Count() || !paused(slot))return;
    if(!guestAlive(slot)){menuState(slot,false);return;}
    bool painted=false;
    {
        SeatScope scope(slot);
        auto &dc=scope.dc;
        ScreenPlacementStack stack{};
        // Match Menu_PaintAll. Blur is applied by the scene pass on the next frame.
        dc.blurRadiusOut=0.f;
        // Guest views bypass the host-only cinematic dimmer. Stretch to
        // this viewport's full virtual rect, including extra-wide splits.
        float dim[4]={0,0,0,.52f};
        UI_FillRect(&scrPlaceView[0],0,0,640,480,4,4,dim);
        if(dc.openMenuCount>2 && Named(dc.menuStack[1].menu->window.name,"options_new_pc")){
            Menu_Paint(0,&dc,&stack,dc.menuStack[1].menu,(const ScreenPlacement*)-1);
        }
        painted=Menu_Paint(0,&dc,&stack,Menu_GetFocused(&dc),(const ScreenPlacement*)-1)!=0;
    }
    if(!painted){menuState(slot,false);return;}
    if(slot==1 && confirmed()) {
        auto *v=&scrPlaceView[slot];
        const char *msg=Dvar_GetInt("loc_language")==5?"PARTIDA EN PAUSA":"GAME PAUSED";
        float dark[]={.012f,.018f,.024f,.84f},gold[]={1.f,.70f,.18f,1.f},white[]={1,1,1,1};
        if(auto *font=UI_GetFontHandle(v,0,.35f)){
            const float w=UI_TextWidth(msg,0,font,.35f)+40.f;
            const float x=-.5f*w;
            UI_FillRect(v,x,-221,w,26,2,2,dark);
            for(int i=0;i<2;++i)UI_FillRect(v,x+9+i*6.f,-215,3.5f,14,2,2,gold);
            UI_DrawText(v,const_cast<char*>(msg),64,font,x+28,-202,2,2,.35f,white,0);
        }
    }
}
static void roster() {
    char line[128],icon[12]{};
    const float x=72, y=-182;
    box(x,y-24,216,22,.74f);
    write(x+7,y-8,"LOCAL",.28f);
    snprintf(line,sizeof line,"%d / 4",room.count);
    write(x+181,y-8,line,.28f);
    int open=0;
    for(int i=0;i<4;++i) {
        float top=y+i*24.f;
        box(x,top,216,22,i<room.count?.57f:.30f);
        bool warn=false;
        if(i<room.count) {
            int p=room.ports[i];
            warn=!connected(p);
            const char *user=records::names[records::chosen[i]];
            if (p<0) snprintf(line,sizeof line,"P1  %s    Tab  Profile",user);
            else {
                char profile[12];
                label(p,2,profile);
                label(p,i ? 1 : 0,icon);
                snprintf(line,sizeof line,"P%d  %s    %s %s   %s %s",i+1,user,
                    warn ? "" : profile,warn ? "Reconnect" : "Profile",warn ? "" : icon,warn ? "" : i ? "Leave" : "Select");
#ifndef KISAK_SP
                if (!i && !warn) {
                    char b[12];
                    label(p,1,b);
                    snprintf(line,sizeof line,"P1  %s   %s Profile  %s Select  %s Back",user,profile,icon,b);
                }
#endif
            }
        } else {
            while(open<4 && (room.seat(open)>=0 || !connected(open))) ++open;
            if(open<4) {
                label(open,0,icon);
                snprintf(line,sizeof line,"Press %s to Play   /   %s  #%d",icon,modelName(open),open+1);
                ++open;
            } else strcpy_s(line,"Add Controller For Split Screen");
        }
        float scale=.285f;
        if(auto *font=UI_GetFontHandle(&scrPlaceFull,0,scale)) {
            int w=UI_TextWidth(line,128,font,scale);
            if(w>202) scale*=202.f/w;
        }
        write(x+7,top+16,line,scale,false,warn);
    }
    if(room.needPad) write(x+4,y+113,"Connect players before starting",.28f,false,true);
}
#ifdef KISAK_SP
static bool choose(itemDef_s *it) {
    if(!room.active || !zombieSelection || !it->parent || !Named(it->parent->window.name,"levels_zombie")) return false;
    if(HasAction(it,"close blackout_3d_tv") && !HasAction(it,"ui_load_level")) {
        room.picker=false;
        return true;
    }
    for(auto *e=it->onEvent;e;e=e->next) if(Named(e->name,"action"))
        for(auto *s=e->eventScript;s;s=s->next) {
            auto *p=s->action ? strstr(s->action,"ui_load_level") : nullptr;
            if(!p) continue;
            p+=strlen("ui_load_level");
            p+=strspn(p," \t\"");
            auto n=strcspn(p,"\"; \t");
            if(!n || n>=sizeof room.map) return true;
            char map[64]{};
            memcpy(map,p,n);
            if(CL_SplitScreenCanStartMap(map)) {
                strcpy_s(room.map,map);
                room.checked=false;
                room.picker=false;
                room.focus=0;
            }
            return true;
        }
    return false;
}
static void zombies() {
    if (!room.checked) {
        room.checked=true;
        char img[80];
        snprintf(img,sizeof img,"preview_%s",room.map);
        room.previewImage=DB_FindXAssetHeader(ASSET_TYPE_MATERIAL,img,false,0).material;
        if(room.previewImage && DB_IsXAssetDefault(ASSET_TYPE_MATERIAL,img)) room.previewImage=nullptr;
        if(!room.previewImage)
            for(int j=0;j<sharedUiInfo.mapCount;++j)
                if(Named(sharedUiInfo.mapList[j].mapLoadName,room.map)) {
                    room.previewImage=UI_GetLevelShot(j);
                    break;
                }
    }
    write(-282,-190,"SPLIT SCREEN",.49f);
    char icon[12]{},line[96];
    int port=room.ports[0];
    if(port>=0) label(port,0,icon);
    for(int k=0;k<2;++k) {
        float y=-169.f+29*k;
        bool sel=k==room.focus;
        box(-284,y,202,26,sel?.96f:.45f,sel?1.f:0.f);
        snprintf(line,sizeof line,"%s  %s",sel?icon:"",k ? "CHANGE MAP" : "START MATCH");
        write(-278,y+19,line,.35f,sel);
    }
    if (room.previewImage) {
        const float white[]={1,1,1,1};
        UI_DrawHandlePic(&scrPlaceFull,-284,21,202,135,2,2,white,room.previewImage);
    }
    box(-284,106,202,50,.69f);
    write(-275,147,"ZOMBIES",.245f,false,true);
    auto *title=UI_GetMapDisplayName(room.map);
    const char *name=title && *title ? title : room.map;
    float scale=.34f;
    if(auto *font=UI_GetFontHandle(&scrPlaceFull,0,scale)) {
        int width=UI_TextWidth(name,128,font,scale);
        if(width>182) scale*=182.f/width;
    }
    write(-275,128,name,scale);
    if(port>=0) label(port,1,icon);
    snprintf(line,sizeof line,"%s  Back",port<0 ? "Esc" : icon);
    write(-280,198,line);
}
static int hit(float x,float y) {
    if(x>=-284 && x<=-82) {
        if(y>=-169 && y<=-143) return 0;
        if(y>=-140 && y<=-114) return 1;
        if(y>=21 && y<=156) return 1;
        if(y>=177 && y<=206 && x<-195) return 2;
    }
    return -1;
}
static int pointer(int x,int y) {
    float s=float(ScrPlace_HiResGetScale());
    return hit(float(ScrPlace_ApplyXinverse(&scrPlaceFull,x/s,2)),
               float(ScrPlace_ApplyYinverse(&scrPlaceFull,y/s,2)));
}
#endif
#include "bo1_guide.inl"
bool mouse(int x,int y) {
    if(guideOpen)return true;
#ifdef KISAK_SP
    if(visible() && !room.picker) {
        int i=pointer(x,y);
        if(i==0 || i==1) room.focus=i;
        return true;
    }
#endif
    return false;
}
bool key(int k,int down) {
    if(guideKey(k,down))return true;
    if(visible() && !room.picker && (k==K_BUTTON_X || k==K_TAB)) {
        if(down==1) records::rotate(0,room.count);
        return true;
    }
#ifdef KISAK_SP
    if(!visible()) return false;
    bool back=k==K_ESCAPE || k==K_MOUSE2 || k==K_BUTTON_B;
    if(room.picker) {
        if(!back) return false;
        if(down) room.picker=false;
        return true;
    }
    if(!down) return true;
    if(k==K_MOUSE1) {
        int x=0,y=0;
        auto &dc=UI_GetInfo(0)->uiDC;
        int i=::BO1_PointerAtClick(x,y) ? pointer(x,y) :
            pointer(int(dc.cursor.x*scrPlaceFull.scaleVirtualToFull[0]*ScrPlace_HiResGetScale()),
                    int(dc.cursor.y*scrPlaceFull.scaleVirtualToFull[1]*ScrPlace_HiResGetScale()));
        if(i<0) return true;
        if(i==2) back=true;
        else room.focus=i;
    }
    if(back) { room.active=false; zombieSelection=false; return false; }
    if(k==K_UPARROW || k==K_DOWNARROW || k==K_DPAD_UP || k==K_DPAD_DOWN ||
       k==K_APAD_UP || k==K_APAD_DOWN ||
       k==K_MWHEELUP || k==K_MWHEELDOWN) room.focus^=1;
    if(k==K_ENTER || k==K_BUTTON_A || k==K_MOUSE1) {
        if(room.focus) {
            room.picker=true;
            for(auto &last:room.last) last=7;
        }
        else if(CL_SplitScreenCanStartMap(room.map) && commit()) {
            zombieSelection=false;
            StartSelectedMap(&UI_GetInfo(0)->uiDC,room.map);
        }
    }
    return true;
#else
    return false;
#endif
}
bool paint() {
    if(!visible() || room.picker) return false;
    if(!preview() && !IN_IsForegroundWindow()) {
        for(auto &last:room.last) last=7;
    } else if(!preview())
        for(int p=0;p<4;++p) {
            bool ok=connected(p);
            unsigned held=ok ? (GPad_GetButton(p,GPAD_A)>.15 ? 1u:0u) |
                               (GPad_GetButton(p,GPAD_B)>.15 ? 2u:0u) |
                               (GPad_GetButton(p,GPAD_X)>.15 ? 4u:0u) : 0;
            room.sample(p,ok,held);
        }
#ifdef KISAK_SP
    zombies();
    roster();
    return true;
#else
    return false;
#endif
}
void afterPaint() {
    showingDiagram=guideOpen;
    drawGuide();
    showingDiagram=false;
    if(host()>=0 && !room.active && !CL_SplitGuestDrawingMenu()) {
        auto *m=Menu_GetFocused(&UI_GetInfo(0)->uiDC);
        if(m && Named(m->window.name,"main_lockout")){
            char icon[12],msg[80];
            label(host(),5,icon);
            snprintf(msg,sizeof msg,"%s   Start",icon);
            write(-26,202,msg,.38f);
        } else if(m && (Named(m->window.name,"main_text") || Named(m->window.name,"main_online"))){
            char a[12],b[12],msg[80];label(host(),0,a);label(host(),1,b);
            snprintf(msg,sizeof msg,"%s  Select       %s  Back",a,b);
            write(-279,210,msg,.34f);
        }
    }
#ifdef KISAK_SP
    if(visible() && room.picker && room.ports[0]>=0) {
        char a[12],b[12],s[80];
        label(room.ports[0],0,a);label(room.ports[0],1,b);
        snprintf(s,sizeof s,"%s Select     %s Back",a,b);
        write(-278,208,s);
    }
#else
    if(visible()) { paint(); roster(); }
    if(CL_SplitGuestDrawingMenu()) {
        int p=N4_Port(N4_Slot());
        char a[12],b[12],s[96];
        label(p,0,a); label(p,1,b);
        snprintf(s,sizeof s,"P%d     %s Select     %s Back",N4_Slot()+1,a,b);
        box(-100,187,200,28,.72f);
        write(-89,207,s,.34f);
    }
#endif
}
}

#include "bo1_buttons.h"
#include <ui/bo1_native_arrows.h>
#include <client/bo1_online.h>
#include <openblops_directory/directory_engine.h>
#include "bo1_fit.h"
#include "bo1_help_lines.h"
#include <client/bo1_guestid.h>
#pragma comment(lib,"Advapi32.lib")
#include <cgame_mp/cg_main_mp.h>
#include <client/bo1_screens.h>
#include <sound/bo1_audio.h>
#include <sound/snd_bank.h>
#include <client/bo1_secure.h>
#include <client/bo1_return.h>
#include <memory>
#include <wincrypt.h>
#pragma comment(lib,"Crypt32.lib")
#include "bo1_lobby_metrics.h"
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
#include <win32/bo1_campaign_info.h>
#include "bo1_progress.inl"
#ifdef KISAK_MP
#include <client/bo1_lan_cards.h>
#include "bo1_card_ui.h"
#include <live/bo1_local_classes.h>
#include <live/live_stats.h>
#include <live/live_storage.h>
#include <client/cl_rank.h>
#endif
namespace bo1pad {
static bool preview() {
    static const bool active=N4_BackgroundTest() && (Named(std::getenv("BO1_MENU_TRACE"),"splitpads") ||
        (Named(std::getenv("BO1_MENU_TRACE"),"lan") && std::getenv("NEXO_QA_LAN_SPLIT")));
    return active;
}
// Port-local artwork overrides for drivers which expose a virtual Xbox pad.
// Never change SDL inputs, seat ownership or identity when previewing artwork.
constexpr const char *promptKeys[]={"Xbox360","XboxOne","XboxSeries","DS3","DS4","DS4V2","DualSense","Edge",
    "SwitchPro","JoyCon","SwitchPro2","JoyCon2","WiiUPro","WiiUGamePad","SteamDeck","SteamController","SteamController2"};
constexpr Family promptTypes[]={Xbox,Xbox,Xbox,DS3,DS4,DS4,DualSense,DualSense,
    SwitchPro,JoyCon,SwitchPro2,JoyCon2,WiiUPro,WiiUGamePad,SteamDeck,SteamController,SteamController2};
struct PromptPrefs {
    char path[MAX_PATH]{};
    int page[4]={-1,-1,-1,-1};
    PromptPrefs(){
        const char *home=BO1_Home();
        if(!home || !*home)return;
        const int len=std::snprintf(path,sizeof path,"%s\\mandos.ini",home);
        if(len<=0 || len>=MAX_PATH){path[0]=0;return;}
        for(int p=0;p<4;++p){
            char field[]="XInput0",s[48]{};field[6]+=p;
            GetPrivateProfileStringA("Prompts",field,"Auto",s,sizeof s,path);
            for(int j=0;j<int(sizeof promptKeys/sizeof *promptKeys);++j)if(Named(s,promptKeys[j]))page[p]=j;
            if(Named(s,"PS3"))page[p]=3;
            if(Named(s,"PS4") || Named(s,"DualShock 4"))page[p]=4;
            if(Named(s,"PS5"))page[p]=6;
            if(Named(s,"DualSense Edge"))page[p]=7;
        }
    }
    bool save(int p,int index){
        if(unsigned(p)>=4 || !path[0] || index< -1 || index>=int(sizeof promptKeys/sizeof *promptKeys))return false;
        char field[]="XInput0";field[6]+=p;
        const char *value=index<0?"Auto":promptKeys[index];
        if(!WritePrivateProfileStringA("Prompts",field,value,path))return false;
        char saved[48]{};
        GetPrivateProfileStringA("Prompts",field,"",saved,sizeof saved,path);
        if(std::strcmp(saved,value))return false;
        page[p]=index;return true;
    }
};
static PromptPrefs &promptPrefs(){static PromptPrefs prefs;return prefs;}
static Family family(int port){
    if(unsigned(port)>=4)return Xbox;
    const auto page=promptPrefs().page[port];
    return page<0?detected(port):promptTypes[page];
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
    // N4_Slot defaults to one outside guest work. Resolve only explicit draw scopes.
    extern thread_local int drawingSeat;
    const int p=CL_SplitGuestDrawingMenu()?N4_Port(N4_Slot()):
        drawingSeat>0?N4_Port(drawingSeat):host();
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
    bool active=false, picker=false, needPad=false, lan=false;
    NexoLan::LocalNames aliases{};
    const char *display(int slot)const{
        if(!lan)return records::names[records::chosen[slot]];
        static thread_local char labels[4][NexoLan::maxName+1]{};
        return NexoLan::GuestId::assigned(aliases.text[slot],slot,labels[slot]);
    }
    bool listed=true, joinInProgress=true, needNetwork=false;
    int waitPlayers=2;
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
            if(lan && NexoLan::Ice::sharedHost() && count+NexoLan::Ice::count()>=NexoLan::seats)return;
            records::select(count);
            aliases.text[count][0]=0;
            ports[count++]=p;
            needPad=false;
        } else if(k>0 && (edge&2)) {
            for(int j=k+1;j<count;++j) {
                ports[j-1]=ports[j];
                records::chosen[j-1]=records::chosen[j];
                strcpy_s(aliases.text[j-1],aliases.text[j]);
            }
            ports[--count]=-1;
        } else if(!lan && k>0 && edge==4) records::rotate(k,count);
    }
};
static Room room,returnRoom;
static bool nexoGuest=false;
// Text, icon materials and input use the same centred menu placement.
// Never retain a modified placement across a transition or gameplay frame.
struct PanelCanvas {
    const ScreenPlacement before;
    PanelCanvas():before(scrPlaceFull){scrPlaceFull=NexoFit::canvas(before);}
    ~PanelCanvas(){scrPlaceFull=before;}
    PanelCanvas(const PanelCanvas&)=delete;
    PanelCanvas& operator=(const PanelCanvas&)=delete;
};
static bool retainedPassword(){
    return NexoLan::Lobby::host() && NexoLan::Lobby::locked;
}
static int waitingPlayers(){
    if(!room.lan || !NexoLan::Lobby::host())return 0;
    int count=0;
    for(auto &v:NexoLan::Lobby::visitors)if(v.present && count+room.count<NexoLan::seats)++count;
    return count;
}
#ifdef KISAK_MP
static int reservedRoomSeats(){
    if(!room.active || !room.lan)return 0;
    return SplitBots::reservedPeople(room.count,waitingPlayers(),
        NexoLan::Ice::active()?NexoLan::Ice::count():0,room.waitPlayers);
}
#endif
static const char *visitor(int n){
    for(auto &v:NexoLan::Lobby::visitors)if(v.present && n--==0)return v.player.name;
    return "";
}
// Never pass a password through dvars, console commands, LAN announcements or saves.
struct LanSecret {
    static constexpr size_t capacity=1024*1024;
    std::unique_ptr<char[]> bytes;
    size_t used=0;
    const char *get()const{return used?bytes.get():"";}
    void clear(){
        if(bytes)SecureZeroMemory(bytes.get(),used+1);
        bytes.reset();used=0;
    }
    bool append(const char *s,size_t n){
        if(!n || n>capacity-used)return false;
        if(!bytes)bytes.reset(new(std::nothrow) char[capacity+1]);
        if(!bytes)return false;
        std::memcpy(bytes.get()+used,s,n);
        used+=n;bytes[used]=0;
        return true;
    }
    void erase(){
        if(!used)return;
        size_t p=used-1;
        while(p && (static_cast<unsigned char>(bytes[p])&0xc0)==0x80)--p;
        SecureZeroMemory(bytes.get()+p,used-p);
        used=p;
    }
    ~LanSecret(){clear();}
};
// Hide the pre-lobby secret while the player is elsewhere in Settings.
// The editor and the KDF own separate, short-lived plaintext buffers.
struct StagedRoomSecret {
    std::unique_ptr<char[]> sealed;
    size_t used=0;
    static DWORD padded(size_t n){
        constexpr size_t block=CRYPTPROTECTMEMORY_BLOCK_SIZE;
        return static_cast<DWORD>((n+block-1)/block*block);
    }
    void clear(){
        if(sealed)SecureZeroMemory(sealed.get(),padded(used));
        sealed.reset();used=0;
    }
    ~StagedRoomSecret(){clear();}
    bool save(LanSecret &editor){
        if(!editor.used){clear();editor.clear();return true;}
        const auto length=padded(editor.used);
        std::unique_ptr<char[]> next(new(std::nothrow) char[length]());
        if(!next)return false;
        std::memcpy(next.get(),editor.get(),editor.used);
        if(!CryptProtectMemory(next.get(),length,CRYPTPROTECTMEMORY_SAME_PROCESS)){
            SecureZeroMemory(next.get(),length);return false;
        }
        clear();sealed.swap(next);used=editor.used;editor.clear();return true;
    }
    bool read(LanSecret &plain)const{
        plain.clear();
        if(!used)return true;
        const auto length=padded(used);
        if(!plain.append(sealed.get(),length))return false;
        if(!CryptUnprotectMemory(plain.bytes.get(),length,CRYPTPROTECTMEMORY_SAME_PROCESS) ||
           std::memchr(plain.bytes.get(),0,used)){
            plain.clear();return false;
        }
        SecureZeroMemory(plain.bytes.get()+used,length-used+1);
        plain.used=used;
        return true;
    }
};
static StagedRoomSecret hostSecret;
// Temporary input ownership only while naming a guest. Never replace primary.
static int namePort=-1;
int lanSeats(){return room.lan ? room.count : 0;}
#ifdef KISAK_MP
static int classSeat=-1;
// Playercard shares the private controller/seat handoff, but must never
// swap or commit class stats just because somebody edited an emblem.
static bool cardEditor=false;
static unsigned classKeys[4]{};
static bool visible();
static bool connected(int p);
static void closeClasses() {
    if(classSeat<0)return;
    if(!cardEditor)LocalClasses::finish();
    cardEditor=false;
    classSeat=-1;
}
static bool openPlayercard(int slot) {
    if(classSeat>=0 || NexoLan::panel() || !visible() || splitLobby->editing ||
       slot<0 || slot>=room.count || !connected(room.ports[slot]))return false;
    auto *dc=&UI_GetInfo(0)->uiDC;
    if(!Menus_FindByName(dc,"menu_playercard_self"))return false;
    classSeat=slot;
    cardEditor=true;
    if(Menus_OpenByName(0,dc,"menu_playercard_self"))return true;
    closeClasses();
    return false;
}
static bool openClasses(int k) {
    if(classSeat>=0 || !visible() || k<0 || k>=room.count || !LocalClasses::begin(records::chosen[k]))return false;
    classSeat=k;
    return true;
}
static void guestClasses(int k,bool shortcut) {
    if(NexoLan::panel() || !visible() || splitLobby->editing || classSeat>=0 || k<=0)return;
    auto *dc=&UI_GetInfo(0)->uiDC;
    auto &menu=splitLobby->menu;
    for(int i=0;i<menu.itemCount;++i) {
        auto *it=menu.items[i];
        if(!HasAction(it,"open cac_main") || (!shortcut && !Window_HasFocus(0,&it->window)))continue;
        if(!openClasses(k))return;
        Item_SetFocus(0,dc,it,dc->cursor.x,dc->cursor.y);
        Item_Action(0,dc,it);
        return;
    }
}
static void classInput() {
    if(classSeat>=0) {
        if(!room.active || visible())closeClasses();
        else if(classSeat>0 && !GPad_IsActive(room.ports[classSeat])) {
            // Keep the disconnected player's editor private until it closes.
            UI_KeyEvent(0,K_BUTTON_B,1);
            UI_KeyEvent(0,K_BUTTON_B,0);
        }
        return;
    }
    if(!room.active || preview() || !IN_IsForegroundWindow())return;
    for(int p=0;p<4;++p) {
        int k=room.seat(p);
        unsigned held=k>0 && GPad_IsActive(p) ?
            ((GPad_GetButton(p,GPAD_Y)>.15?2u:0u)|(GPad_GetButton(p,GPAD_A)>.15?1u:0u)|
             (GPad_GetButton(p,GPAD_R3)>.15?4u:0u)):5u;
        unsigned edge=held&~classKeys[p];
        classKeys[p]=held;
        if(!NexoLan::panel() && k>0 && edge && visible()){
            if(edge&4)openPlayercard(k);
            else guestClasses(k,(edge&2)!=0);
        }
    }
}
#endif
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
#ifdef KISAK_MP
    if(room.active && classSeat>=0)return room.ports[classSeat];
#endif
    if(room.active && namePort>=0 && (preview() || GPad_IsActive(namePort)))return namePort;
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
    // Visual overrides are never an input device identity.
    return p<0 || room.active || CL_SplitScreenSessionRequested()?0:((int(detected(p))<<4)|(p+1));
}
static int pendingPad=-1;
void resumePad(int token){pendingPad=token;}
bool keyboard(bool intentional) {
    if(intentional)pendingPad=-1;
    if(room.active && NexoLan::panel())return true;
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
static void box(float x,float y,float w,float h,float a,float l=0) {
    float c[]={l,l,l,a};
    UI_FillRect(&scrPlaceFull,x,y,w,h,2,2,c);
}
static void write(float x,float y,const char *text,float scale=.30f,bool black=false,bool gold=false) {
    float v=black ? 0.f : 1.f;
    float c[]={v,gold?.72f:v,gold?.28f:v,1.f};
    if(auto *font=UI_GetFontHandle(&scrPlaceFull,0,scale))
        UI_DrawText(&scrPlaceFull,const_cast<char *>(text),0x7fffffff,font,x,y,2,2,scale,c,0);
}
// Captions and values occupy the same virtual cells at every aspect ratio.
// Reserve the final pixel for the antialiased edge of the last glyph.
static void cellText(float left,float right,float baseline,const char *s,float scale,
                     bool black=false,bool gold=false,float align=0.f){
    if(!s || !*s || right-left<2.f || !(scale>0.f))return;
    float width=0;
    for(int n=0;n<6;++n){
        auto *font=UI_GetFontHandle(&scrPlaceFull,0,scale);
        if(!font)return;
        width=float(UI_TextWidth(s,0,font,scale));
        if(width<=right-left)break;
        scale*=(right-left-1.f)/width;
    }
    write(left+(std::max)(0.f,right-left-width)*align,baseline,s,scale,black,gold);
}
static float linkFooterX(float right,bool){return right-112.f;}
static int partyComputers(){
    return 1+(NexoLan::Ice::sharedHost()?waitingPlayers():NexoLan::Ice::count());
}
static void lanFooter(float x,float right,bool zm){
    char privacy[12]="Tab",details[12]="F1";
    const int port=room.ports[0];
    if(port>=0){label(port,2,privacy);label(port,3,details);}
    const float link=linkFooterX(right,zm);
    cellText(x,link-8.f,210,va("%s  %s",privacy,LocalLanguage::menu("Party Privacy")),.31f);
    if(NexoLan::Ice::sharedHost())
        cellText(link,right,210,va("%s  %s",details,LocalLanguage::menu("Room link")),.31f,false,true);
    else if(zm)cellText(link,right,210,va("%s  %s",details,LocalLanguage::menu(NexoLan::Ice::active()?"Info":"LAN Info")),.31f);
    if(room.needNetwork)cellText(x,right,152,LocalLanguage::menu("Connect Ethernet or Wi-Fi to start."),.29f,false,true);
}
#include "bo1_screen_menu.inl"
void clearVotes() {
    for(auto &s:MonitorMenu::state)s={};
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
    if(!open){MonitorMenu::state[slot]={};releaseSeat(seats[slot]);}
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
    if(slot && *CL_SplitMenuFocus(slot))return;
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
        if(!m || MonitorMenu::input(k,edge))return;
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
                    // A settings script closes several pages before it opens
                    // its target. Only follow the actual open command.
                    if(HasAction(it,va("open %s ;",name))){target=name;break;}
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
        (GPad_GetButton(p,GPAD_RIGHT)>.2 || GPad_GetStick(p,GPAD_LX)>.6?32:0)|
        (GPad_GetButton(p,GPAD_R_SHLDR)>.2?64:0)|
        (GPad_GetButton(p,GPAD_L_SHLDR)>.2?128:0);
    unsigned edge=held&~seat.held;
    seat.held=held;
    if(edge&60)seat.repeat=cls.realtime+350;
    else if(!edge && (held&60) && cls.realtime>=seat.repeat){edge=held&60;seat.repeat=cls.realtime+140;}
    if(edge)guestKey(k,edge);
}
void poll() {
#ifdef KISAK_MP
    classInput();
#endif
    if(preview() && !std::getenv("BO1_QA_VIRTUAL")) return;
    if(!room.active && !CL_SplitScreenSessionRequested()) {
        if(pendingPad>=0) {
            const int value=pendingPad;pendingPad=-1;
            // The other frontend may have changed HUD choices while this
            // process was parked. Reload once, never from the draw loop.
            promptPrefs()=PromptPrefs{};
            const int p=(value&15)-1;
            int next=-1;
            if(unsigned(p)<4) {
                if(GPad_IsActive(p) && int(detected(p))==(value>>4))next=p;
                else for(int i=0;i<4;++i)if(GPad_IsActive(i) && int(detected(i))==(value>>4)) {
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
    hostSecret.clear();namePort=-1;room=Room{};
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
static void updateSharedRoster(){
    if(!room.active || !room.lan || !NexoLan::Lobby::host() || !NexoLan::Ice::sharedHost())return;
    auto &view=NexoLan::Lobby::last;
    auto &s=view.server;
    if(room.count<1 || room.count>4 || !NexoLan::validName(room.aliases.text[0]))return;
    // The protocol requires zero padding. I_strncpyz leaves the tail from
    // the previous value intact after a switch to a shorter name/map/mode.
    s={};
    s.address=NexoLan::Ice::host;
    s.players=room.count;
    I_strncpyz(s.name,room.display(0),sizeof s.name);
    const char *selected=NexoLan::zombies?room.map:Dvar_GetString("ui_mapname");
    if(Content_MapPresent(selected))I_strncpyz(s.map,selected,sizeof s.map);
    I_strncpyz(s.mode,NexoLan::zombies?"zom":Dvar_GetString("ui_gametype"),sizeof s.mode);
    for(int i=0;i<s.players;i++){
        auto &entry=view.players[i];
        entry={};
        // Reserve each seat while its name editor is open. Do not expose
        // an unfinished alias or let an empty name invalidate the roster.
        entry.loading=!NexoLan::validName(room.aliases.text[i]);
        char scratch[NexoLan::maxName+1]{};
        const char *label=entry.loading?NexoLan::GuestId::assigned("NEXO",i,scratch):room.display(i);
        I_strncpyz(entry.name,label,sizeof entry.name);
    }
}
static bool commit() {
    if (!room.active) return false;
    if(room.lan && NexoLan::Ice::sharedHost() && (!NexoLan::Lobby::host() ||
       room.count+waitingPlayers()<2 || room.count+NexoLan::Ice::count()>NexoLan::seats))return false;
    room.needPad=!room.lan && room.count<2;
    if(room.lan)NexoLan::expect((std::max)(room.waitPlayers,room.count));
    for(int k=0;k<room.count;++k)
        if(!connected(room.ports[k])) room.needPad=true;
    if(room.needPad)return false;
    if(room.lan){
        room.needNetwork=!NexoLan::Lobby::host() && !NexoLan::prepare();
        if(room.needNetwork)return false;
        NexoLan::setListed(room.listed && !NexoLan::Ice::active());
        NexoLan::setJoinInProgress(room.joinInProgress);
        for(int i=0;i<room.count;i++)if(!NexoLan::validName(room.aliases.text[i]))return false;
        if(NexoLan::Lobby::host()){
            if(NexoLan::secureState()!=NexoLan::SecureState::Ready){room.needNetwork=true;return false;}
        }else{
            LanSecret plain;
            if(!hostSecret.read(plain) || !NexoLan::secureHost(plain.get())){
                NexoLan::secureStop();room.needNetwork=true;return false;
            }
        }
        hostSecret.clear();
#ifdef KISAK_MP
        // Re-evaluate at Start Match. A guest may have joined since the
        // dialog was closed, or the host may have switched game modes.
        SplitBots::prepareRoom(room.count,reservedRoomSeats(),Dvar_GetString("ui_gametype"));
#endif
        // Commit closes every admission path, even for a previously unlimited
        // link. Authenticated guests can still use the channels staged below.
        if(NexoLan::Ice::sharedHost())NexoLan::Ice::lockRoom();
        returnRoom=room;returnRoom.previewImage=nullptr;returnRoom.checked=false;
        NexoLan::stage(room.aliases);
    }
    room.active=false;
    return true;
}
void freeze() {
#ifdef KISAK_MP
    closeClasses();
    LocalClasses::select(records::chosen,room.count);
#endif
    clearVotes(); records::begin(); N4_SetRoom(room.count,room.ports);
}
static bool visible() {
    if(!room.active) return false;
    auto *m=Menu_GetFocused(&UI_GetInfo(0)->uiDC);
#ifdef KISAK_SP
    return zombieSelection && m && Named(m->window.name,"levels_zombie");
#else
    return splitLobby && m==&splitLobby->menu;
#endif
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
        MonitorMenu::draw(slot);
    }
    if(!painted){menuState(slot,false);return;}
    if(slot==1 && confirmed()) {
        auto *v=&scrPlaceView[slot];
        const char *msg=LocalLanguage::caption("GAME PAUSED","PARTIDA EN PAUSA");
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
// Both lobbies use join order, independently of the pad port and profile.
#ifdef KISAK_SP
Material *titleTicket(Material *base,int id);
bool drawTitle(const char *caption,const float *color) {
    auto *base=sharedUiInfo.assets.whiteMaterial;
    int port=host();
    if(port<0) {
        // Leave translations we cannot typeset to the game's localized font.
        if(!Named(caption,"Press Any Key"))return false;
        auto *text=titleTicket(base,0);
        if(!text)return false;
        UI_DrawHandlePic(&scrPlaceFull,-61,101.5f,122,21,2,2,color,text);
    } else {
        auto *press=titleTicket(base,1);
        auto *button=titleTicket(base,2);
        auto *key=titleTicket(base,3+int(family(port)));
        if(!press || !button || !key)return false;
        UI_DrawHandlePic(&scrPlaceFull,-68,101.5f,47,17,2,2,color,press);
        UI_DrawHandlePic(&scrPlaceFull,-16,97,26,26,2,2,color,key);
        UI_DrawHandlePic(&scrPlaceFull,15,101.5f,53,17,2,2,color,button);
    }
    return true;
}
#endif
Material *seatTicket(Material *white,int index);
static void drawSeatBadge(int slot,float listX,float centerY) {
    constexpr float side=LobbyMetrics::badgeSize;
    if(slot<0 || slot>=room.count) return;
    const float white[]={1,1,1,1};
    if(auto *badge=seatTicket(sharedUiInfo.assets.whiteMaterial,slot))
        UI_DrawHandlePic(&scrPlaceFull,listX-LobbyMetrics::badgeOffset-side*.5f,centerY-side*.5f,
                         side,side,2,2,white,badge);
}
#ifdef KISAK_SP
static bool solo,options,aiEnabled;
static int allies=1,training=1;
static bool mouseMinus;
static bool mapRejected=false;
static unsigned mapRejectedAt=0;
#include "bo1_zombie_lobby.inl"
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
            if(room.lan && (std::strncmp(map,"zombie_",7) || !CL_SplitScreenCanStartMap(map))){
                mapRejected=true;mapRejectedAt=GetTickCount();
                return true;
            }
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
    zmControls();
}
static int pointer(int x,int y) {
    float s=float(ScrPlace_HiResGetScale());
    return hit(float(ScrPlace_ApplyXinverse(&scrPlaceFull,x/s,2)),
               float(ScrPlace_ApplyYinverse(&scrPlaceFull,y/s,2)));
}
#endif
#include "bo1_guide.inl"
#ifndef KISAK_SP
// Compact MP rows use native rank assets, followed by the emblem on
// transparency. Keep columns fixed for empty seats and unresolved profiles.
namespace Roster {
    constexpr float top=-184.f;
    constexpr float iconX=15.f, iconSide=13.f, emblemX=31.f;
    constexpr float emblemSide=LobbyMetrics::rowHeight-2.f;
    constexpr float inset=emblemX+emblemSide+4.f;
    static_assert(iconX+iconSide<emblemX && iconSide<=LobbyMetrics::rowHeight);
    static void drawRank(float x,float y,int localSlot,int wireSeat,int style,int level){
        int rank=-1,prestige=-1;
        if(!NexoLan::Cards::rosterRank(localSlot,wireSeat,rank,prestige)){
            // Older peers send only the display level. Do not give them
            // the local player's prestige or guess a default badge.
            if(level<1 || level>50)return;
            rank=level-1;
            prestige=-1;
        }
        if(unsigned(rank)>=50)return;
        Material *icon=nullptr;
        if(style!=1 && unsigned(prestige)<=15)CL_GetRankIcon(rank,prestige,&icon);
        const float white[]={1,1,1,1};
        if(icon)UI_DrawHandlePic(&scrPlaceFull,x+iconX,y+(LobbyMetrics::rowHeight-iconSide)*.5f,
                                 iconSide,iconSide,2,2,white,icon);
        if(style==2 && icon)return;
        const char *number=CL_GetRankData(rank,MP_RANKTABLE_DISPLAYLEVEL);
        const float scale=.24f;
        auto *font=UI_GetFontHandle(&scrPlaceFull,0,scale);
        if(!font || !number || !*number)return;
        const float start=x+(iconX-UI_TextWidth(number,4,font,scale))*.5f;
        UI_DrawText(&scrPlaceFull,const_cast<char *>(number),4,font,start,
                    LobbyMetrics::nameY(y+LobbyMetrics::rowHeight*.5f,scale,true),2,2,scale,white,3);
    }
    struct Line {
        char label[128]{};
        void draw(float x,float y,int localSlot,int wireSeat,const char *name,int style=0,int level=0){
            char clan[24]{};
            // name may live in the engine's rotating va() scratch buffers.
            char player[80]{};
            I_strncpyz(player,name,sizeof player);
            drawRank(x,y,localSlot,wireSeat,style,level);
            BO1_DrawRosterEmblem(localSlot,wireSeat,x+emblemX,y+1.f,emblemSide,clan,sizeof clan);
            if(*clan)snprintf(label,sizeof label,"%s %s",clan,player);
            else I_strncpyz(label,player,sizeof label);
        }
    };
}
// All coordinates are in the game's centred 480-line UI space.
static void lobbyPlayers() {
    using namespace LobbyMetrics;
    const float right=splitRightEdge();
    const float x=listX(right,mpListWidth), top=Roster::top;
    const float white[]={1,1,1,1};
    auto *font=UI_GetFontHandle(&scrPlaceFull,0,nameScale);
    auto *countFont=UI_GetFontHandle(&scrPlaceFull,6,.62f);
    if(!font || !countFont) return;
    const int total=room.count+waitingPlayers();
    auto row=[&](int slot,const char *msg,bool warn) {
        const float y=rowY(top,slot);
        const float centerY=y+rowHeight*.5f;
        box(x,y,mpListWidth,rowHeight,(slot<total && slot%2) ? .24f : .39f);
        drawSeatBadge(slot,x,centerY);
        const bool player=!warn && slot<total;
        Roster::Line line;
        if(player){
            const bool local=slot<room.count;
            line.draw(x+1,y,local?slot:-1,local?-1:slot,msg);
            msg=line.label;
        }
        const float start=x+(player?1.f+Roster::inset:nameInset);
        float scale=nameScale;
        int width=UI_TextWidth(msg,256,font,scale);
        const bool tagged=NexoLan::Ice::sharedHost() && player && (!slot || slot>=room.count);
        const float available=x+mpListWidth-start-(tagged?68.f:6.f);
        if(width>available)scale*=available/width;
        if(tagged){
            const bool es=LocalLanguage::spanish();
            const char *state=slot?(LocalLanguage::caption("IN LOBBY","EN SALA")):(LocalLanguage::caption("HOST","ANFITRION"));
            cellText(x+mpListWidth-63,x+mpListWidth-7,nameY(centerY,nameScale,true),state,.238f,false,!slot,1.f);
        }
        const float alert[]={1.f,.72f,.28f,1.f};
        UI_DrawText(&scrPlaceFull,const_cast<char *>(msg),256,font,start,nameY(centerY,scale,true),
                    2,2,scale,warn?alert:white,player?3:0);
        return start+UI_TextWidth(msg,256,font,scale);
    };
    for(int i=0;i<room.count;++i) {
        const bool warn=!connected(room.ports[i]);
        const float end=row(i,warn?UI_SafeTranslateString("OPENBLOPS_LOCAL_RECONNECT"):room.display(i),warn);
        if(i>0 && !warn && !splitLobby->editing) {
            char icon[12],hint[256];
            label(room.ports[i],3,icon);
            snprintf(hint,sizeof hint,"%s  %s",icon,LocalLanguage::menu("CREATE A CLASS"));
            const float scale=.212f;
            const float w=UI_TextWidth(hint,sizeof hint,font,scale);
            const float start=x+mpListWidth-w-6;
            if(start>end+4)
                UI_DrawText(&scrPlaceFull,hint,sizeof hint,font,start,nameY(rowY(top,i)+rowHeight*.5f,scale,true),
                            2,2,scale,white,0);
        }
    }
    for(int i=room.count;i<total;i++)row(i,NexoLan::Ice::sharedHost()?visitor(i-room.count):
        va("%s   (%s)",visitor(i-room.count),NexoLan::Ice::active()?"P2P":"LAN"),false);
    int next=total;
    for(int port=0;port<4 && next<4;++port) {
        if(room.seat(port)>=0 || !connected(port)) continue;
        char icon[12]{},join[256]{};
        label(port,0,icon);
        snprintf(join,sizeof join,LocalLanguage::menu("Press %s To Play"),icon);
        row(next++,join,false);
    }
    if(next==total && next<4 && !NexoLan::Ice::sharedHost())
        row(next++,UI_SafeTranslateString("OPENBLOPS_LOCAL_CONNECT"),room.needPad);
    char text[128];
    snprintf(text,sizeof text,room.lan?"%d/18 %s":"%d/4 %s",total,UI_SafeTranslateString("OPENBLOPS_LOCAL_PLAYERS"));
    const float tint[]={.92f,.96f,1,.36f};
    const float width=float(UI_TextWidth(text,128,countFont,.62f));
    UI_DrawText(&scrPlaceFull,text,128,countFont,x+mpListWidth-width,163.5f,2,2,.62f,tint,0);

    auto *bar=splitLobby->bar;
    if(bar)UI_DrawHandlePic(&scrPlaceFull,-80,167,right+80,15,2,2,white,bar);
    if(room.lan && !splitLobby->editing){
        lanFooter(-80,right,false);
        char ip[32];NexoLan::address(ip,Dvar_GetInt("net_port"));
        cellText(-75,-25,179,NexoLan::Ice::active()?"P2P":room.listed?LocalLanguage::menu("OPEN"):LocalLanguage::menu("UNLISTED"),.25f,false,true);
        cellText(-20,95,179,NexoLan::Ice::active()?va(LocalLanguage::menu("%d PC"),partyComputers()):*ip?ip:LocalLanguage::menu("No local network"),.25f);
        const bool es=LocalLanguage::spanish();
        cellText(100,right-5,179,NexoLan::Ice::sharedHost()?(total>=2?(LocalLanguage::caption("Ready to start","Lista para iniciar")):
            (LocalLanguage::caption("Waiting for one more player","Falta otro jugador"))):LocalLanguage::menu("Start Match to accept players."),.25f);
    }
    if(room.ports[0]>=0){
        char a[12];
        label(room.ports[0],0,a);
        for(int i=0;i<splitLobby->menu.itemCount;++i){
            auto *it=splitLobby->menu.items[i];
            const auto &bounds=it->window.rectClient;
            if(it->type==3 && bounds.x==mpActionX && Window_HasFocus(0,&it->window)){
                write(bounds.x+promptInset,bounds.y+promptBaseline,a,promptScale);
                break;
            }
        }
    }
}
#endif
#include "bo1_lan_party.inl"
#include "bo1_return.inl"
#include "bo1_online.inl"
#include "bo1_player_page.inl"
#ifdef KISAK_MP
bool wantsBackdrop(){
    return Online::active() || Party::modalPage();
}
#endif
bool mouse(int x,int y) {
    if(Party::move(x,y) || Online::mouseMove(x,y) || PlayerPage::mouse(x,y))return true;
    if(guideOpen || MonitorMenu::state[0].open)return true;
#ifdef KISAK_MP
    if(classSeat>0)return true;
#endif
#ifdef KISAK_SP
    if(visible() && !room.picker) {
        int i=pointer(x,y);
        Party::hover(i);
        if(i>=0 && i<(solo?3:2))room.focus=i;
        return true;
    }
#endif
    return false;
}
bool key(int k,int down) {
    if(Party::key(k,down) || Online::key(k,down) || PlayerPage::key(k,down))return true;
    if(room.lan && visible() && !room.picker
#ifndef KISAK_SP
        && !splitLobby->editing
#endif
    ){
        const bool privacy=k==K_TAB || k==K_BUTTON_X;
        bool info=(NexoLan::zombies || NexoLan::Ice::sharedHost()) && (k==K_F1 || k==K_BUTTON_Y);
        if(privacy || info || (k==K_MOUSE1 && down && Party::footerClick(info))){
            if(down==1){
                if(info && NexoLan::Ice::sharedHost())Party::links();
                else Party::settings(info);
            }
            return true;
        }
    }
    if(!guideOpen && MonitorMenu::hostKey(k,down))return true;
    const ScreenPlacement before=scrPlaceFull;
    if(paused(0))scrPlaceFull=scrPlaceView[0];
    const bool handled=guideKey(k,down);
    scrPlaceFull=before;
    if(handled)return true;
#ifndef KISAK_SP
    if(down==1 && visible() && !splitLobby->editing && !room.picker){
        if(k==K_F2 || k==K_BUTTON_RSTICK)return openPlayercard(0);
        if(k==K_MOUSE1){
            // Mouse controls the primary seat only. Additional seats keep
            // exclusive use of their own controller, just like class edits.
            int px=0,py=0;
            const float scale=float(ScrPlace_HiResGetScale());
            if(!::BO1_PointerAtClick(px,py)){
                const auto &cursor=UI_GetInfo(0)->uiDC.cursor;
                px=int(cursor.x*scrPlaceFull.scaleVirtualToFull[0]*scale);
                py=int(cursor.y*scrPlaceFull.scaleVirtualToFull[1]*scale);
            }
            const float x=float(ScrPlace_ApplyXinverse(&scrPlaceFull,px/scale,2));
            const float y=float(ScrPlace_ApplyYinverse(&scrPlaceFull,py/scale,2));
            const float left=LobbyMetrics::listX(splitRightEdge(),LobbyMetrics::mpListWidth);
            if(x>=left && x<left+LobbyMetrics::mpListWidth &&
               y>=Roster::top && y<Roster::top+LobbyMetrics::rowHeight)return openPlayercard(0);
        }
    }
    if(down==1 && visible() && splitLobby->editing &&
       (k==K_BUTTON_B || k==K_ESCAPE || k==K_MOUSE2))return splitPage(&UI_GetInfo(0)->uiDC,false);
#endif
    if(visible() && !room.picker && (k==K_BUTTON_X || k==K_TAB)) {
        if(!room.lan && down==1) records::rotate(0,room.count);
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
        if(i==4) back=true;
        else room.focus=i;
    }
    if(back && options){Party::sound(Party::Cue::Back);options=false;room.focus=2;return true;}
    if(back) {
        NexoLan::Lobby::leave();if(!NexoLan::gameTransportOwned())NexoLan::Ice::reset();hostSecret.clear();room.active=false;zombieSelection=false;
        if(k==K_MOUSE1){
            UI_KeyEvent(0,K_ESCAPE,1);UI_KeyEvent(0,K_ESCAPE,0);
            return true;
        }
        return false;
    }
    if(k==K_UPARROW || k==K_DOWNARROW || k==K_DPAD_UP || k==K_DPAD_DOWN ||
       k==K_APAD_UP || k==K_APAD_DOWN ||
       k==K_MWHEELUP || k==K_MWHEELDOWN) {
        const int n=solo?3:2;
        const bool up=k==K_UPARROW || k==K_DPAD_UP || k==K_APAD_UP || k==K_MWHEELUP;
        Party::navigate(room.focus,(room.focus+(up?n-1:1))%n);
    }
    if(solo && options) {
        const bool left=k==K_LEFTARROW || k==K_DPAD_LEFT || k==K_APAD_LEFT || (k==K_MOUSE1 && mouseMinus);
        if(left || k==K_RIGHTARROW || k==K_DPAD_RIGHT || k==K_APAD_RIGHT ||
            k==K_ENTER || k==K_BUTTON_A || k==K_MOUSE1){
            if(room.focus==0)aiEnabled=!aiEnabled;
            else if(!aiEnabled)return true;
            else if(room.focus==1)allies=1+(allies+(left?1:0))%3;
            else training=(training+(left?3:1))%4;
            Party::sound(Party::Cue::Move);
        }
        return true;
    }
    if(k==K_ENTER || k==K_BUTTON_A || k==K_MOUSE1) {
        Party::sound(Party::Cue::Click);
        if(solo && room.focus==2){
            if(soloSupported()){options=true;room.focus=0;}
            return true;
        }
        if(room.focus) {
            mapRejected=false;
            room.picker=true;
            for(auto &last:room.last) last=7;
        }
        else if(!Content_CanStartMap(room.map))return true;
        else if(solo && CL_SplitScreenCanStartMap(room.map)){
            auto &dc=UI_GetInfo(0)->uiDC;
            auto *picker=Menu_GetFocused(&dc);
            if(!picker || !picker->itemCount)return true;
            const int number=soloSupported() && aiEnabled?allies:0;
            room.active=false;zombieSelection=false;
            Survivors::reset();
            if(!number){
                Dvar_SetStringByName("ui_load_level",room.map);
                Dvar_SetBoolByName("systemlink",false);
                Dvar_SetBoolByName("onlinegame",false);
                Item_RunScript(0,&dc,picker->items[0],"exec \"set arcademode_lives 2; set arcademode_combined_score 0\" ; close self ; open dummy_menu ; uiscript sendMenuNotify \"startlevel 0\" ;");
                return true;
            }
            char map[64];strcpy_s(map,room.map);
            Menus_CloseAll(0,&dc);
            CL_SplitScreenResetSession();
            Dvar_SetBoolByName("bo1_directory_publish",false);
            Dvar_SetBoolByName("onlinegame",false);
            Dvar_SetBoolByName("systemlink",true);
            Dvar_SetBoolByName("xblive_privatematch",false);
            Dvar_SetBoolByName("xblive_rankedmatch",false);
            Dvar_SetBoolByName("zombiemode",true);
            Dvar_SetBoolByName("ui_zombiemode",true);
            Dvar_SetIntByName("party_maxlocalplayers",1);
            Dvar_SetIntByName("sv_maxclients",number+1);
            Dvar_SetStringByName("scr_bot_difficulty",const_cast<char *>(Survivors::difficulty(training)));
            Survivors::skill=training;
            strcpy_s(Survivors::levelName,map);
            Survivors::count=number;
            Cbuf_AddText(0,va("remapcontrollertoprimaryandactivate\nsetclientbeingusedandprimaryandactive\nmap %s\n",map));
        }
        else if(room.lan && std::strncmp(room.map,"zombie_",7))return true;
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
#ifdef KISAK_SP
    // A selected DLC can be removed while the host is still in the lobby.
    // Drop its preview and stop advertising it. Require a fresh selection.
    if(*room.map && !Content_MapPresent(room.map)){
        room.map[0]=0;
        room.previewImage=nullptr;
        room.checked=true;
        room.focus=1;
    }
#endif
    updateSharedRoster();
    if(Party::initialLink && NexoLan::Ice::sharedHost() && Party::page==Party::Page::Closed)Party::links();
    if(Party::showing() || PlayerPage::asking())return true;
    if(!preview() && !IN_IsForegroundWindow()) {
        for(auto &last:room.last) last=7;
    } else if(!preview())
        for(int p=0;p<4;++p) {
            bool ok=connected(p);
            unsigned held=ok ? (GPad_GetButton(p,GPAD_A)>.15 ? 1u:0u) |
                               (GPad_GetButton(p,GPAD_B)>.15 ? 2u:0u) |
                               (GPad_GetButton(p,GPAD_X)>.15 ? 4u:0u) : 0;
#ifdef KISAK_SP
            if(solo)continue;
#endif
            room.sample(p,ok,held);
        }
    if(Party::guests())return true;
#ifdef KISAK_SP
    zombies();
    if(solo)soloInfo();else roster();
    return true;
#else
    return false;
#endif
}
void afterPaint() {
    Party::restoreChild();
    NexoKeyboard::visible.store(Party::editing(),std::memory_order_relaxed);
    if(Party::showing()){Party::draw();return;}
    if(Online::active()){Online::draw();return;}
    if(!CL_SplitGuestDrawingMenu() && PlayerPage::active()){
        const auto before=scrPlaceFull;
        if(paused(0))scrPlaceFull=scrPlaceView[0];
        PlayerPage::draw();scrPlaceFull=before;
        return;
    }
    if(PlayerPage::asking()){PlayerPage::picker();return;}
    if(!CL_SplitGuestDrawingMenu()){
        const ScreenPlacement before=scrPlaceFull;
        if(paused(0))scrPlaceFull=scrPlaceView[0];
        if(!MonitorMenu::state[0].open){
            showingDiagram=guideOpen;
            drawGuide();
            showingDiagram=false;
        }
        if(!guideOpen)MonitorMenu::draw(0);
        scrPlaceFull=before;
    }
    if(host()>=0 && !room.active && !CL_SplitGuestDrawingMenu()) {
        auto *m=Menu_GetFocused(&UI_GetInfo(0)->uiDC);
        if(m && (Named(m->window.name,"main_text") || Named(m->window.name,"main_online"))){
            char a[12],b[12],msg[384];label(host(),0,a);label(host(),1,b);
            snprintf(msg,sizeof msg,"%s  %s       %s  %s",a,LocalLanguage::menu("Select"),b,LocalLanguage::menu("Back"));
            cellText(-279,265,210,msg,.34f);
        }
    }
#ifdef KISAK_SP
    if(visible() && room.picker) {
        // levels_zombie already renders a localized, clickable Back button.
        if(mapRejected && GetTickCount()-mapRejectedAt<2500u){
            cellText(-278,-26,208,LocalLanguage::menu("Map unavailable."),.29f,false,true);
        }else if(room.ports[0]>=0){
            char a[12],s[128];
            label(room.ports[0],0,a);
            snprintf(s,sizeof s,"%s %s",a,LocalLanguage::menu("Select"));
            cellText(-278,-26,208,s,.30f);
        }
    }
#else
    if(auto *notice=BO1_CardNotice())write(-115,-211,notice,.26f,false,true);
    if(visible()) { closeClasses(); paint(); if(Party::showing())Party::draw();else lobbyPlayers(); }
    else if(room.active && classSeat>=0) {
        char name[64];
        snprintf(name,sizeof name,"P%d   %s",classSeat+1,room.display(classSeat));
        write(-279,-211,name,.26f);
    }
    if(CL_SplitGuestDrawingMenu()) {
        int p=N4_Port(N4_Slot());
        char a[12],b[12],s[384];
        label(p,0,a); label(p,1,b);
        snprintf(s,sizeof s,"P%d     %s %s     %s %s",N4_Slot()+1,a,LocalLanguage::menu("Select"),b,LocalLanguage::menu("Back"));
        box(-100,187,200,28,.72f);
        cellText(-89,89,207,s,.34f,false,false,.5f);
    }
#endif
}
}

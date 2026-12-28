// Run twice, with and without /DKISAK_MP, on the actual NEXO panel observer.
#ifdef NDEBUG
#error Tests require assertions
#endif
#include <cassert>
#include <cstring>
#include <cstdio>
#include "../../engine/overlay/src/ui/bo1_menu_cues.h"

namespace {
using NexoMenuCues::Cue;
static bool standby,bank=true;
static unsigned requests;
static int listener=-1;
static Cue played;
bool BO1_Local(){return true;}
bool BO1_Standby(){return standby;}
bool N4_BackgroundTest(){return false;}
const char *va(const char *s,...){return s;}
void BO1_Trace(const char *){}
const char *SND_FindAlias(const char *name){return bank?name:nullptr;}
void UI_PlaySound(char slot,char *name){
    ++requests;
    listener=slot;
    if(!strcmp(name,"uin_navigation_menu_lg_open"))played=Cue::Open;
    else if(!strcmp(name,"uin_navigation_menu_lg_close"))played=Cue::Close;
    else assert(false);
    NexoMenuCues::seats[unsigned(slot)].native=true;
}
namespace MonitorMenu {struct Picker{bool open,audio;}state[4];}
namespace Party {
enum class Page { Closed, Local, Home, Find, Direct, Name, Settings, Inspect, Ready, HostKey, GuestKey, InputName, InputKey, Link };
Page page;
bool editing(){return page==Page::Name || page==Page::InputKey || page==Page::Direct;}
namespace Osk {enum class List { None, Options, Language }; struct Editor {List list;}edit;}
#ifdef KISAK_MP
int child=-1;
bool returnToGuest;
#endif
}
namespace Online {
bool tab,entry;
namespace Pair{bool open;}
bool active(){return tab || entry;}
}
namespace PlayerPage { bool opened,prompt; bool active(){return opened;} bool asking(){return prompt;} }
bool guideOpen;
bool paused(int k){return k==2;}
struct Room{bool active;}room;
#ifdef KISAK_MP
struct Lobby{bool editing;}lobby,*splitLobby=&lobby;
#else
bool solo,options;
#endif
#include "../../engine/overlay/src/ui/bo1_menu_cues.inl"

void expect(Cue cue,int seat=0){
    played=Cue::None;
    unsigned prior=requests;
    updateMenuSounds(true);
    assert(played==cue);
    if(cue!=Cue::None)assert(listener==seat);
    for(int i=0;i<100;++i)updateMenuSounds(true);
    assert(requests==prior+unsigned(cue!=Cue::None));
}
}
int main(){
    using Party::Page;
    using namespace Party;
    expect(Cue::None);
    page=Page::Local;expect(Cue::Open);
    page=Page::Home;expect(Cue::Open);
    page=Page::Find;expect(Cue::Open);
    page=Page::Direct;expect(Cue::Open);
    Osk::edit.list=Osk::List::Options;expect(Cue::Open);
    Osk::edit.list=Osk::List::Language;expect(Cue::None);
    Osk::edit.list=Osk::List::None;expect(Cue::Close);
    page=Page::Find;expect(Cue::Close);
    page=Page::Closed;expect(Cue::Close);
    Online::entry=true;expect(Cue::Open);
    Online::entry=false;Online::tab=true;expect(Cue::Open);
    Online::tab=false;expect(Cue::Close);
    Online::tab=Online::Pair::open=true;expect(Cue::Open);
    page=Page::InputKey;expect(Cue::Open);
    page=Page::Closed;expect(Cue::Close);
    Online::tab=Online::Pair::open=false;expect(Cue::Close);
    room.active=true;
#ifdef KISAK_MP
    splitLobby->editing=true;
#else
    solo=options=true;
#endif
    expect(Cue::Open);
    NexoMenuCues::seats[0].native=true;
    room.active=false;
    expect(Cue::None);
    page=Page::Link;expect(Cue::Open);
    page=Page::Closed;expect(Cue::Close);
    page=Page::Settings;expect(Cue::Open);
    page=Page::Closed;expect(Cue::Close);
    PlayerPage::opened=true;expect(Cue::Open);
    PlayerPage::opened=false;expect(Cue::Close);
    PlayerPage::prompt=true;expect(Cue::Open);
    PlayerPage::prompt=false;expect(Cue::Close);
    guideOpen=true;expect(Cue::Open);
    guideOpen=false;expect(Cue::Close);
    MonitorMenu::state[2]={true,true};expect(Cue::Open,2);
    MonitorMenu::state[2]={true,false};expect(Cue::Open,2);
    MonitorMenu::state[2]={};expect(Cue::Close,2);
    bank=false;page=Page::Find;expect(Cue::None);
    bank=true;expect(Cue::None);
    standby=true;page=Page::Closed;expect(Cue::None);
    standby=false;expect(Cue::None);
    std::printf("PASS %u menu cues, no duplicate across 100 updates per case\n",requests);
}

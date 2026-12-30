// Isolated Win32 test. USER32 is absent; GlobalAlloc is local process memory.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOUSER
#define NOCLIPBOARD
#include <windows.h>
#include <wincrypt.h>
#pragma comment(lib,"Crypt32.lib")
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include "protocol.h"
#include "keycodes.h"
static_assert(sizeof(void*)==4);
namespace Memory {
    static HGLOBAL data=nullptr;
    static int attempts=0,opens=0,closes=0,reads=0,empties=0,writes=0;
    static bool opened=false,busy=false;
    static void clear(){
        if(data){assert(!GlobalFree(data));data=nullptr;}
    }
    static void seed(const std::wstring &s){
        assert(!opened);
        clear();
        const size_t n=(s.size()+1)*sizeof(wchar_t);
        data=GlobalAlloc(GMEM_MOVEABLE,n);
        assert(data);
        void *target=GlobalLock(data);
        assert(target);
        std::memcpy(target,s.c_str(),n);
        GlobalUnlock(data);
    }
    static std::wstring read(){
        assert(!opened && data);
        auto *src=static_cast<const wchar_t*>(GlobalLock(data));
        assert(src);
        std::wstring s(src);
        GlobalUnlock(data);
        return s;
    }
    constexpr UINT unicode=13;
    HWND active(){return reinterpret_cast<HWND>(1);}
    bool open(HWND){assert(!opened);++attempts;if(busy)return false;++opens;opened=true;return true;}
    bool close(){assert(opened);++closes;opened=false;return true;}
    bool empty(){assert(opened);++empties;clear();return true;}
    HANDLE get(UINT type){assert(type==unicode && opened);++reads;return data;}
    HANDLE set(UINT type,HANDLE block){assert(type==unicode && opened && block && !data);++writes;return data=static_cast<HGLOBAL>(block);}
}
#ifndef CF_UNICODETEXT
#define CF_UNICODETEXT Memory::unicode
#endif
#define GetActiveWindow Memory::active
#define OpenClipboard Memory::open
#define CloseClipboard Memory::close
#define EmptyClipboard Memory::empty
#define SetClipboardData Memory::set
#define GetClipboardData Memory::get
namespace NexoOnline {
#include "copy.inl"
}
#include "secret.inl"
struct menuDef_t {};
struct Client {int mouseDx[2]{},mouseDy[2]{};};
struct UI {struct DC {int isCursorVisible=0;} uiDC;};
static Client *CL_GetLocalClientGlobals(int){static Client client;return &client;}
static UI *UI_GetInfo(int){static UI ui;return &ui;}
static menuDef_t *Menu_GetFocused(UI::DC*){static menuDef_t menu;return &menu;}
static bool shiftHeld=false;
static int Key_IsDown(int,int k){assert(k==K_SHIFT);return shiftHeld;}
static bool IsGamepadKey(int k){return k==K_BUTTON_START || k==K_BUTTON_A || k==K_BUTTON_BACK;}
static const char *Dvar_GetString(const char*){return "";}
static const char *I_stristr(const char *v,const char *pattern){return std::strstr(v,pattern);}
static bool useSpanish=false;
namespace LocalLanguage {
    enum Kind { Game };
    static int game=0;
    static int current(Kind k){assert(k==Game);return game;}
    static const char *label(int index){assert(index>=0 && index<20);return "Label";}
    static const char *caption(const char *en,const char *es){return useSpanish?es:en;}
    static const char *menu(const char *en){return en;}
}
namespace NexoLan::Ice {
    static bool bridgeOnly(){return false;}
    static bool sharedGuest(){return false;}
}
namespace Party {
static bool advancedLinks=false;
static int focus=0;
static void linkAction(int){assert(false);}
#include "state.inl"
static bool spanish(){return useSpanish;}
static void sound(Cue){}
static void error(const char *s){strcpy_s(message,s);}
static void navigate(int &,int);
#include "keyboard.inl"
namespace Osk {static int fieldHit(float){assert(false);return 0;}}
static bool showing(){return page!=Page::Closed;}
static void back(){finishInput(false);}
#include "dispatch.inl"
}
namespace Access {
    static bool entry=true;
    static std::string handle,status;
    static int index=0,hover=0;
    const char *tr(const char *en,const char *span){return useSpanish?span:en;}
#include "access.inl"
}
static void keyDown(int k,bool shift=false,int repeat=1){
    shiftHeld=shift;
    assert(Party::key(k,repeat));
    shiftHeld=false;
    assert(!Memory::opened && Memory::opens==Memory::closes);
}
static void ctrl(int c){keyDown(0x400|c);}
static void requireText(const char *expected,size_t cursor,size_t anchor){
    using namespace Party;
    assert(std::strcmp(Osk::value(),expected)==0);
    assert(Osk::edit.cursor==cursor && Osk::edit.anchor==anchor);
}
static void option(int i){
    using namespace Party;
    keyDown(K_BUTTON_START);
    assert(Osk::edit.list==Osk::List::Options && Osk::edit.choice==0 && i<Osk::count());
    for(int j=0;j<i;++j)keyDown(K_DPAD_DOWN);
    assert(Osk::edit.choice==i);
    keyDown(K_BUTTON_A);
    assert(Osk::edit.list==Osk::List::None);
}
static void profiles(){
    using namespace Party;
    Access::handle="Blue-Team";
    Access::edit();
    assert(page==Page::InputName);
    requireText("Blue-Team",9,0);
    ctrl(3);
    assert(Memory::read()==L"Blue-Team");
    keyDown(K_HOME);ctrl(3);
    assert(Memory::read()==L"Blue-Team");
    for(int n=0;n<4;++n)keyDown(K_RIGHTARROW,true);
    requireText("Blue-Team",4,0);
    ctrl(3);assert(Memory::read()==L"Blue");
    keyDown(K_END);
    for(int n=0;n<4;++n)keyDown(K_LEFTARROW,true);
    requireText("Blue-Team",5,9);
    option(4);assert(Memory::read()==L"Team");
    Memory::seed(L"Pack_2");ctrl(22);
    requireText("Blue-Pack_2",11,11);
    keyDown(K_HOME);keyDown(K_RIGHTARROW,true);ctrl(22);
    requireText("Pack_2lue-Pack_2",6,6);
    ctrl(1);requireText("Pack_2lue-Pack_2",16,0);
    Memory::seed(L"Public Profile");option(1);
    requireText("Public Profile",14,14);
    option(0);option(4);assert(Memory::read()==L"Public Profile");
    keyDown(K_ENTER);
    assert(page==Page::Closed && Access::handle=="Public Profile" && Access::index==0 && Access::hover==-1 && Access::status.empty() && !draft[0]);
    puts("PASS public profile start / confirm, Ctrl+A/C/V, whole field, both Shift directions, selection replacement, controller copy and paste");
    Access::edit();ctrl(1);
    Memory::seed(L"12345678901234567890");ctrl(22);ctrl(3);
    requireText("12345678901234567890",20,20);
    assert(Memory::read()==L"12345678901234567890");
    keyDown(K_LEFTARROW,true);Memory::seed(L"XX");ctrl(22);
    requireText("12345678901234567890",19,20);
    Memory::seed(L"x");ctrl(22);
    requireText("1234567890123456789x",20,20);
    ctrl(1);
    for(auto *s:{L"123456789012345678901",L"Non\u00c9",L" Bad",L"Bad  space",L"Hello\n",L"",L"\xd800"}){
        Memory::seed(s);ctrl(22);
        requireText("1234567890123456789x",20,0);
        assert(message[0]);
    }
    Memory::seed(L"busy");Memory::busy=true;ctrl(3);
    assert(message[0] && Memory::read()==L"busy");
    ctrl(22);assert(message[0]);Memory::busy=false;
    requireText("1234567890123456789x",20,0);
    Memory::seed(L"bad.dot");ctrl(22);requireText("1234567890123456789x",20,0);
    assert(page==Page::InputName && message[0] && Access::handle=="Public Profile");
    ctrl(1);keyDown(K_BACKSPACE);
    const int before=Memory::attempts;ctrl(3);
    assert(before==Memory::attempts && Memory::read()==L"bad.dot");
    keyDown(K_ESCAPE);assert(page==Page::Closed && Access::handle=="Public Profile");
    puts("PASS 20-character cap, invalid/partial/busy paste rollback, invalid profile confirmation, empty copy and cancel");
}
static void cancelled(const char *s){assert(!s);}
static void secret(Party::Page target){
    using namespace Party;
    assert(page==Page::Closed);
    if(target==Page::InputKey)assert(openInput(true,cancelled));
    else{page=target;Osk::reset();}
    Memory::seed(L"a\u00f1\U0001f430");ctrl(22);
    const char *sample=u8"a\u00f1\U0001f430";
    requireText(sample,7,7);
    Memory::seed(L"previous public value");
    const int before=Memory::attempts;
    for(int reveal=0;reveal<2;++reveal){
        if(reveal)keyDown(K_F2);
        assert(Osk::edit.visible==bool(reveal));
        keyDown(K_END);ctrl(3);requireText(sample,7,7);
        keyDown(K_LEFTARROW,true);ctrl(3);requireText(sample,3,7);
        ctrl(1);ctrl(3);requireText(sample,7,0);
        keyDown(K_F1);
        assert(Osk::edit.list==Osk::List::Options);
        for(int i=0;i<Osk::count();++i)assert(std::strcmp(Osk::option(i),useSpanish?"Copiar":"Copy")!=0);
        assert(Osk::count()==5);
        keyDown(K_UPARROW);keyDown(K_ENTER);
        assert(Osk::edit.list==Osk::List::None);
        assert(before==Memory::attempts && Memory::read()==L"previous public value");
    }
    finishInput(false);
    assert(!typing.bytes && !typing.used && page==Page::Closed);
}
static void clickButton(int i){
    using namespace Party;
    using namespace Party::Osk;
    const float x=leftKey+pitch*(i%10+span(i)*.5f),y=keyY+step*(i/10+.5f);
    const int k=hit(x,y);assert(k==i);
    point(k);Osk::key(K_MOUSE1,1,k,x);
}
static void clickLanguage(int i){
    using namespace Party::Osk;
    clickButton(LanguageKey);
    const float y=keyY+layoutPitch*(i%rowsPerColumn+.5f);
    const int k=hit(i>=rowsPerColumn?80.f:-80.f,y);assert(k==ListFirst+i);
    assert(*Party::Osk::option(i));
    point(k);key(K_MOUSE1,1,k,0);
    assert(int(language)==i && edit.list==List::None && edit.layer==Layer::Letters);
}
static void layoutCheck(){
    using namespace Party::Osk;
    assert(available(edit.cell));assert(span(Control)==2);
    for(int i=0;i<60;++i)if(available(i)){
        for(int dx=0;dx<span(i);++dx)
            assert(hit(leftKey+pitch*(i%10+dx+.5f),keyY+step*(i/10+.5f))==i);
        const Editor old=edit;
        for(int k:{K_DPAD_RIGHT,K_DPAD_LEFT,K_DPAD_UP,K_DPAD_DOWN}){
            select(i);keyDown(k);assert(available(edit.cell));if(edit.cell==i){fprintf(stderr,"stalled page=%d layer=%d key=%d direction=%d\n",int(Party::page),int(edit.layer),i,k);assert(false); }
        }
        edit=old;
    }
}
static void layouts(){
    using namespace Party;
    using namespace Party::Osk;
    assert(openInput(true,cancelled,u8"a\u00f1\U0001f430"));
    keyDown(K_LEFTARROW,true);
    for(int lang=0;lang<4;++lang){
        clickLanguage(lang);
        assert(character(10)==(lang==2?L'A':L'Q'));
        layoutCheck();clickButton(Symbols);layoutCheck();
        assert(edit.layer==Layer::Symbols && character(10)==L'!');
        clickButton(Symbols);assert(edit.layer==Layer::Letters);
        clickButton(Accents);layoutCheck();assert(character(10)==0xc1);
        clickButton(Accents);assert(edit.layer==Layer::Letters);
        clickButton(Symbols);clickButton(Accents);assert(edit.layer==Layer::Accents);
        clickButton(Symbols);clickLanguage(lang);
        requireText(u8"a\u00f1\U0001f430",3,7);
        keyDown(K_BUTTON_LSTICK);assert(edit.layer==Layer::Accents);
        keyDown(K_BUTTON_LSTICK);assert(edit.layer==Layer::Letters);
        keyDown(K_F4);keyDown(K_BUTTON_LTRIG);assert(edit.layer==Layer::Letters);
        clickButton(Symbols);keyDown(K_BUTTON_A);assert(edit.layer==Layer::Letters);
        keyDown(K_BUTTON_LTRIG);assert(edit.shift==Shift::Locked);
        keyDown(K_BUTTON_LTRIG);assert(edit.shift==Shift::Lower);
        clickButton(Accents);assert(character(10)==0xe1);
        clickButton(ShiftKey);assert(character(10)==0xc1 && edit.shift==Shift::Once);
        keyDown(K_F3);assert(edit.layer==Layer::Letters);
        requireText(u8"a\u00f1\U0001f430",3,7);
    }
    clickLanguage(0);clickButton(Symbols);clickButton(10);
    requireText(u8"a\u00f1!",4,4);assert(edit.shift==Shift::Once);
    clickButton(Accents);clickButton(29);assert(edit.shift==Shift::Once);
    clickButton(10);assert(edit.shift==Shift::Lower);
    clickButton(10);requireText(u8"a\u00f1!\u00df\u00c1\u00e1",10,10);
    clickButton(Accents);clickButton(10);
    requireText(u8"a\u00f1!\u00df\u00c1\u00e1q",11,11);
    finishInput(false);
    for(Page mode:{Page::Name,Page::InputName}){
        page=mode;strcpy_s(draft,"Blue");reset();keyDown(K_LEFTARROW,true);
        for(int lang=0;lang<4;++lang){
            clickLanguage(lang);layoutCheck();
            keyDown(K_F3);assert(edit.layer==Layer::Letters && !available(Accents));
            keyDown(K_BUTTON_LSTICK);assert(edit.layer==Layer::Symbols);
            layoutCheck();keyDown(K_BUTTON_LSTICK);assert(edit.layer==Layer::Letters);
            clickButton(Symbols);layoutCheck();clickButton(Symbols);
            requireText("Blue",3,4);
        }
        clickLanguage(0);select(32);keyDown(K_F4);assert(edit.cell==Symbols);
        keyDown(K_BUTTON_A);assert(edit.layer==Layer::Letters);
        keyDown(K_BUTTON_A);assert(edit.layer==Layer::Symbols);
        clickButton(10);clickButton(page==Page::InputName?15:13);
        requireText("Blu-_",5,5);
        if(mode==Page::Name){clickButton(16);requireText("Blu-_.",6,6);}
        else {ctrl('.');requireText("Blu-_",5,5);}
        finishInput(false);
    }
    page=Page::Direct;reset();keyDown(K_F3);keyDown(K_F4);assert(edit.layer==Layer::Letters);
    assert(!available(Accents) && !available(Symbols));layoutCheck();finishInput(false);
    assert(openInput(true,cancelled));
    for(int i=0;i<languageCount;++i){
        clickLanguage(i);layoutCheck();
        assert(defaultLayout(Party::Osk::layouts[i].locale)==Language(i));
        assert(character(10));
        clickButton(Accents);layoutCheck();
        if(bookOpen()){
            const auto *text=book(language);int n=0;
            for(int pageIndex=0;pageIndex<pageCount(language);++pageIndex){
                assert(edit.bookPage==pageIndex);
                for(int index=10;index<38;++index){
                    const wchar_t ch=character(index);
                    if(*text){assert(ch==*text++);++n;}
                    else assert(!ch);
                }
                clickButton(39);
            }
            assert(!*text && n>100 && !edit.bookPage);
            clickButton(38);assert(edit.bookPage==pageCount(language)-1);
        }
        clickButton(Symbols);layoutCheck();
    }
    physical(0x200000+0x044f);physical(0x200000+0x5b57);
    physical(0x200000+0xd83d);physical(0x200000+0xdc30);
    requireText(u8"\u044f\u5b57\U0001f430",9,9);
    physical(0x200000+0xdc30);requireText(u8"\u044f\u5b57\U0001f430",9,9);
    finishInput(false);
    LocalLanguage::game=19;assert(openInput(true,cancelled));finishInput(false);
    for(const auto &layout:Party::Osk::layouts){
        LocalLanguage::game=layout.locale;
        assert(openInput(true,cancelled));
        assert(language==defaultLayout(layout.locale));
        finishInput(false);
    }
    LocalLanguage::game=0;
    puts("PASS 14 layouts, UTF-16, CJK pages, letters/shift/lock/symbols/accents, mouse and pad, selection preserved, available keys on each page");
}
static void stagedPassword(){
    StagedRoomSecret draft;
    LanSecret editor;
    for(size_t n:{size_t(1),size_t(15),size_t(16),size_t(17),LanSecret::capacity}){
        const std::string password(n,'Z');
        assert(editor.append(password.data(),password.size()));
        assert(draft.save(editor) && !editor.used && !editor.bytes);
        assert(draft.used==n && draft.sealed && draft.padded(n)>=n);
        if(n>=16)assert(std::memcmp(draft.sealed.get(),password.data(),n)!=0);
        for(int pass=0;pass<2;++pass){
            assert(draft.read(editor) && editor.used==n && password==editor.get());
            editor.clear();
        }
    }
    assert(draft.save(editor) && !draft.used && !draft.sealed);
    assert(draft.read(editor) && !editor.used);
    puts("PASS encrypted pre-lobby password, boundaries, re-edit and removal");
}
int main(){
    stagedPassword();
    _set_error_mode(_OUT_TO_STDERR);
    for(bool spanishMode:{false,true}){
        useSpanish=spanishMode;
        puts(useSpanish?"ES":"EN");
        profiles();layouts();
        secret(Party::Page::InputKey);
        secret(Party::Page::HostKey);
        secret(Party::Page::GuestKey);
        puts("PASS input/host/guest secret, masked/revealed, none/partial/full selection, Unicode paste, no copy option, zero clipboard opens for copy");
    }
    assert(Memory::opens==Memory::closes && Memory::writes>0 && Memory::reads>0);
    printf("PASS in-memory only: opens=%d closes=%d reads=%d writes=%d\n",Memory::opens,Memory::closes,Memory::reads,Memory::writes);
    Memory::clear();
}

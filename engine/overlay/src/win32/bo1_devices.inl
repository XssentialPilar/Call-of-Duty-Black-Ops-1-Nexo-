// BO1 Local x86. Adapted from MW3 Native Split Screen/pads/bridge.cpp.
// A single SDL gamepad bank owns XInput, HIDAPI and generic mappings.
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_hints.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cwchar>
#include <ui/bo1_buttons.h>
namespace bo1pad {
namespace bank {
#define PAD_API(X) X(GetJoysticks) X(IsGamepad) X(GetJoystickTypeForID) X(OpenJoystick) X(CloseJoystick) \
 X(GetNumJoystickAxes) X(GetNumJoystickButtons) X(GetNumJoystickHats) X(SetGamepadMapping) \
 X(SetHint) X(InitSubSystem) X(QuitSubSystem) X(AddGamepadMappingsFromFile) \
 X(SetJoystickEventsEnabled) X(SetGamepadEventsEnabled) X(UpdateGamepads) X(GetGamepads) X(free) \
 X(OpenGamepad) X(CloseGamepad) X(GamepadConnected) X(GetGamepadSerial) X(GetGamepadPath) \
 X(GetGamepadVendor) X(GetGamepadProduct) X(GetGamepadName) X(GetGamepadType) X(GetGamepadButton) X(GetGamepadAxis) X(RumbleGamepad) X(SetGamepadLED) X(GetGamepadProperties) X(GetBooleanProperty)
#define PAD_MEMBER(n) decltype(&SDL_##n) n{};
struct Api { PAD_API(PAD_MEMBER) } api;
#undef PAD_MEMBER
struct Device {
    SDL_Gamepad *handle;
    SDL_JoystickID id;
    unsigned identity;
    Family family;
    DWORD stop;
    bool intent;
    bool active;
    WORD held;
    bool rgb;
    unsigned colour;
    DWORD nextColour;
    bool colourFailed;
    DWORD nextRumble;
    DWORD impactEnd;
};
static Device pad[4]{};
static HMODULE lib;
static bool tried,ready;
static DWORD nextScan;
static Family model(unsigned v,unsigned p,SDL_GamepadType t) {
    if (v==0x054c) switch (p) {
        case 0x0268: return DS3;
        case 0x05c4: case 0x09cc: case 0x0ba0: return DS4;
        case 0x0ce6: case 0x0df2: return DualSense;
    }
    switch ((v<<16)|p) {
        case 0x08100003: case 0x09258888: case 0x66660667: case 0x146b0303:
        case 0x0d9d3013: case 0x66668804: case 0x04d90002: case 0x11ff3341:
        case 0x08100001: case 0x25630575: return DS3; // classic symbols
    }
    return t==SDL_GAMEPAD_TYPE_PS3 ? DS3 : t==SDL_GAMEPAD_TYPE_PS4 ? DS4 :
        t==SDL_GAMEPAD_TYPE_PS5 ? DualSense : Xbox;
}
static bool init() {
    if(tried) return ready;
    tried=true;
    wchar_t path[MAX_PATH]{};
    DWORD len=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(!len || len>=MAX_PATH-48) return false;
    auto *base=wcsrchr(path,L'\\');
    if(!base) return false;
    ++base;
    wcscpy_s(base,48,L"NexoBO1\\BO1-Pads\\SDL3.dll");
    lib=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!lib) return false;
#define PAD_LOAD(n) api.n=reinterpret_cast<decltype(api.n)>(GetProcAddress(lib,"SDL_" #n)); if(!api.n) return false;
    PAD_API(PAD_LOAD)
#undef PAD_LOAD
#undef PAD_API
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS3,"1");
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS3_SIXAXIS_DRIVER,"1");
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS4,"1");
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5,"1");
    api.SetHint(SDL_HINT_JOYSTICK_ENHANCED_REPORTS,"1");
    if(!api.InitSubSystem(SDL_INIT_GAMEPAD)) return false;
    api.SetGamepadEventsEnabled(false);
    api.SetJoystickEventsEnabled(false);
    wcscpy_s(base,48,L"NexoBO1\\BO1-Pads\\gamecontrollerdb.txt");
    char db[4*MAX_PATH]{};
    if(WideCharToMultiByte(CP_UTF8,0,path,-1,db,sizeof db,nullptr,nullptr))
        api.AddGamepadMappingsFromFile(db);
    // An explicit user mapping overrides a generic controller's inferred layout.
    const DWORD app=GetEnvironmentVariableW(L"LOCALAPPDATA",path,MAX_PATH);
    if(app && app<MAX_PATH-46 &&
       !std::getenv("BO1_N4_QA")) {
        wcscat_s(path,L"\\BO1 Local\\gamecontrollerdb.txt");
        if(GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES &&
           WideCharToMultiByte(CP_UTF8,0,path,-1,db,sizeof db,nullptr,nullptr))
            api.AddGamepadMappingsFromFile(db);
    }
    return ready=true;
}
static void attach(SDL_JoystickID id) {
    for(auto &d:pad) if(d.handle && d.id==id) return;
    auto *h=api.OpenGamepad(id);
    if(!h) return;
    auto v=api.GetGamepadVendor(h),p=api.GetGamepadProduct(h);
    unsigned identity=(unsigned(v)<<16)|p;
    const char *s=api.GetGamepadSerial(h);
    if(!s || !*s) s=api.GetGamepadPath(h);
    if(s && *s) for(;*s;++s) identity=(identity^static_cast<unsigned char>(*s))*16777619u;
    else identity^=id; // without a stable identity require a return to the room
    if(!identity) identity=1;
    int idx=-1;
    for(int i=0;i<4;i++) if(!pad[i].handle) {
        if(pad[i].identity==identity) { idx=i; break; }
        if(locked(i)) continue;
        if(idx<0 || (!pad[i].identity && pad[idx].identity)) idx=i;
    }
    if(idx<0) {api.CloseGamepad(h);return;}
    auto &dev=pad[idx];
    dev={h,id,identity,model(v,p,api.GetGamepadType(h)),0,false,true};
    dev.rgb=(dev.family==DS4 || dev.family==DualSense) && api.GetBooleanProperty(
        api.GetGamepadProperties(h),SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN,false);
    dev.colour=~0u;
}
// Only infer a conventional layout after SDL and the mapping databases
// have failed. Do not map wheels, flight sticks or instrument controllers.
static bool generic(SDL_JoystickID id) {
    auto type=api.GetJoystickTypeForID(id);
    if(type!=SDL_JOYSTICK_TYPE_UNKNOWN && type!=SDL_JOYSTICK_TYPE_GAMEPAD) return false;
    auto *j=api.OpenJoystick(id);
    if(!j) return false;
    int axes=api.GetNumJoystickAxes(j),buttons=api.GetNumJoystickButtons(j),hats=api.GetNumJoystickHats(j);
    api.CloseJoystick(j);
    if(axes<4 || buttons<10 || (!hats && buttons<14)) return false;
    const bool digital=buttons>=12 && (hats || buttons>=16) && axes<6;
    const int base=digital?8:6;
    char line[512];
    snprintf(line,sizeof line,"*,Generic Pad,a:b0,b:b1,x:b2,y:b3,leftshoulder:b4,rightshoulder:b5,"
        "leftx:a0,lefty:a1,rightx:a2,righty:a3,back:b%d,start:b%d,leftstick:b%d,rightstick:b%d,%s",
        base,base+1,base+2,base+3,digital?"lefttrigger:b6,righttrigger:b7,":
        axes>=6?"lefttrigger:a4,righttrigger:a5,":"");
    char dir[100];
    if(hats) strcpy_s(dir,"dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,");
    else snprintf(dir,sizeof dir,"dpup:b%d,dpright:b%d,dpdown:b%d,dpleft:b%d,",base+4,base+5,base+6,base+7);
    strcat_s(line,dir);
    return api.SetGamepadMapping(id,line) && api.IsGamepad(id);
}
static void update(DWORD now) {
    if(!init()) {
        for(int i=0;i<4;++i) if(pad[i].stop && LONG(now-pad[i].stop)>=0) {
            XINPUT_VIBRATION zero{};XInputSetState(i,&zero);pad[i].stop=0;
        }
        return;
    }
    api.UpdateGamepads();
    bool full=true;
    for(auto &d:pad) {
        if(d.handle && !api.GamepadConnected(d.handle)) {
            api.CloseGamepad(d.handle);
            d.handle=nullptr;d.intent=false;d.stop=0;d.held=0;d.active=false;
            nextScan=0;
        }
        if(!d.handle) full=false;
    }
    if(full || (nextScan && LONG(now-nextScan)<0)) return;
    nextScan=now+300;
    int count=0;
    auto *ids=api.GetJoysticks(&count);
    static SDL_JoystickID ignored[16]{};
    static unsigned cur;
    if(ids) {
        for(int i=0;i<count;i++) {
            if(!api.IsGamepad(ids[i])) {
                bool seen=false;
                for(auto id:ignored) if(id==ids[i]) seen=true;
                if(seen) continue;
                if(!generic(ids[i])) {ignored[cur++%16]=ids[i];continue;}
            }
            attach(ids[i]);
        }
        api.free(ids);
    }
}
static DWORD read(int i,XINPUT_STATE *state) {
    auto &d=pad[i];
    d.intent=false;
    if(!ready) {
        DWORD rc=XInputGetState(i,state);
        if(rc) {d.active=false;d.held=0;return rc;}
    } else {
        auto *h=d.handle;
        if(!h) return ERROR_DEVICE_NOT_CONNECTED;
        *state={};
        auto &g=state->Gamepad;
        static constexpr WORD map[]={0x1000,0x2000,0x4000,0x8000,0x20,0,0x10,0x40,0x80,0x100,0x200,1,2,4,8};
        static_assert(SDL_GAMEPAD_BUTTON_DPAD_RIGHT==14);
        for(int j=0;j<15;++j) if(map[j] && api.GetGamepadButton(h,SDL_GamepadButton(j))) g.wButtons|=map[j];
        auto axis=[h](SDL_GamepadAxis a) {return api.GetGamepadAxis(h,a);};
        auto invert=[](int y) {return SHORT(y==-32768 ? 32767 : -y);};
        auto trigger=[](int t) {return BYTE(t>0 ? (t*255+16383)/32767 : 0);};
        g.sThumbLX=axis(SDL_GAMEPAD_AXIS_LEFTX);
        g.sThumbLY=invert(axis(SDL_GAMEPAD_AXIS_LEFTY));
        g.sThumbRX=axis(SDL_GAMEPAD_AXIS_RIGHTX);
        g.sThumbRY=invert(axis(SDL_GAMEPAD_AXIS_RIGHTY));
        g.bLeftTrigger=trigger(axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
        g.bRightTrigger=trigger(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
    }
    auto &g=state->Gamepad;
    const bool engaged=g.wButtons || g.bLeftTrigger>60 || g.bRightTrigger>60 ||
        abs(int(g.sThumbLX))>16500 || abs(int(g.sThumbLY))>16500 ||
        abs(int(g.sThumbRX))>16500 || abs(int(g.sThumbRY))>16500;
    d.intent=(engaged && !d.active) || (g.wButtons & ~d.held)!=0;
    d.held=g.wButtons;d.active=engaged;
    return ERROR_SUCCESS;
}
}
bool intent(int p) { return unsigned(p)<4 && bank::pad[p].intent; }
const char *modelName(int p) {
    if(unsigned(p)>=4) return "Keyboard";
    auto &d=bank::pad[p];
    if(!d.handle) return "Controller";
    auto &api=bank::api;
    auto product=api.GetGamepadProduct(d.handle);
    const auto vendor=api.GetGamepadVendor(d.handle);
    if(vendor==0x045e) switch(product){
        case 0x0b12: case 0x0b13: return "Xbox Series";
        case 0x02d1: case 0x02dd: case 0x02ea: case 0x02fd: case 0x0b20: return "Xbox One";
        case 0x028e: case 0x02a1: return "Xbox 360";
    }
    if(vendor==0x054c) switch(product) {
        case 0x09cc:return "DualShock 4 V2";
        case 0x0ba0:return "DS4 Adapter";
        case 0x0df2:return "DualSense Edge";
    }
    if(d.family==DS4) return "DualShock 4";
    if(d.family==DualSense) return "DualSense";
    if(d.family==DS3) return vendor==0x054c?"PS3":"Classic PS";
    auto type=api.GetGamepadType(d.handle);
    if(type==SDL_GAMEPAD_TYPE_XBOXONE) {
        auto *s=api.GetGamepadName(d.handle);
        return s && strstr(s,"Series")?"Xbox Series":"Xbox One";
    }
    return type==SDL_GAMEPAD_TYPE_XBOX360?"Xbox 360":"Controller";
}
Family detected(int p) {return unsigned(p)<4 ? bank::pad[p].family : Xbox;}
// SDL owns the HID transport. One colour per physical device, even when
// the active viewport changes several times between two input updates.
void light(int p,int seat,int health,bool damage,bool paused,bool foreground,DWORD now){
    if(unsigned(p)>=4)return;
    auto &d=bank::pad[p];
    if(!d.handle || !d.rgb)return;
    if(!foreground || paused || health<=0)d.impactEnd=0;
    else if(damage)d.impactEnd=now+260;
    else if(d.impactEnd && LONG(now-d.impactEnd)>=0)d.impactEnd=0;
    const unsigned phase=(now/100u)%16u;
    const unsigned red=100u+18u*(phase<8u?phase:16u-phase);
    constexpr unsigned colours[]={0x175dff,0xf05616,0x11c581,0xa044de};
    const unsigned rgb=!foreground ? 0 : paused ? 0xe88516 : health<0 ? 0x15518c :
        !health ? 0x480210 : d.impactEnd ? 0xff2420 :
        health<30 ? ((red<<16)|0x0810u) : colours[seat&3];
    if(rgb==d.colour || ((foreground || d.colourFailed) && d.nextColour && LONG(now-d.nextColour)<0))return;
    bool ok=bank::api.SetGamepadLED(d.handle,BYTE(rgb>>16),BYTE(rgb>>8),BYTE(rgb));
    if(ok)d.colour=rgb;
    d.colourFailed=!ok;
    d.nextColour=now+(ok?80:3000);
}
void pulse(int p,WORD low,WORD high,DWORD ms) {
    if(unsigned(p)>=4) return;
    auto &d=bank::pad[p];
    if(bank::ready) {
        if(d.handle && (!ms || !d.nextRumble || LONG(GetTickCount()-d.nextRumble)>=0)){
            if(!bank::api.RumbleGamepad(d.handle,low,high,ms))d.nextRumble=GetTickCount()+2000;
            else d.nextRumble=0;
        }
    } else {
        XINPUT_VIBRATION rumble{low,high};
        if(XInputSetState(p,&rumble)==ERROR_SUCCESS) d.stop=ms ? GetTickCount()+ms : 0;
    }
}
// Process-local SDL test devices. Never create virtual pads in the user's input stack.
#ifndef BO1_STANDALONE_TEST
bool testDevices(int port,bool down,bool start) {
    using namespace bank;
    if(!std::getenv("BO1_N4_QA") || !std::getenv("BO1_QA_VIRTUAL") || !init()) return false;
    static SDL_Joystick *joy[4]{};
    static int ledWrites=0,rumbleWrites=0;
    static unsigned colourReadback;
    if(!joy[0]) {
        int n=0;auto *list=api.GetGamepads(&n);api.free(list);
        if(n) return false;
        auto add=reinterpret_cast<decltype(&SDL_AttachVirtualJoystick)>(GetProcAddress(lib,"SDL_AttachVirtualJoystick"));
        auto open=reinterpret_cast<decltype(&SDL_OpenJoystick)>(GetProcAddress(lib,"SDL_OpenJoystick"));
        if(!add || !open) return false;
        for(int i=0;i<4;++i) {
            SDL_VirtualJoystickDesc d{};d.version=sizeof d;d.type=SDL_JOYSTICK_TYPE_GAMEPAD;
            d.SetLED=[](void *,Uint8 r,Uint8 g,Uint8 b)->bool{colourReadback=(r<<16)|(g<<8)|b;++ledWrites;return true;};
            d.Rumble=[](void *,Uint16,Uint16)->bool{++rumbleWrites;return true;};
            d.naxes=6;d.nbuttons=15;d.name="Local QA";
            const WORD ids[]={0x0b13,0x09cc,0x0df2,0x0268};
            d.vendor_id=i ? 0x054c : 0x045e;d.product_id=ids[i];
            joy[i]=open(add(&d));
            if(!joy[i]) return false;
        }
        nextScan=0;GPad_UpdateAll();GPad_UpdateAll();
        if(std::getenv("NEXO_TEST_FEEDBACK")){
            for(int i=0;i<4;++i){
                pulse(i,9800,12000,55); pulse(i,0,0,0);
                if(i==1 || i==2){
                    const DWORD t=GetTickCount();
                    auto verify=[&](int ms,int hp,bool hit,bool paused,bool visible,unsigned rgb){
                        light(i,i,hp,hit,paused,visible,t+ms);
                        return pad[i].colour==rgb && colourReadback==rgb;
                    };
                    pad[i].nextColour=0;
                    if(!verify(0,100,false,false,true,i==1?0xf05616:0x11c581))return false;
                    const int writes=ledWrites;
                    light(i,i,100,false,false,true,t+100);
                    if(ledWrites!=writes || !verify(200,85,true,false,true,0xff2420) ||
                       !verify(300,85,false,true,true,0xe88516) ||
                       !verify(400,0,false,false,true,0x480210) ||
                       !verify(500,-1,false,false,true,0x15518c))return false;
                    light(i,i,10,false,false,true,t+600);
                    const unsigned low=colourReadback;
                    light(i,i,10,false,false,true,t+700);
                    if(low==colourReadback || !verify(710,100,false,false,false,0))return false;
                    pad[i].nextColour=0;
                }
            }
            if(ledWrites<8 || rumbleWrites<4)return false;
            if(FILE *report=fopen("Nexo-feedback-qa.txt","w")){
                fprintf(report,"LED %d, rumble %d\n",ledWrites,rumbleWrites);fclose(report);
            }
        }
    }
    auto button=reinterpret_cast<decltype(&SDL_SetJoystickVirtualButton)>(GetProcAddress(lib,"SDL_SetJoystickVirtualButton"));
    if(!button || unsigned(port)>=4 || !joy[port] || !button(joy[port],start?6:0,down)) return false;
    GPad_UpdateAll();
    for(int i=0;i<4;i++) if(!GPad_IsActive(i)) return false;
    return (GPad_GetButton(port,start?GPAD_START:GPAD_A)>.15)==down;
}
#endif
void closeDevices() {
    using namespace bank;
    for(int i=0;i<4;++i) {
        if(pad[i].handle || pad[i].stop) pulse(i,0,0,0);
        if(pad[i].handle){light(i,i,0,false,false,false,GetTickCount());api.CloseGamepad(pad[i].handle);}
        pad[i]={};
    }
    if(ready) api.QuitSubSystem(SDL_INIT_GAMEPAD);
    if(lib) FreeLibrary(lib);
    lib=nullptr;ready=false;
}
}

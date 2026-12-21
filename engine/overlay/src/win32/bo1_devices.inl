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
#include <ui/bo1_feedback.h>
#include "bo1_pad_models.h"
namespace bo1pad {
static SDL_JoystickID qaDevices[4]{};
static bool isolatedPads(){
    static bool yes=std::getenv("BO1_N4_QA") && std::getenv("BO1_QA_VIRTUAL") && std::getenv("NEXO_QA_DISPLAYS");
    return yes;
}
namespace bank {
#define PAD_API(X) X(GetJoysticks) X(IsGamepad) X(GetJoystickTypeForID) X(OpenJoystick) X(CloseJoystick) \
 X(GetNumJoystickAxes) X(GetNumJoystickButtons) X(GetNumJoystickHats) X(SetGamepadMapping) \
 X(GamepadHasSensor) X(SetGamepadSensorEnabled) X(GetGamepadSensorData) X(SetHint) X(InitSubSystem) X(QuitSubSystem) X(AddGamepadMappingsFromFile) \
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
    decltype(&SDL_SendGamepadEffect) sendEffect;
    unsigned char trigger[2],applied[2];
    DWORD release[2],retry;
    signal::Lamp lamp;
    DWORD refreshed;
    bool gyroAvailable,gyro;
};
static Device pad[4]{};
static HMODULE lib;
static bool tried,ready;
static DWORD nextScan;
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
    // SDL logical south/east/west/north must retain physical positions.
    api.SetHint("SDL_GAMECONTROLLER_USE_BUTTON_LABELS","0");
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_SWITCH,"1");
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_SWITCH2,"1");
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_COMBINE_JOY_CONS,"1");
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_WII,"1");
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_STEAM,"1");
    api.SetHint(SDL_HINT_JOYSTICK_HIDAPI_STEAMDECK,"1");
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
    if(isolatedPads() && id!=qaDevices[0] && id!=qaDevices[1] && id!=qaDevices[2] && id!=qaDevices[3])return;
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
    dev={h,id,identity,model(v,p,api.GetGamepadType(h),api.GetGamepadName(h)),0,false,true};
    dev.gyroAvailable=api.GamepadHasSensor(h,SDL_SENSOR_GYRO);
    dev.rgb=(dev.family==DS4 || dev.family==DualSense) && api.GetBooleanProperty(
        api.GetGamepadProperties(h),SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN,false);
    if(dev.family==DualSense && v==0x054c && (p==0x0ce6 || p==0x0df2))
        dev.sendEffect=reinterpret_cast<decltype(&SDL_SendGamepadEffect)>(GetProcAddress(lib,"SDL_SendGamepadEffect"));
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
// SDL testcontroller PS5 effects layout. Only enable the two trigger fields.
// Do not set audio, LED or rumble flags. No additional HID handle is opened.
static void serviceTriggers(Device &d,DWORD now,bool clear=false) {
    if(!d.handle || !d.sendEffect)return;
    unsigned char packet[47]={0x0c};
    bool dirty=false;
    for(int i=0;i<2;++i) {
        if(clear || LONG(now-d.release[i])>=0)d.trigger[i]=0;
        dirty|=d.applied[i]!=d.trigger[i];
        unsigned char *field=packet+10+i*11;
        field[0]=d.trigger[i]?0x01:0x05;
        field[1]=d.trigger[i]?38:0;
        field[2]=d.trigger[i];
    }
    if(!dirty || (!clear && d.retry && LONG(now-d.retry)<0))return;
    if(d.sendEffect(d.handle,packet,sizeof packet)){
        d.applied[0]=d.trigger[0];d.applied[1]=d.trigger[1];d.retry=0;
    }else d.retry=now+((d.applied[0] || d.applied[1])?50:1500);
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
        else if(d.applied[0] || d.applied[1])serviceTriggers(d,now);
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
// Convert angular velocity, never accumulated orientation. An inactive sensor
// contributes exactly zero. Preserve physical stick authority near saturation.
static SHORT motionAxis(SHORT physical,float speed){
    if(!(speed>0.07f || speed< -0.07f))return physical;
    const float amount=(speed>0.f ? speed : -speed)-.07f;
    const float delta=(speed>0 ? 1.f:-1.f)*(6200.f+amount*14750.f);
    const float value=physical+delta*(1.f-abs(int(physical))/32768.f);
    return SHORT(value>=32767.f?32767:value<=-32768.f?-32768:int(value));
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
        constexpr SDL_GamepadButton paddles[]={SDL_GAMEPAD_BUTTON_LEFT_PADDLE1,SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1,
            SDL_GAMEPAD_BUTTON_LEFT_PADDLE2,SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2};
        constexpr WORD alias[]={XINPUT_GAMEPAD_A,XINPUT_GAMEPAD_B,XINPUT_GAMEPAD_X,XINPUT_GAMEPAD_Y,0,0,0,0,0,0,
            XINPUT_GAMEPAD_LEFT_THUMB,XINPUT_GAMEPAD_RIGHT_THUMB};
        for(int j=0;j<rearKeys(d.family);++j)
            if(api.GetGamepadButton(h,paddles[j]))g.wButtons|=alias[rearAlias[j]];
        // SDL maps the two pad clicks to touchpad (left) and misc2 (right).
        // Never fire an action from finger contact. Steam/QAM stay with the OS.
        if(twinPads(d.family)){
            if(api.GetGamepadButton(h,SDL_GAMEPAD_BUTTON_TOUCHPAD))g.wButtons|=XINPUT_GAMEPAD_LEFT_THUMB;
            if(api.GetGamepadButton(h,SDL_GAMEPAD_BUTTON_MISC2))g.wButtons|=XINPUT_GAMEPAD_RIGHT_THUMB;
        }
        // Share/Create and View are SDL Back. PlayStation also supports a
        // physical click of the pad, never finger motion or a mere touch.
        if((d.family==DS4 || d.family==DualSense) && api.GetGamepadButton(h,SDL_GAMEPAD_BUTTON_TOUCHPAD))
            g.wButtons|=XINPUT_GAMEPAD_BACK;
        auto axis=[h](SDL_GamepadAxis a) {return api.GetGamepadAxis(h,a);};
        auto invert=[](int y) {return SHORT(y==-32768 ? 32767 : -y);};
        auto trigger=[](int t) {return BYTE(t>0 ? (t*255+16383)/32767 : 0);};
        g.sThumbLX=axis(SDL_GAMEPAD_AXIS_LEFTX);
        g.sThumbLY=invert(axis(SDL_GAMEPAD_AXIS_LEFTY));
        g.sThumbRX=axis(SDL_GAMEPAD_AXIS_RIGHTX);
        g.sThumbRY=invert(axis(SDL_GAMEPAD_AXIS_RIGHTY));
        g.bLeftTrigger=trigger(axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
        g.bRightTrigger=trigger(axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
        if(d.gyro && g.bLeftTrigger>60){
            float rate[3]{};
            if(api.GetGamepadSensorData(h,SDL_SENSOR_GYRO,rate,3)){
                g.sThumbRX=motionAxis(g.sThumbRX,-rate[1]);
                g.sThumbRY=motionAxis(g.sThumbRY,rate[0]);
            }
        }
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
int motionState(int p){
    if(unsigned(p)>=4 || !bank::pad[p].handle || !bank::pad[p].gyroAvailable)return -1;
    return bank::pad[p].gyro?1:0;
}
bool toggleMotion(int p){
    if(motionState(p)<0)return false;
    auto &d=bank::pad[p];
    if(!bank::api.SetGamepadSensorEnabled(d.handle,SDL_SENSOR_GYRO,!d.gyro))return false;
    d.gyro=!d.gyro;return true;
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
    if(d.family>=SwitchPro && d.family<FamilyCount){
        constexpr const char *names[]={"Switch Pro","Joy-Con Pair","Switch 2 Pro","Joy-Con 2 Pair","Wii U Pro","Wii U GamePad",
            "Steam Deck","Steam Controller","Steam Controller 2"};
        return names[d.family-SwitchPro];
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
    const auto old=d.lamp.state;
    const unsigned rgb=d.lamp.color(seat,health,damage,paused,foreground,now);
    // An impact, pause or focus transition is urgent. Rate-limit only
    // continuous changes, and slowly refresh a Bluetooth light after sleep.
    const bool refresh=foreground && now-d.refreshed>=5000u;
    if(rgb==d.colour && !refresh)return;
    if(d.nextColour && LONG(now-d.nextColour)<0 &&
        (d.colourFailed || (foreground && d.lamp.state==old)))return;
    bool ok=bank::api.SetGamepadLED(d.handle,BYTE(rgb>>16),BYTE(rgb>>8),BYTE(rgb));
    if(ok){d.colour=rgb;d.refreshed=now;}
    d.colourFailed=!ok;
    d.nextColour=now+(ok?80:3000);
}
void triggerKick(int p,bool left,unsigned char force,DWORD ms){
    if(unsigned(p)>=4)return;
    auto &d=bank::pad[p];
    if(!bank::ready || !d.sendEffect)return;
    const DWORD now=GetTickCount();
    d.release[left]=now+ms;d.trigger[left]=force;
    bank::serviceTriggers(d,now);
}
void pulse(int p,WORD low,WORD high,DWORD ms) {
    if(unsigned(p)>=4) return;
    auto &d=bank::pad[p];
    if(bank::ready) {
        if(!ms)bank::serviceTriggers(d,GetTickCount(),true);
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

bool virtualInput(int port) {
    return unsigned(port)<4 && qaDevices[port] && bank::pad[port].handle
        && bank::pad[port].id==qaDevices[port];
}
bool testDevices(int port,bool down,bool start,int testButton) {
    using namespace bank;
    if(!std::getenv("BO1_N4_QA") || !std::getenv("BO1_QA_VIRTUAL") || !init()) return false;
    static SDL_Joystick *joy[4]{};
    static int ledWrites=0,rumbleWrites=0;
    static unsigned colourReadback,adaptive[4][2]{},writes;
    static int indices[]={0,1,2,3};
    static unsigned samples[4][3]{};
    if(!joy[0]) {
        int n=0;auto *list=api.GetGamepads(&n);api.free(list);
        if(n && !isolatedPads()) return false;
        auto add=reinterpret_cast<decltype(&SDL_AttachVirtualJoystick)>(GetProcAddress(lib,"SDL_AttachVirtualJoystick"));
        auto open=reinterpret_cast<decltype(&SDL_OpenJoystick)>(GetProcAddress(lib,"SDL_OpenJoystick"));
        if(!add || !open) return false;
        for(int i=0;i<4;++i) {
            SDL_VirtualJoystickDesc d{};d.version=sizeof d;d.type=SDL_JOYSTICK_TYPE_GAMEPAD;
            d.userdata=&indices[i];
            d.SetLED=[](void *data,Uint8 r,Uint8 g,Uint8 b)->bool{
                samples[*static_cast<int *>(data)][2]=colourReadback=(r<<16)|(g<<8)|b;++ledWrites;return true;};
            d.SendEffect=[](void *data,const void *raw,int size)->bool{
                const auto *bytes=static_cast<const unsigned char *>(raw);
                if(size!=47 || bytes[0]!=0x0c || bytes[1])return false;
                auto *v=adaptive[*static_cast<int *>(data)];
                v[0]=bytes[10]==1?bytes[12]:0;v[1]=bytes[21]==1?bytes[23]:0;
                ++writes;return true;};
            d.Rumble=[](void *data,Uint16 lo,Uint16 hi)->bool{
                auto *v=samples[*static_cast<int *>(data)];v[0]=lo;v[1]=hi;++rumbleWrites;return true;};
            d.naxes=6;d.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;d.name="Local QA";
            const WORD ids[]={0x0b13,0x09cc,0x0df2,0x0268};
            const int modelIndex=std::getenv("NEXO_QA_XBOX_GUEST") && i<=1 ? 1-i : i;
            d.vendor_id=modelIndex ? 0x054c : 0x045e;d.product_id=ids[modelIndex];
            qaDevices[i]=add(&d);
            joy[i]=open(qaDevices[i]);
            if(!joy[i]) return false;
        }
        nextScan=0;GPad_UpdateAll();GPad_UpdateAll();
        if(std::getenv("NEXO_TEST_FEEDBACK")){
            for(int i=0;i<4;++i){
                signal::Mixer mix;
                auto send=[i](WORD lo,WORD hi,DWORD ms){pulse(i,lo,hi,ms);};
                mix.add(signal::Mixer::Damage,0,44000,25000,145);
                mix.tick(0,send);
                if(samples[i][0]!=44000 || samples[i][1]!=25000)return false;
                mix.add(signal::Mixer::Action,10,19500,33000,76);
                mix.tick(10,send);
                if(samples[i][0]!=44000 || samples[i][1]!=33000)return false;
                for(int j=0;j<4;++j)if(i!=j && (samples[j][0] || samples[j][1]))return false;
                mix.tick(86,send);
                if(samples[i][0]!=44000 || samples[i][1]!=25000)return false;
                mix.tick(145,send);
                if(samples[i][0] || samples[i][1])return false;
                // Check the same weapon envelopes that the event reader sends
                // to SDL. Independently stop each hand, then overlap both.
                const auto left=signal::recoil(4,1,150,true,false,false);
                const auto right=signal::recoil(2,0,62,false,false,false);
                mix.add(signal::Mixer::LeftShot,160,left.low,left.high,left.duration);
                mix.tick(160,send);
                if(samples[i][0]!=left.low || samples[i][1]!=left.high)return false;
                mix.add(signal::Mixer::RightShot,165,right.low,right.high,right.duration);
                mix.tick(165,send);
                if(samples[i][0]!=left.low || samples[i][1]!=right.high)return false;
                mix.tick(165+right.duration,send);
                if(samples[i][0]!=left.low || samples[i][1]!=left.high)return false;
                mix.tick(160+left.duration,send);
                if(samples[i][0] || samples[i][1])return false;
                mix.add(signal::Mixer::RightShot,300,right.low,right.high,right.duration);
                mix.tick(300,send);
                if(samples[i][0]!=right.low || samples[i][1]!=right.high)return false;
                for(int j=0;j<4;++j)if(i!=j && (samples[j][0] || samples[j][1]))return false;
                mix.tick(300+right.duration,send);
                if(samples[i][0] || samples[i][1])return false;
                if(pad[i].family==DS4 || pad[i].family==DualSense){
                    const DWORD t=GetTickCount();
                    auto verify=[&](int ms,int hp,bool hit,bool paused,bool visible,unsigned rgb){
                        light(i,i,hp,hit,paused,visible,t+ms);
                        return pad[i].colour==rgb && colourReadback==rgb && samples[i][2]==rgb;
                    };
                    pad[i].nextColour=0;
                    if(!verify(0,100,false,false,true,i==0?0x175dff:i==1?0xf05616:0x11c581))return false;
                    const int writes=ledWrites;
                    light(i,i,100,false,false,true,t+100);
                    if(ledWrites!=writes || !verify(200,85,true,false,true,0xff2420) ||
                       !verify(205,85,false,true,true,0xe88516) ||
                       !verify(210,85,false,false,true,i==0?0x175dff:i==1?0xf05616:0x11c581) ||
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
            for(int i=0;i<4;++i){
                triggerKick(i,false,61,100);
                triggerKick(i,true,77,300);
                if(i==2 && (adaptive[i][0]!=61 || adaptive[i][1]!=77))return false;
                if(i!=2 && (adaptive[i][0] || adaptive[i][1]))return false;
                if(i==2){
                    bank::serviceTriggers(pad[i],pad[i].release[0]);
                    if(adaptive[i][0] || adaptive[i][1]!=77)return false;
                }
                pulse(i,0,0,0);
                if(adaptive[i][0] || adaptive[i][1])return false;
            }
            if(ledWrites<8 || rumbleWrites<40 || writes!=4)return false;
            if(FILE *report=fopen("Nexo-feedback-qa.txt","w")){
                fprintf(report,"LED %d, rumble %d, DualSense %u. L/R solo, overlap, expiry, port isolation and reset OK\n",ledWrites,rumbleWrites,writes);fclose(report);
            }
        }
    }
    auto button=reinterpret_cast<decltype(&SDL_SetJoystickVirtualButton)>(GetProcAddress(lib,"SDL_SetJoystickVirtualButton"));
    const int index=testButton>=0?testButton:start?6:0;
    if(!button || !virtualInput(port) || !joy[port] || !button(joy[port],index,down)) return false;
    GPad_UpdateAll();
    for(int i=0;i<4;i++) if(!GPad_IsActive(i)) return false;
    if(testButton>=0) {
        const GamePadButton directions[]={GPAD_UP,GPAD_DOWN,GPAD_LEFT,GPAD_RIGHT};
        return (GPad_GetButton(port,index>=11 && index<=14?directions[index-11]:GPAD_BACK)>.15)==down;
    }
    return (GPad_GetButton(port,start?GPAD_START:GPAD_A)>.15)==down;
}
#endif
void closeDevices(bool owner) {
    using namespace bank;
    for(int i=0;i<4;++i) {
        if(owner && (pad[i].handle || pad[i].stop))pulse(i,0,0,0);
        if(pad[i].handle){
            if(owner)light(i,i,0,false,false,false,GetTickCount());
            serviceTriggers(pad[i],GetTickCount(),true);
            api.CloseGamepad(pad[i].handle);
        }
        pad[i]={};
    }
    if(ready) api.QuitSubSystem(SDL_INIT_GAMEPAD);
    if(lib) FreeLibrary(lib);
    lib=nullptr;ready=false;
}
}

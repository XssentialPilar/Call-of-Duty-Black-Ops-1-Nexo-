// Isolated SDL3 virtual gamepads, built as x86 beside a staged NexoBO1 directory.
#ifdef NDEBUG
#error Requires assertions
#endif
#define NOMINMAX
#define BO1_STANDALONE_TEST
#include <Windows.h>
#include <Xinput.h>
#include <cassert>
#include <algorithm>
#include <cstdint>
#include <climits>
#include <ui/bo1_buttons.h>
namespace bo1pad { bool locked(int){return false;} }
#include <win32/bo1_devices.inl>
using namespace bo1pad;
using namespace bo1pad::bank;
int main(){
    SetEnvironmentVariableA("BO1_N4_QA","1");
    assert(init());
    assert(motionAxis(0,.03f)==0 && motionAxis(0,-.03f)==0 && motionAxis(0,1.f)>0 && motionAxis(0,-1.f)<0);
    assert(motionAxis(0,10)==32767 && motionAxis(0,-10)==-32768);
    assert(model(0,0,SDL_GAMEPAD_TYPE_UNKNOWN,"Wii U GamePad")==WiiUGamePad);
    assert(motionState(0)==-1 && !toggleMotion(0));
#define LOAD(n) auto n=reinterpret_cast<decltype(&SDL_##n)>(GetProcAddress(lib,"SDL_" #n));assert(n)
    LOAD(AttachVirtualJoystick);LOAD(OpenJoystick);LOAD(SetJoystickVirtualButton);
    LOAD(SendJoystickVirtualSensorData);
    LOAD(SetJoystickVirtualAxis);LOAD(CloseJoystick);LOAD(DetachVirtualJoystick);
    struct Specs {WORD vendor,product; Family type;};
    constexpr Specs specs[]={{0x057e,0x2009,SwitchPro},{0x057e,0x2008,JoyCon},
        {0x057e,0x2069,SwitchPro2},{0x057e,0x2068,JoyCon2},{0x0079,0x1800,WiiUPro},
        {0x28de,0x1205,SteamDeck},{0x28de,0x1102,SteamController},{0x28de,0x1302,SteamController2}};
    assert(model(0x057e,0x0330,SDL_GAMEPAD_TYPE_UNKNOWN,"Wii Remote")==Xbox);
    assert(model(0x057e,0x0330,SDL_GAMEPAD_TYPE_UNKNOWN,"Wii U Pro Controller")==WiiUPro);
    assert(model(0x045e,0x028e,SDL_GAMEPAD_TYPE_XBOX360,"Steam Virtual Gamepad")==Xbox);
    for(int batch=0;batch<8;batch+=4){
        SDL_Joystick *joy[4]{};
        for(int i=0;i<4;++i){
            auto s=specs[batch+i];
            SDL_VirtualJoystickDesc d{};d.version=sizeof d;d.type=SDL_JOYSTICK_TYPE_GAMEPAD;
            d.naxes=6;d.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;d.name="Nexo virtual controller";
            d.vendor_id=s.vendor;d.product_id=s.product;
            auto id=AttachVirtualJoystick(&d);assert(id);
            joy[i]=OpenJoystick(id);assert(joy[i]);attach(id);
            assert(pad[i].id==id && detected(i)==s.type);
        }
        for(int i=0;i<4;++i){
            auto check=[i](unsigned expected){
                api.UpdateGamepads();
                for(int j=0;j<4;++j){
                    XINPUT_STATE state{};
                    assert(!bank::read(j,&state));
                    assert(state.Gamepad.wButtons==(i==j?expected:0));
                }
            };
            auto button=[&](int k,int mask){
                assert(SetJoystickVirtualButton(joy[i],k,true));check(mask);
                assert(SetJoystickVirtualButton(joy[i],k,false));check(0);
            };
            const unsigned masks[]={0x1000,0x2000,0x4000,0x8000,32,0,16,64,128,256,512,1,2,4,8};
            for(int k=0;k<15;++k)button(k,masks[k]);
            const int rear[]={SDL_GAMEPAD_BUTTON_LEFT_PADDLE1,SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1,
                SDL_GAMEPAD_BUTTON_LEFT_PADDLE2,SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2};
            const int bits[]={64,128,4096,8192};
            for(int k=0;k<4;++k)button(rear[k],k<rearKeys(detected(i))?bits[k]:0);
            button(SDL_GAMEPAD_BUTTON_TOUCHPAD,twinPads(detected(i))?64:0);
            button(SDL_GAMEPAD_BUTTON_MISC2,twinPads(detected(i))?128:0);
            button(SDL_GAMEPAD_BUTTON_MISC1,0);
            for(int k=0;k<6;++k)assert(SetJoystickVirtualAxis(joy[i],k,32767));
            api.UpdateGamepads();
            XINPUT_STATE state{};assert(!bank::read(i,&state));const auto &g=state.Gamepad;
            assert(g.sThumbLX==32767 && g.sThumbRX==32767 && g.sThumbLY==-32767 && g.sThumbRY==-32767);
            assert(g.bLeftTrigger==255 && g.bRightTrigger==255);
            std::printf("%s port %d OK\n",modelName(i),i);
        }
        for(int i=0;i<4;++i){
            api.CloseGamepad(pad[i].handle);CloseJoystick(joy[i]);
            assert(DetachVirtualJoystick(pad[i].id));pad[i]={};
        }
    }
    // A distinct adapter profile with real SDL sensor reports, gated by LT.
    SDL_VirtualJoystickSensorDesc sensor{SDL_SENSOR_GYRO,120.f};
    SDL_VirtualJoystickDesc adapter{};
    adapter.type=SDL_JOYSTICK_TYPE_GAMEPAD;adapter.version=sizeof adapter;
    adapter.naxes=6;adapter.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;
    adapter.name="Wii U GamePad";adapter.nsensors=1;adapter.sensors=&sensor;
    adapter.SetSensorsEnabled=[](void*,bool){return true;};
    const auto id=AttachVirtualJoystick(&adapter);assert(id);
    auto *j=OpenJoystick(id);assert(j);attach(id);
    assert(detected(0)==WiiUGamePad && motionState(0)==0);
    assert(toggleMotion(0) && motionState(0)==1 && motionState(1)==-1);
    const float rate[]={.9f,-.8f,0};
    assert(SetJoystickVirtualAxis(j,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,-32768));
    assert(SendJoystickVirtualSensorData(j,SDL_SENSOR_GYRO,10000,rate,3));
    api.UpdateGamepads();XINPUT_STATE state{};auto &g=state.Gamepad;
    assert(!bank::read(0,&state) && g.sThumbRX==0 && g.sThumbRY==0);
    assert(SetJoystickVirtualAxis(j,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,32767));
    assert(SendJoystickVirtualSensorData(j,SDL_SENSOR_GYRO,30000,rate,3));
    api.UpdateGamepads();
    assert(!bank::read(0,&state) && g.sThumbRX>10000 && g.sThumbRY>10000);
    assert(toggleMotion(0) && motionState(0)==0);
    assert(!bank::read(0,&state) && g.sThumbRX==0 && g.sThumbRY==0);
    api.CloseGamepad(pad[0].handle);CloseJoystick(j);pad[0]={};
    assert(DetachVirtualJoystick(id));
    puts("Wii U GamePad adapter + optional SDL gyro OK");
    closeDevices(false);
}

#pragma once
#include <ui/bo1_buttons.h>
#include <SDL3/SDL_gamepad.h>
#include <cstring>

namespace bo1pad::bank {
// Layout indexes match the 17 existing pages and saved prompt keys.
// A diagram is only a mapping suggestion for unidentified or virtual devices.
struct PadModel {
    Family family;
    int page;
    const char *name;
};
inline PadModel identify(unsigned v,unsigned p,SDL_GamepadType real,SDL_GamepadType mapped,
                         const char *raw,const char *mapping,bool steamInput=false) {
    auto contains=[](const char *s,const char *key){
        const auto n=std::strlen(key);
        if(s)for(;*s;++s)if(!_strnicmp(s,key,n))return true;
        return false;
    };
    // Windows can present a software endpoint using Microsoft's generic PID.
    // Don't claim to know the hardware behind that endpoint.
    if((v==0x28de && p==0x11ff) || contains(raw,"Steam Virtual") ||
       contains(mapping,"Steam Virtual") || (steamInput && (v==0x045e || !v)))
        return {Xbox,0,"Steam Input"};
    if(v==0x045e)switch(p){
        case 0x028e:case 0x02a1:case 0x0719:case 0x02a9:case 0x0291:return {Xbox,0,"Xbox 360"};
        case 0x02d1:case 0x02dd:return {Xbox,1,"Xbox One"};
        case 0x02ea:case 0x02e0:case 0x02fd:case 0x0b20:return {Xbox,1,"Xbox One S"};
        case 0x02e3:return {Xbox,1,"Xbox Elite"};
        case 0x0b00:case 0x0b05:case 0x0b22:return {Xbox,1,"Xbox Elite 2"};
        case 0x0b0a:case 0x0b0c:case 0x0b21:return {Xbox,1,"Xbox Adaptive"};
        case 0x0b12:case 0x0b13:return {Xbox,2,"Xbox Series"};
    }
    if(v==0x054c)switch(p){
        case 0x0268:return {DS3,3,"DualShock 3"};
        case 0x05c4:return {DS4,4,"DualShock 4"};
        case 0x09cc:return {DS4,5,"DualShock 4 V2"};
        case 0x0ba0:return {DS4,4,"DS4 Adapter"};
        case 0x0ce6:return {DualSense,6,"DualSense"};
        case 0x0df2:return {DualSense,7,"DualSense Edge"};
    }
    if(v==0x057e)switch(p){
        case 0x2009:return {SwitchPro,8,"Switch Pro"};
        case 0x2008:case 0x200e:return {JoyCon,9,"Joy-Con Pair"};
        case 0x2069:return {SwitchPro2,10,"Switch 2 Pro"};
        case 0x2068:return {JoyCon2,11,"Joy-Con 2 Pair"};
        case 0x2006:case 0x2007:
            if(real==SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR)return {JoyCon,9,"Joy-Con Pair"};
            return {JoyCon,9,p==0x2006?"Joy-Con L":"Joy-Con R"};
        case 0x2066:case 0x2067:
            if(real==SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR)return {JoyCon2,11,"Joy-Con 2 Pair"};
            return {JoyCon2,11,p==0x2067?"Joy-Con 2 L":"Joy-Con 2 R"};
    }
    if(v==0x28de)switch(p){
        case 0x1205:return {SteamDeck,14,"Steam Deck"};
        case 0x1101:case 0x1102:case 0x1106:case 0x1142:return {SteamController,15,"Steam Controller"};
        case 0x1302:case 0x1303:return {SteamController2,16,"Steam Controller 2"};
    }
    if(v==0x0079 && p==0x1800)return {WiiUPro,12,"Wii U Pro"};
    // SDL's physical type is independent of gamecontrollerdb user overrides.
    const auto t=real==SDL_GAMEPAD_TYPE_UNKNOWN || real==SDL_GAMEPAD_TYPE_STANDARD?mapped:real;
    auto has=[&](const char *key){return contains(raw,key);};
    if(t==SDL_GAMEPAD_TYPE_PS3)return {DS3,3,"PS3"};
    if(t==SDL_GAMEPAD_TYPE_PS4)return {DS4,4,"PS4"};
    if(t==SDL_GAMEPAD_TYPE_PS5)return {DualSense,6,"PS5"};
    if(t==SDL_GAMEPAD_TYPE_XBOXONE)return has("Series")?PadModel{Xbox,2,"Xbox Series"}:PadModel{Xbox,1,"Xbox One"};
    if(t==SDL_GAMEPAD_TYPE_XBOX360)return {Xbox,0,"Xbox compatible"};
    if(t==SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR)
        return has("Joy-Con 2")?PadModel{JoyCon2,11,"Joy-Con 2 Pair"}:PadModel{JoyCon,9,"Joy-Con Pair"};
    if(t==SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT)return {JoyCon,9,"Joy-Con L"};
    if(t==SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT)return {JoyCon,9,"Joy-Con R"};
    if(has("Switch 2 Pro"))return {SwitchPro2,10,"Switch 2 Pro"};
    if(t==SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO)return {SwitchPro,8,"Switch Pro"};
    if(has("Joy-Con 2") && has("Pair"))return {JoyCon2,11,"Joy-Con 2 Pair"};
    // The Wii Remote and Wii U Pro can share a product ID.
    if(has("Wii U Pro") || has("WiiU Pro"))return {WiiUPro,12,"Wii U Pro"};
    if(has("Wii U GamePad") || has("WiiU GamePad"))return {WiiUGamePad,13,"Wii U GamePad"};
    if(has("Steam Deck") || has("SteamDeck"))return {SteamDeck,14,"Steam Deck"};
    if(has("Steam Controller 2") || has("Triton"))return {SteamController2,16,"Steam Controller 2"};
    if((has("Steam Controller") || t==SDL_GAMEPAD_TYPE_STEAM) && !has("HORI") && !has("Virtual"))
        return {SteamController,15,"Steam Controller"};
    switch((v<<16)|p){
        case 0x08100003:case 0x09258888:case 0x66660667:case 0x146b0303:
        case 0x0d9d3013:case 0x66668804:case 0x04d90002:case 0x11ff3341:
        case 0x08100001:case 0x25630575:return {DS3,3,"Classic PS"};
    }
    return {Xbox,0,"Controller"};
}
}

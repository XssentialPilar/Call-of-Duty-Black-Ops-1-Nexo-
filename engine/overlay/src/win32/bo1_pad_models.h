#pragma once
#include <ui/bo1_buttons.h>
#include <SDL3/SDL_gamepad.h>
#include <cstring>
namespace bo1pad::bank {
static Family model(unsigned v,unsigned p,SDL_GamepadType t,const char *name) {
    if(v==0x057e)switch(p){
        case 0x2009:return SwitchPro;
        case 0x2008:case 0x200e:return JoyCon;
        case 0x2069:return SwitchPro2;
        case 0x2068:return JoyCon2;
        case 0x2066:case 0x2067:if(t==SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR)return JoyCon2;break;
    }
    if(v==0x28de)switch(p){
        case 0x1205:return SteamDeck;
        case 0x1101:case 0x1102:case 0x1106:case 0x1142:return SteamController;
        case 0x1302:case 0x1303:return SteamController2;
    }
    auto has=[name](const char *key){
        if(name)for(const char *c=name;*c;++c)if(!_strnicmp(c,key,std::strlen(key)))return true;
        return false;
    };
    if((v==0x0079 && p==0x1800) || has("Wii U Pro") || has("WiiU Pro"))return WiiUPro;
    if(has("Wii U GamePad") || has("WiiU GamePad"))return WiiUGamePad;
    if(has("Joy-Con 2") && (has("Pair") || t==SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR))return JoyCon2;
    if(has("Switch 2 Pro"))return SwitchPro2;
    if(t==SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO)return SwitchPro;
    if(t==SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR)return JoyCon;
    if(has("Steam Deck") || has("SteamDeck"))return SteamDeck;
    if(has("Steam Controller 2") || has("Triton"))return SteamController2;
    if(has("Steam Controller") && !has("HORI") && !has("Virtual"))return SteamController;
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
}

#pragma once
#include <algorithm>
#include <ui/ui_atoms.h>
#include <ui/ui_main.h>

namespace NexoArrows {
// Same cached materials and placement as Item_Text_Paint in ui_shared.cpp.
// Do not retain pointers across UI_AssetCache or changes of split-screen view.
inline void draw(float centerX,float centerY,float size,bool right,const float *color,
                 const ScreenPlacement *place=&scrPlaceFull,int ax=2,int ay=2){
    auto *material=right?sharedUiInfo.assets.dvarlistArrowRight:sharedUiInfo.assets.dvarlistArrowLeft;
    if(!material || !(size>0.f))return;
    UI_DrawHandlePic(place,centerX-size*.5f,centerY-size*.5f,size,size,ax,ay,color,material);
}

inline void pair(float textLeft,float textRight,float centerY,float size,const float *color,
                 const ScreenPlacement *place=&scrPlaceFull,int ax=2,int ay=2){
    draw(textLeft-size*.5f,centerY,size,false,color,place,ax,ay);
    draw(textRight+size*.5f,centerY,size,true,color,place,ax,ay);
}

// Share the fitted geometry with hit testing. Focus never shifts the label.
struct Metrics { float w,h,scale; };
inline Metrics measure(const char *text,float width,float scale){
    if(!text || !*text || width<=2.f || scale<=0.f)return {};
    auto *font=UI_GetFontHandle(&scrPlaceFull,0,scale);
    if(!font)return {};
    float w=float(UI_TextWidth(text,256,font,scale));
    float h=float(UI_TextHeight(font,scale));
    if(w+2*h>width){
        scale*=width/(w+2*h);
        w=float(UI_TextWidth(text,256,font,scale));
        h=(std::min)(float(UI_TextHeight(font,scale)),(width-w)*.5f);
    }
    return {w,h,scale};
}
inline bool leftHit(float mouse,float right,const char *text,float width,float scale){
    const auto m=measure(text,width,scale);
    const float x=right-m.w-2*m.h;
    return m.h>0.f && mouse>=x && mouse<x+m.h;
}
inline void value(float x,float baseline,const char *text,float width,float scale,
                  const float *color,bool centered=false,int style=0,bool enabled=true){
    const auto m=measure(text,width,scale);
    if(m.h<=0.f)return;
    const float w=m.w,h=m.h;
    scale=m.scale;
    auto *font=UI_GetFontHandle(&scrPlaceFull,0,scale);
    if(!font)return;
    const float left=centered?x-w*.5f:x-w-h;
    if(enabled)pair(left,left+w,baseline-h*.5f,h,color);
    UI_DrawText(&scrPlaceFull,const_cast<char*>(text),256,font,left,baseline,2,2,scale,color,style);
}
}

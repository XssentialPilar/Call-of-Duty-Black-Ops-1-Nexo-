#pragma once
#include <cstring>

// Coordinates and font measurements must use the same virtual canvas.
// Never modify rectClient, which is shared with navigation and hit testing.
namespace NexoMenuFit {
// These wait dialogs and short file prompts share the auto-wrap flag
// with paragraph text, but their status box is only one row tall.
// Keep long warnings, descriptions, subtitles and input fields on native wrap.
inline bool statusRow(const char *menu,int type,float width,float height){
    if(!menu || type!=1 || width<160 || height<16 || height>21)return false;
    auto starts=[&](const char *prefix){return std::strncmp(menu,prefix,std::strlen(prefix))==0;};
    return starts("popup_connecting") || starts("popup_inliveconnecting") ||
           starts("popup_downloading") || starts("popup_getting") || starts("popup_getlclan") ||
           starts("popup_fetchstats") || starts("popup_uploading") || starts("popup_reconnecting") ||
           starts("popup_creating_account") || starts("popup_deleting_account") ||
           starts("bm_saving_popup") || starts("saving_popup") || starts("menu_joinsession") ||
           starts("menu_game_mode_upload_confirm") || starts("fileshare_slotselection_") || starts("fileshare_submitrating") ||
           (starts("menu_fileshare_") && !std::strstr(menu,"error"));
}
// Use the same virtual coordinates for actual painting and the catalog.
// Restrict division to native two-column menu families. A shared hit area
// remains untouched; only the text and selector glyphs move.
inline bool family(const char *name, const char *prefix){
    return name && !std::strncmp(name,prefix,std::strlen(prefix));
}
inline bool sharedRow(const char *name){
    return family(name,"options") || family(name,"basictraining_settings") ||
           family(name,"menu_xboxlive") || family(name,"custom_") ||
           family(name,"server_settings") || family(name,"popup_respawn_settings") ||
           family(name,"popup_lives_and_health_settings") || family(name,"popup_team_settings") ||
           family(name,"popup_ffa_spectate_settings") || family(name,"openblops_bot_settings");
}
inline bool localizedRow(const char *name,float width=0,float height=0){
    // Playercard XP text lies inside the track below its top inset.
    // Its width follows the indicator. Leave title and raw anchors alone.
    if(height>=14.f && height<17.f && width>=24.f && family(name,"menu_playercard_self"))return true;
    // The focused card and challenge captions use a plain type-1 expression
    // over the type-3 button. Fit both states alike. Ignore the wider title,
    // aliases, XP anchors, badges and wrapped descriptions.
    if((width==190.f || width==240.f) && height==17.f &&
       (family(name,"menu_playercard_self") || family(name,"menu_playercard_challenges")))return true;
    return sharedRow(name) || family(name,"menu_aar_") || family(name,"menu_wager_aar_") ||
           family(name,"menu_cr_") || family(name,"select_map") || family(name,"select_game_mode") ||
           family(name,"basictraining_difficulty") || family(name,"levels") ||
           family(name,"live_flyout") || family(name,"systemlink_flyout") ||
           family(name,"operations_flyout") || family(name,"theater_flyout");
}
struct Cell {float x,width,indent;};
inline Cell split(Cell area,float h,float divider,bool value){
    if(!(divider>area.width*.5f && divider<area.width && h>=9 && h<=28))return area;
    const float cut=divider-h-3.f;
    // Both the arrows and the gap must fit before narrowing the caption.
    if(cut<24 || area.width-cut<2*h+10.f)return area;
    if(value)return {area.x+cut,area.width-cut,0};
    area.width=cut;
    return area;
}
template<class Item,class Text,class TextOf>
inline Cell cell(const char *name,Item *item,const Text *td,float x,float w,float h,TextOf textOf){
    const float offset=td->textalignx;
    const Cell full{x,w,offset<0?-offset:offset};
    if(!item->parent || w<120 || h<9 || h>28 || (td->textAlignMode&3) || !sharedRow(name))return full;
    if(item->type==10 || item->type==11)return split(full,h,offset,true);
    if(item->type!=1 || full.indent>=w*.5f)return full;
    const auto &a=item->window.rectClient;
    for(int i=0;i<item->parent->itemCount;++i){
        auto *peer=item->parent->items[i];
        if(!peer || (peer->type!=10 && peer->type!=11 && peer->type!=7))continue;
        const auto &b=peer->window.rectClient;
        if(a.x!=b.x || a.y!=b.y || a.w!=b.w || a.h!=b.h ||
           a.horzAlign!=b.horzAlign || a.vertAlign!=b.vertAlign)continue;
        const auto *value=textOf(peer);
        if(value && !(value->textAlignMode&3) && value->textalignx>w*.5f && value->textalignx<w)
            return split(full,h,value->textalignx,false);
    }
    return full;
}
// T5 positions text at its baseline. Height alone cannot detect a glyph
// extending above or below a row. Keep the authored alignment when safe.
inline float baseline(float authored,float top,float height,float line){
    if(line<=0 || line>height)return authored;
    const float pad=height-line>=2.f?1.f:(height-line)*.5f;
    const float lo=top+line+pad,hi=top+height-pad;
    return authored<lo?lo:authored>hi?hi:authored;
}
struct Metrics {float width,height;};
struct Result {float scale,pad;};
template<class Measure>
inline Result fit(float width,float height,float border,float scale,bool arrows,float indent,Measure measure){
    const float margin=border>1.f?border+2.f:3.f;
    if(!(scale>0 && width>2*margin+1 && height>2))return {scale,0};
    // BO1 may switch font at a scale threshold. Remeasure each candidate.
    // A fixed left/right inset aligns all rows of a flyout. Preserve it
    // unless that would consume more than half of the row on its own.
    const float inset=indent>margin && indent<width*.5f?indent:margin;
    for(int pass=0;pass<8;++pass){
        const Metrics m=measure(scale);
        if(!(m.width>0 && m.height>0))return {scale,0};
        const float row=m.width+(arrows?2*m.height:0);
        const float w=(width-inset-margin-1)/row,h=(height-1)/m.height;
        if(w>=1 && h>=1)return {scale,margin+(arrows?m.height:0)};
        const float ratio=w<h?w:h;
        const float next=scale*(ratio<.25f?.25f:ratio>.96f?.96f:ratio);
        if(next<=0 || next==scale)break;
        scale=next;
    }
    return {scale,margin+(arrows?measure(scale).height:0)};
}
inline float anchor(float x,float width,float left,float span,float pad){
    const float lo=left+pad,hi=left+span-pad-width;
    if(hi<lo)return left+(span-width)*.5f;
    return x<lo?lo:x>hi?hi:x;
}
}

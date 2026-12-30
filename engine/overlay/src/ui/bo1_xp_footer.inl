#include <cstdlib>
// The PC fastfiles give the two dynamic strings separate origins just 60
// units apart. Their 10-unit rects are anchors, not clipping bounds. Use
// the actual font and localized caption without evaluating the caption expression
// or depending on the previous frame's cached width.
static float BO1_XpCaptionSpan(UiContext *dc,itemDef_s *caption,float minimum,float total)
{
    if(!caption || (caption->type!=1 && caption->type!=3))return minimum;
    const auto *td=Item_GetTextDef(caption);
    if(!td || !(td->textscale>0))return minimum;
    const auto *label=UI_SafeTranslateString("MPUI_NEXT_LEVEL_CAPS");
    auto *font=Item_GetFont(dc->contextIndex,caption);
    if(!font || !label || !*label)return minimum;
    const float span=UI_TextWidth(label,0,font,td->textscale)+8.f+
        (td->textalignx>0?td->textalignx:0.f);
    // Keep the track usable even with fallback fonts and very long labels.
    // Single-row fitting handles a prefix wider than its reserved cell.
    const float limit=total*.45f;
    return span>limit?limit:span>minimum?span:minimum;
}

static void BO1_XpTextCell(UiContext *dc,itemDef_s *it,float x,float width,float top,float height)
{
    it->window.rect.x=x;
    it->window.rect.w=width;
    // Both pieces share a baseline inside the track. Never reuse the old
    // y from an animated anchor, which may be below the current track.
    it->window.rect.y=top+2.f;
    it->window.rect.h=height-4.f;
    // Invalidate the per-client text anchor on locale, rank or viewport changes.
    if(auto *td=Item_GetTextDef(it))td->textRect[dc->contextIndex].w=0;
}

// The in-game diagnostic can move the indicator without changing a profile.
static float BO1_XpFraction(float raw,float total)
{
    if(N4_BackgroundTest() && std::getenv("NEXO_QA_HISTORY")){
        if(const char *source=std::getenv("NEXO_QA_XP_PERCENT")){
            char *end=nullptr;
            const long value=std::strtol(source,&end,10);
            if(end!=source && !*end && value>=0 && value<=100)return float(value)*.01f;
        }
    }
    return raw>0 && total>0 ? (raw<total?raw/total:1.f) : 0.f;
}

// Reserve the entire arrow, including its clamped position at 0% and 100%.
// Keep the complete localized XP expression on one side of the moving edge.
static void BO1_XpValue(UiContext *dc,itemDef_s *it,float left,float width,
                        float fraction,float marker,float textMin,float top,float height)
{
    auto *td=Item_GetTextDef(it);
    if(!td)return;
    const char *text=td->text;
    if(!text && td->textExpData && td->textExpData->textExp.filename)
        text=GetExpressionResultString(dc->contextIndex,it,&td->textExpData->textExp);
    if(text && *text=='@')text=UI_SafeTranslateString(text+1);
    auto *font=Item_GetFont(dc->contextIndex,it);
    const float measured=font && text && *text ?
        float(UI_TextWidth(text,0,font,td->textscale)) : 0.f;
    const float required=measured+8.f+(td->textalignx>0?td->textalignx:0.f);
    const float span=required>=24.f ? required : 24.f;
    const float tip=marker>0 && marker<=width ? marker : 10.f;
    const float offset=fraction*width-tip*.5f;
    const float x=left+(offset<=0?0:offset>width-tip?width-tip:offset);
    const float before=x-4.f;
    const float after=x+tip+4.f>textMin?x+tip+4.f:textMin;
    const float roomRight=left+width-4.f-after,roomLeft=before-textMin;
    // If an exceptionally long translation needs fitting, pass the larger
    // of the two cells to the engine's normal single-row font fitting.
    const bool right=roomRight>=span || (roomLeft<span && roomRight>=roomLeft);
    const float available=right?roomRight:roomLeft;
    if(!(available>0))return;
    const float cell=span<available?span:available;
    BO1_XpTextCell(dc,it,right?after:before-cell,cell,top,height);
}

// Reflow MP experience bars after their animation and expression pass. The
// original bars, text, rank materials and score fraction still come from T5.
static void BO1_PauseFooter(UiContext *dc,itemDef_s *it)
{
    auto *menu=it->parent;
    if(!menu || !menu->window.name || !BO1_Local())return;
    auto &r=it->window.rect;
    // My Playercard uses unnamed items. Its fill, arrow and rank icon are
    // relative to the left edge of the card, but drawn from screen center.
    const bool career=!I_stricmp(menu->window.name,"menu_cr_career_summary");
    if(career || !I_stricmp(menu->window.name,"menu_playercard_self") ||
       !I_stricmp(menu->window.name,"menu_playercard_self_basictraining")){
        if((it->type!=1 && it->type!=2) || r.horzAlign!=2 || r.vertAlign!=2)return;
        for(int first=0;first+9<=menu->itemCount;++first){
            auto **group=menu->items+first;
            if(!group[0] || group[0]->type!=2 || group[0]->rectExpData ||
               !group[2] || !group[2]->rectExpData || !group[3] || !group[3]->rectExpData)continue;
            // Track, shading, fill, arrow, prefix, XP text and next rank.
            constexpr int kinds[]={2,2,2,2,1,1,1};
            int k=0;
            for(;k<7 && group[k] && group[k]->type==kinds[k];++k){}
            if(k!=7)continue;
            const auto track=group[0]->window.rect;
            const auto prefix=group[4]->window.rect;
            const auto &rank=group[6]->window.rect;
            const float gap=rank.x-(track.x+track.w);
            if(!(track.w>0 && track.h>0 && prefix.x<track.x && gap>=0 && gap<track.h &&
                rank.w>0 && rank.h>0 && rank.h<=track.h))continue;
            // Match the prefix inset at the other edge. Reserve the native
            // rank cell, one square icon and both gutters in virtual units.
            int slot=0;
            while(slot<10 && first+slot<menu->itemCount && group[slot]!=it)++slot;
            if(slot==10 || first+slot>=menu->itemCount)return;
            const float right=career ? rank.x+rank.w+gap+rank.h : 2.f*menu->window.rect.x-prefix.x;
            const float usable=right-prefix.x-rank.w-rank.h-2.f*gap;
            const float left=prefix.x+BO1_XpCaptionSpan(dc,group[4],track.x-prefix.x,usable);
            const float width=right-left-rank.w-rank.h-2.f*gap;
            if(!(width>track.h))return;
            if(slot<=1){
                r.x=left;r.w=width;
            }else if(slot<=3){
                const float raw=group[2]->window.rect.w;
                const float fill=width*BO1_XpFraction(raw,track.w);
                if(it==group[2]){
                    r=track;r.x=left;r.w=fill;
                }else if(r.w>0 && r.w<=width){
                    const float offset=fill-r.w*.5f;
                    r.x=left+(offset<=0?0:offset>width-r.w?width-r.w:offset);
                    r.y=track.y+track.h-2.f;
                }
            }else if(slot==4){
                BO1_XpTextCell(dc,it,prefix.x,left-prefix.x,track.y,track.h);
            }else if(slot==5){
                BO1_XpValue(dc,it,left,width,BO1_XpFraction(group[2]->window.rect.w,track.w),
                            group[3]->window.rect.w,left+4.f,track.y,track.h);
            }else if(slot<=7 && it->type==1){
                r.x=left+width+gap;
            }else if(slot>=8 &&
                     it->type==2 && it->rectExpData && r.w>0 && r.w<=track.h && r.h>0 && r.h<=track.h){
                r.x=right-r.w;r.y=track.y+(track.h-r.h)*.5f;
            }
            return;
        }
        return;
    }
    // After Action Report uses a centered track. Its two animated xp_bar
    // items inherit a different origin in the PC fastfiles. Preserve the
    // fraction and the right edge while making room for the translated label.
    if(!I_stricmp(menu->window.name,"menu_aar_summary")){
        if(it->type!=1 && it->type!=2)return;
        for(int j=2;j+1<menu->itemCount;++j){
            auto **items=menu->items+j;
            auto xp=[](itemDef_s *m){return m && m->type==2 && m->window.name &&
                !I_stricmp(m->window.name,"xp_bar");};
            if(!xp(items[0]) || !xp(items[1]) ||
               !items[-2] || items[-2]->type!=2 || !items[-1] || items[-1]->type!=2)continue;
            int slot=-2;
            while(slot<8 && j+slot<menu->itemCount && items[slot]!=it)++slot;
            if(slot==8 || j+slot>=menu->itemCount || slot==4 || slot==5)return;
            auto track=items[-2]->window.rect;
            if(!(track.w>0 && track.h>0))return;
            const float nativeWidth=track.w;
            const float end=track.x+nativeWidth;
            if(j+3<menu->itemCount && items[2] && items[2]->type==1 &&
               items[3] && items[3]->type==1){
                const float x=items[2]->window.rect.x;
                if(x<track.x){
                    track.x=x+BO1_XpCaptionSpan(dc,items[2],track.x-x,end-x);
                    track.w=end-track.x;
                    if(!(track.w>track.h))return;
                    if(it==items[2] || it==items[3]){
                        if(it==items[2])BO1_XpTextCell(dc,it,x,track.x-x,track.y,track.h);
                        else BO1_XpValue(dc,it,track.x,track.w,
                            BO1_XpFraction(items[0]->window.rect.w,nativeWidth),items[1]->window.rect.w,track.x+4.f,track.y,track.h);
                        return;
                    }
                    if(it==items[-2] || it==items[-1]){
                        r.x=track.x;r.w=track.w;
                        return;
                    }
                }
            }
            // Some report variants also compute the badge from a screen
            // origin instead of the local rank label. Locate both variants.
            if(it!=items[0] && it!=items[1]){
                if(j+7<menu->itemCount && (it==items[6] || it==items[7]) &&
                   items[4] && items[5] && items[4]->type==1 && items[5]->type==1 &&
                   it->rectExpData && r.w>0 && r.h>0 && r.w<=24 && r.h<=24){
                    r.horzAlign=track.horzAlign;r.vertAlign=track.vertAlign;
                    r.x=track.x+track.w+23.f;r.y=track.y+(track.h-r.h)*.5f;
                }
                return;
            }
            float fill=items[0]->window.rect.w;
            fill=track.w*BO1_XpFraction(fill,nativeWidth);
            if(it==items[0]){
                r=track;r.w=fill;
            }else{
                float marker=r.w>0 && r.w<=track.w?r.w:10.f;
                float center=fill<marker*.5f?marker*.5f:fill;
                if(center>track.w-marker*.5f)center=track.w-marker*.5f;
                r.horzAlign=track.horzAlign;r.vertAlign=track.vertAlign;
                r.w=marker;r.x=track.x+center-marker*.5f;r.y=track.y+track.h-2.f;
            }
            return;
        }
        return;
    }
    if(!it->rectExpData || I_stricmp(menu->window.name,"class"))return;
    const auto &place=scrPlaceView[dc->contextIndex];
    const float safeWidth=place.virtualViewableMax[0]-place.virtualViewableMin[0];
    if(!(safeWidth>=480.f))return;

    // The background, prefix and scrolling text share one baseline. Keep
    // both versions of the ticker clear of the map, rank and Back button.
    const char *name=it->window.name;
    if(name && (!I_stricmp(name,"tickerBackground") || !I_stricmp(name,"tickerHeaderText") || !I_stricmp(name,"ticker"))) {
        if(r.vertAlign==3)r.y=it->window.rectClient.y+54.f;
        if(r.horzAlign==2 && r.w>0) {
            const float x=safeWidth*.5f-30.f-455.f;
            r.x=x+(!I_stricmp(name,"ticker") ? 22.f : !I_stricmp(name,"tickerHeaderText") ? 5.f : 0.f);
        }
        return;
    }
    if(r.horzAlign!=3 || r.vertAlign!=2 || r.y<108 || r.y>145) return;
    // Find the sequence instead of relying on item numbers in a fastfile.
    constexpr int kinds[]={2,2,2,2,3,3,3,3,2,2};
    for(int first=0;first+10<=menu->itemCount;++first) {
        auto **group=&menu->items[first];
        if(!group[0] || group[0]->type!=2 || !group[0]->rectExpData)continue;
        int slot=-1,k=0;
        for(;k<10;++k) {
            const auto *member=group[k];
            if(!member || member->type!=kinds[k] || !member->rectExpData)break;
            if(member==it)slot=k;
        }
        if(k!=10 || slot<0)continue;
        const float nativeWidth=group[0]->window.rect.w;
        if(!(nativeWidth>0))return;
        // Keep the engine's right alignment. Reserve a fixed-width cell for
        // the rank and badge and enough space at the left for the XP label.
        const float width=safeWidth-60.f-44.f;
        const float left=30.f-safeWidth, top=138.f;
        const float end=left+width;
        const float rawFill=group[2]->window.rect.w;
        const float fraction=BO1_XpFraction(rawFill,nativeWidth);
        switch(slot){
        case 0:case 1:r.x=left;r.y=top;r.w=width;break;
        case 2:r.x=left;r.y=top;r.w=width*fraction;break;
        case 3:{
            const float offset=width*fraction-r.w*.5f;
            r.x=left+(offset<=0?0:offset>width-r.w?width-r.w:offset);
            r.y=top+18;break;
        }
        case 4:case 5:{
            const float split=left+6+BO1_XpCaptionSpan(dc,group[4],65.f,width-6);
            if(!(end-split>24.f))return;
            if(slot==4)BO1_XpTextCell(dc,it,left+6,split-left-6,top,group[0]->window.rect.h);
            else BO1_XpValue(dc,it,left,width,fraction,group[3]->window.rect.w,split,top,group[0]->window.rect.h);
            break;
        }
        case 6:case 7:r.x=end+4;r.y=top+2;break;
        case 8:case 9:r.x=end+25;r.y=top+1.5f;break;
        }
        return;
    }
}

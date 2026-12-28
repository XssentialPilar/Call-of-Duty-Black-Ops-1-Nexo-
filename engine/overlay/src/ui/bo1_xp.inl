// Combat Record supplies horizontal tab positions relative to the left
// edge of the inner frame, but centers its window on the screen. Adjust
// each fresh expression result before the hit rectangle is saved. Never
// add an offset to a previous frame or to a running animation.
static void BO1_CombatRect(itemDef_s *it)
{
    const auto *menu=it->parent;
    if(!menu || !menu->window.name || I_strnicmp(menu->window.name,"menu_cr_",8) ||
       !it->rectExpData || !it->rectExpData->rectXExp.filename ||
       (it->animInfo && it->animInfo->animating) || !BO1_Local())return;
    auto &r=it->window.rect;
    if(r.horzAlign!=2 || r.vertAlign!=2 || !(r.w>0 && r.h>0))return;
    if(it->type==0 || it->type==3){
        const rectDef_s *inner=nullptr;
        for(int j=0;j<menu->itemCount;++j){
            const auto *part=menu->items[j];
            if(!part || part->type!=0 || !part->window.background)continue;
            const auto *material=part->window.background->info.name;
            if(!material)continue;
            const auto &box=part->window.rect;
            if(!I_stricmp(material,"menu_mp_lobby_frame_inner"))inner=&box;
            if(inner && !I_stricmp(material,"menu_mp_tab_frame_inner") &&
               box.y==r.y && box.h==r.h && r.y+r.h==inner->y &&
               inner->x<0 && inner->w>0){
                r.x+=inner->x;
                return;
            }
        }
    }
    // Center the variable-width weapon image between its actual heading
    // and caption. The artwork itself is resolved later by the engine.
    if(it->type!=2 || I_stricmp(menu->window.name,"menu_cr_weapons_favorite_weapon"))return;
    for(int j=2;j+1<menu->itemCount;++j){
        if(menu->items[j]!=it)continue;
        const auto *box=menu->items[j-2], *title=menu->items[j-1], *caption=menu->items[j+1];
        if(!box || box->type!=2 || !title || title->type!=1 || !caption || caption->type!=1)return;
        const auto &b=box->window.rect;
        const auto &t=title->window.rect;
        const auto &c=caption->window.rect;
        if(b.x>0 && b.w>=r.w && b.y<t.y && t.y+t.h<=r.y && r.y+r.h<=c.y &&
           c.y+c.h<=b.y+b.h && t.x==c.x && t.w==c.w)
            r.x=b.x+(b.w-r.w)*.5f;
        return;
    }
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
    if(!I_stricmp(menu->window.name,"menu_playercard_self") ||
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
            const auto &prefix=group[4]->window.rect;
            const auto &rank=group[6]->window.rect;
            const float gap=rank.x-(track.x+track.w);
            if(!(track.w>0 && track.h>0 && prefix.x<track.x && gap>=0 && gap<track.h &&
                rank.w>0 && rank.h>0 && rank.h<=track.h))continue;
            // Match the prefix inset at the other edge. Reserve the native
            // rank cell, one square icon and both gutters in virtual units.
            const float right=2.f*menu->window.rect.x-prefix.x;
            const float width=right-track.x-rank.w-rank.h-2.f*gap;
            if(!(width>track.h))return;
            if(it==group[0] || it==group[1]){
                r.w=width;
            }else if(it==group[2] || it==group[3]){
                const float raw=group[2]->window.rect.w;
                const float fill=raw>0?(raw<track.w?width*(raw/track.w):width):0.f;
                if(it==group[2]){
                    r=track;r.w=fill;
                }else if(r.w>0 && r.w<=width){
                    const float offset=fill-r.w*.5f;
                    r.x=track.x+(offset<=0?0:offset>width-r.w?width-r.w:offset);
                    r.y=track.y+track.h-2.f;
                }
            }else if((it==group[6] || it==group[7]) && it->type==1){
                r.x=track.x+width+gap;
            }else if((it==group[8] || (first+9<menu->itemCount && it==group[9])) &&
                     it->type==2 && it->rectExpData && r.w>0 && r.w<=track.h && r.h>0 && r.h<=track.h){
                r.x=right-r.w;r.y=track.y+(track.h-r.h)*.5f;
            }
            return;
        }
        return;
    }
    // After Action Report uses a centered, fixed track. Its two animated
    // xp_bar items inherit a different origin in the PC fastfiles. Preserve
    // the live width in virtual units; the arrow follows the clamped fill.
    if(!I_stricmp(menu->window.name,"menu_aar_summary")){
        if(it->type!=2)return;
        for(int j=2;j+1<menu->itemCount;++j){
            auto **items=menu->items+j;
            auto xp=[](itemDef_s *m){return m && m->type==2 && m->window.name &&
                !I_stricmp(m->window.name,"xp_bar");};
            if(!xp(items[0]) || !xp(items[1]) ||
               !items[-2] || items[-2]->type!=2 || !items[-1] || items[-1]->type!=2)continue;
            auto track=items[-2]->window.rect;
            if(!(track.w>0 && track.h>0))return;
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
            fill=fill>0?(fill<track.w?fill:track.w):0.f;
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
        const auto fraction=[](float x){return x>0 ? (x<1 ? x : 1.f) : 0.f;};
        switch(slot){
        case 0:case 1:r.x=left;r.y=top;r.w=width;break;
        case 2:r.x=left;r.y=top;r.w=width*fraction(r.w/nativeWidth);break;
        case 3:{
            const float offset=width*fraction(rawFill/nativeWidth)-r.w*.5f;
            r.x=left+(offset<=0?0:offset>width-r.w?width-r.w:offset);
            r.y=top+18;break;
        }
        case 4:case 5:
            r.x=left+6+(slot==5 ? 65.f : 0.f);
            r.y=top;r.w=width;break;
        case 6:case 7:r.x=end+4;r.y=top+2;break;
        case 8:case 9:r.x=end+25;r.y=top+1.5f;break;
        }
        return;
    }
}

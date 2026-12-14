// Reflow the MP pause footer after its animation and expression pass. The
// original bars, text, rank materials and score fraction still come from T5.
static void BO1_PauseFooter(UiContext *dc,itemDef_s *it)
{
    auto *menu=it->parent;
    if(!menu || !menu->window.name || !it->rectExpData ||
       I_stricmp(menu->window.name,"class") || !BO1_Local()) return;
    auto &r=it->window.rect;
    const auto &place=scrPlaceView[dc->contextIndex];
    const float safeWidth=place.virtualViewableMax[0]-place.virtualViewableMin[0];
    if(!(safeWidth>=480.f))return;

    // The background, prefix and scrolling text share one baseline. Keep
    // both versions of the ticker clear of the map, rank and Back button.
    const char *name=it->window.name;
    if(name && (!I_stricmp(name,"tickerBackground") || !I_stricmp(name,"tickerHeaderText") || !I_stricmp(name,"ticker"))) {
        if(r.vertAlign==3)r.y=it->window.rectClient.y+48.f;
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
        const float left=30.f-safeWidth, top=145.f;
        const float end=left+width;
        const float oldX=group[0]->window.rect.x;
        const auto fraction=[](float x){return x>0 ? (x<1 ? x : 1.f) : 0.f;};
        switch(slot){
        case 0:case 1:r.x=left;r.y=top;r.w=width;break;
        case 2:r.x=left;r.y=top;r.w=width*fraction(r.w/nativeWidth);break;
        case 3:r.x=left+width*fraction((r.x+.5f*r.w-oldX)/nativeWidth)-.5f*r.w;r.y=top+18;break;
        case 4:case 5:
            r.x=left+6+(slot==5 ? 65.f : 0.f);
            r.y=top;r.w=width;break;
        case 6:case 7:r.x=end+4;r.y=top+2;break;
        case 8:case 9:r.x=end+25;r.y=top+1.5f;break;
        }
        return;
    }
}

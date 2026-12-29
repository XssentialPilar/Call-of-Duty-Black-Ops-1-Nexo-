// Settings and Controls are separate native menu trees. Never add a
// controller action to the Player category or copy a Gamepad action:
// the PC fastfile already owns Gamepad and its complete navigation script.
static void BO1_PlayerRow(menuDef_t *m)
{
    if(!m || !m->window.name || !m->items || m->itemCount<=0 || m->itemCount>=512)return;
    const char *page=m->window.name;
    const bool controls=!I_stricmp(page,"controls_multi") || !I_stricmp(page,"options_controls_new_pc") ||
        !I_stricmp(page,"options_look") || !I_stricmp(page,"options_move") ||
        !I_stricmp(page,"options_shoot") || !I_stricmp(page,"options_invehicle") ||
        !I_stricmp(page,"options_misc") || !I_stricmp(page,"options_gamepad") || !I_stricmp(page,"options_coop");
    if(!controls){
        if(I_strnicmp(page,"options_",8))return;
        page+=8;
        if(I_stricmp(page,"new_pc") && I_stricmp(page,"graphics") && I_stricmp(page,"sound") &&
           I_stricmp(page,"voice") && I_stricmp(page,"voicechat") && I_stricmp(page,"game") &&
           I_stricmp(page,"multiplayer") && I_stricmp(page,"multi"))return;
    }
    const char *id=controls?"bo1_pad_layout":"bo1_player";
    if(UI_NX_FindItem(m,id,nullptr))return;
    const char *command=controls?"open options_gamepad ;":"open options_game ;";
    int anchor=-1;
    for(int i=0;i<m->itemCount;i++){
        auto *it=m->items[i];
        if(!it || it->type!=3 || !it->typeData.textDef)continue;
        const auto &r=it->window.rectClient;
        if(r.x+r.w>=0 || r.h!=17 || r.w!=170 || r.horzAlign!=2 || r.vertAlign!=2)continue;
        for(auto *ev=it->onEvent;ev;ev=ev->next){
            if(!ev->name || I_stricmp(ev->name,"action"))continue;
            for(auto *s=ev->eventScript;s;s=s->next)
                if(s->action && strstr(s->action,command))anchor=i;
        }
        if(anchor>=0)break;
    }
    if(anchor<0)return;
    auto *source=m->items[anchor];
    const auto &r=source->window.rectClient;
    // The blank slot between Gamepad and Set Default Controls has the
    // same pitch as the existing buttons in both SP and MP.
    const float pitch=r.h+2.f;
    float y=r.y+pitch;
#ifndef KISAK_SP
    if(!controls)y+=pitch; // Multiplayer comes after Game in MP Settings.
#endif
    int insert=anchor+1;
    while(insert<m->itemCount && m->items[insert]){
        const auto &next=m->items[insert]->window.rectClient;
        if(next.x!=r.x || next.w!=r.w || next.y>=y)break;
        ++insert;
    }
    // The private provider is verified once, before either engine starts.
    // With no provider, keep the stock language and the native menu spacing.
    const bool languagePage=!controls && LocalLanguage::enabled();
    const int added=languagePage?2:1;
    auto **items=(itemDef_s**)UI_NX_MenuAlloc(m,(m->itemCount+added)*sizeof(itemDef_s*));
    if(!items)return;
    static GenericEventScript hover{.action="play uin_navigation_over ; setLocalVarInt ui_highlight 0 ; setLocalVarString ui_choicegroup \"\" ;"};
    static GenericEventScript blur{.action="setLocalVarInt ui_highlight 0 ;"};
    static GenericEventHandler leave{"leaveFocus",&blur,nullptr};
    static GenericEventHandler focus{"onFocus",&hover,&leave};
    // BO1_OnlineAction dispatches these actions before the stock script runs.
    static GenericEventScript click{.action="play uin_navigation_click ;"};
    static GenericEventHandler action{"action",&click,&focus};
    auto *button=UI_NX_CloneItem(m,source,id,y-r.y,false);
    if(!button)return;
    button->onEvent=&action;
    button->window.group=nullptr;
    button->window.dynamicFlags[0]=4;
    button->visibleExp={}; button->forecolorAExp={};
    button->dvarTest=button->enableDvar=button->dvar=nullptr;
    button->showBits=0; button->hideBits=~0ULL; button->dvarFlags=0;
    // BO1_DrawPlayerButton supplies the localized text and native highlight.
    button->typeData.textDef->text="";
    button->typeData.textDef->textExpData=nullptr;
    items[insert]=button;
    memcpy(items,m->items,insert*sizeof(*items));
    if(languagePage){
        auto *language=UI_NX_CloneItem(m,button,"bo1_language",pitch,false);
        if(!language)return;
        language->onEvent=&action;
        items[insert+1]=language;
        // Move only the remaining category buttons. Never shift tabs, video
        // options, descriptions or the Back action in either menu tree.
        for(int i=0;i<m->itemCount;++i){
            auto *it=m->items[i];
            if(!it)continue;
            const auto &a=it->window.rectClient;
            if(a.x==r.x && a.w==r.w && a.h==r.h && a.y>=y+pitch && a.y<28)
                UI_NX_MoveItem(it,pitch);
        }
    }
    memcpy(items+insert+added,m->items+insert,(m->itemCount-insert)*sizeof(*items));
    m->items=items;
    m->itemCount+=added;
}

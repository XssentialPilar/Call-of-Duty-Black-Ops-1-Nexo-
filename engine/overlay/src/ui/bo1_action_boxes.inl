// Controller hints for the native compact PC action buttons. Keep the
// mouse rectangle and the game's localized text intact on input changes.
namespace bo1action {
static int shortcut(itemDef_s *item) {
    if (!item || item->type!=3 || item->window.border!=1 || item->window.rotation ||
        item->window.rect.h<12 || item->window.rect.h>29) return 0;
    auto *def=Item_GetTextDef(item);
    const char *s=def?def->text:nullptr;
    if (!s || *s!='@') return 0;
    static constexpr struct Entry { const char *key; int button; } keys[]={
        {"PLATFORM_BACK",K_BUTTON_B},{"MENU_BACK",K_BUTTON_B},
        {"PLATFORM_CANCEL",K_BUTTON_B},{"MENU_CANCEL",K_BUTTON_B},
        {"MENU_CLOSE",K_BUTTON_B},{"PLATFORM_CLOSE",K_BUTTON_B},
        {"PLATFORM_PARTY_INVITE",K_BUTTON_Y},{"PLATFORM_CLEAR_KILLSTREAKS",K_BUTTON_Y},
        {"OPENBLOPS_ZOMBIE_REFRESH",K_BUTTON_X},{"OPENBLOPS_ZOMBIE_JOIN",K_BUTTON_A},
        {"PLATFORM_CONTINUE",K_BUTTON_A},{"MENU_CONTINUE",K_BUTTON_A},
        {"MENU_OK",K_BUTTON_A},{"MENU_APPLY",K_BUTTON_A},{"MENU_ACCEPT",K_BUTTON_A},
        {"PLATFORM_SELECT",K_BUTTON_A},{"MENU_SELECT",K_BUTTON_A}
    };
    for (auto &entry:keys) if (!I_stricmp(s+1,entry.key)) return entry.button;
    return 0;
}

static bool dispatch(int local,UiContext *dc,menuDef_t *menu,int key) {
    if (key!=K_BUTTON_Y && key!=K_BUTTON_X) return false;
    for(int n=0;n<menu->itemCount;++n) {
        auto *it=menu->items[n];
        if (shortcut(it)!=key || !Item_IsVisible(local,dc->contextIndex,it) ||
            ((it->dvarFlags&3) && !Item_EnableShowViaDvar(it,1)) || !Item_DoesEventExist(it,"action")) continue;
        Item_Action(local,dc,it);
        return true;
    }
    return false;
}

struct Group {
    rectDef_s box{};
    Font_s *font{};
    char token[12]{};
    float x{},size{},width{},scale{},gap{};
    bool layout(int context,itemDef_s *item,const char *label=nullptr) {
        const int key=shortcut(item);
        if (!key) return false;
        char raw[]={char(key),0};
        if (bo1pad::translate(raw,token,sizeof token)!=token || !bo1pad::tagged(token+1)) return false;
        auto *def=Item_GetTextDef(item);
        if (!label) label=UI_SafeTranslateString(def->text+1);
        font=Item_GetFont(context,item);
        if (!font || !label || !*label || strchr(label,'^') || strchr(label,1))return false;
        box=*Window_GetRect(&item->window);
        const float pad=box.h*.17f;
        gap=box.h*.135f;
        size=box.h*.70f;
        scale=(std::min)(def->textscale,box.h*.016f);
        width=float(UI_TextWidth(label,0,font,scale));
        const float maxText=(std::max)(66.f,box.w);
        if (width>maxText) {
            scale*=maxText/width;
            width=float(UI_TextWidth(label,0,font,scale));
        }
        const float group=size+gap+width;
        const float extra=(std::max)(0.f,group+pad*2-box.w);
        if (box.horzAlign==3 || (box.horzAlign==2 && box.x>0))box.x-=extra;
        else if (box.horzAlign==2 && fabsf(box.x+box.w*.5f)<3.f)box.x-=extra*.5f;
        box.w+=extra;
        // The centered faction selector shares this baseline with Back in the PC editor.
        if(key==K_BUTTON_B && item->parent && item->parent->window.name &&
            !I_stricmp(item->parent->window.name,"cac_main"))box.x+=box.h*2.f;
        x=box.x+(box.w-group)*.5f;
        return true;
    }
    void paint(int context,char *text,const float *color,int style) {
        const float center=box.y+.5f*box.h;
        const float white[]={1,1,1,color[3]};
        UI_DrawText(&scrPlaceView[context],token,12,font,x,center+size*.50f,
                    box.horzAlign,box.vertAlign,size/46.f,white,0);
        UI_DrawText(&scrPlaceView[context],text,0x7FFFFFFF,font,x+size+gap,center+scale*23.f,
                    box.horzAlign,box.vertAlign,scale,color,style);
    }
};
}

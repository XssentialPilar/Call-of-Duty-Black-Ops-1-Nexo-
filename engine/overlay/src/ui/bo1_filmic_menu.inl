// One native multi backed by the two renderer dvars. OFF retains the last
// quality for the shortcut. Direct INI/console edits are visible immediately.
namespace Bo1FilmUi {
static constexpr const char *mode="r_filmicMotionBlur";
static constexpr const char *quality="r_filmicMotionBlurQuality";
static constexpr const char *strength="r_filmicMotionBlurStrength";
static bool freeKey()
{
    const char *a=Key_GetBinding(0,K_F11,0),*b=Key_GetBinding(0,K_F11,1);
    return (!a || !*a) && (!b || !*b);
}
}

static int BO1_FilmValue(const itemDef_s *item)
{
    if(!item || !item->window.name || strcmp(item->window.name,"bo1_film_mode"))return -1;
    return Dvar_GetInt(Bo1FilmUi::mode)?1+Dvar_GetInt(Bo1FilmUi::quality):0;
}

static void BO1_AaRefresh(menuDef_t *menu,int quality);
static bool BO1_FilmCycle(itemDef_s *item,float value)
{
    using namespace Bo1FilmUi;
    if(BO1_FilmValue(item)<0 || !(value>=0 && value<=3))return false;
    if(value>0)Dvar_SetIntByName(quality,int(value)-1);
    Dvar_SetIntByName(mode,value>0);
    BO1_AaRefresh(item->parent,BO1_AaPreview());
    return true;
}

// Called only on the first physical press, after normal device ownership,
// console, chat, cinematic and key repeat handling in CL_KeyEvent.
bool BO1_FilmicShortcut(bool graphicsMenu)
{
    using namespace Bo1FilmUi;
    if(Display_KeyBindPending() || g_editingField || itemCapture ||
       !freeKey() || !Dvar_FindVar(mode))return false;
    menuDef_t *menu=nullptr;
    if(graphicsMenu){
        auto *dc=&UI_GetInfo(0)->uiDC;
        menu=Menu_GetFocused(dc);
        if(!menu || !menu->window.name || I_stricmp(menu->window.name,"options_graphics") ||
           UI_KeysBypassMenu(0) || Menu_ItemsAreAnimating(0,dc,menu))return false;
        auto *toggle=UI_NX_FindItem(menu,"bo1_film_mode",nullptr);
        if(!toggle || (!Window_HasFocus(0,&toggle->window) &&
           !Item_SetFocus(0,dc,toggle,dc->cursor.x,dc->cursor.y)))return false;
    }
    Dvar_SetIntByName(mode,Dvar_GetInt(mode)?0:1);
    if(menu)BO1_AaRefresh(menu,BO1_AaPreview());
    return true;
}

// All offsets are measured from the retail Anti-Aliasing row. The final
// field-of-view control in MP must stay within its original lower edge.
// Retain a real separator between display, texture and effects groups.
static float BO1_GraphicsOffset(int row,int extra)
{
    static constexpr float stock[]={19,38,57,86,105,124,153,172,191,210,229,248};
    if(!extra)return stock[row];
    const float pitch=extra==1?18.f:extra==2?17.5f:16.f;
    const float gap=extra==1?7.f:extra==2?1.f:3.f;
    return 18.f+float(row+extra)*pitch+float((row>=3)+(row>=6))*gap;
}

static void BO1_GraphicsMove(itemDef_s *item,float y,float h)
{
    auto &w=item->window;
    if(w.rectClient.y!=y)UI_NX_MoveItem(item,y-w.rectClient.y);
    if(w.rectClient.h==h)return;
    w.rect.h=w.rectClient.h=h;
    // Animation rectangles were moved by UI_NX_MoveItem. Keep their hit
    // bounds and focus bands at the same height throughout the animation.
    if(auto *anim=item->animInfo){
        for(int i=0;i<anim->animStateCount;++i)
            if(anim->animStates && anim->animStates[i])anim->animStates[i]->rectClient.h=h;
        anim->currentAnimState.rectClient.h=anim->nextAnimState.rectClient.h=h;
    }
    if(Item_IsTextDefType(item) && item->typeData.textDef)item->typeData.textDef->textRect[0]={};
}

static void BO1_FilmLanguage(multiDef_s *list)
{
    list->dvarList[0]=LocalLanguage::caption("OFF","DESACTIVADO");
    list->dvarList[1]=LocalLanguage::caption("LOW","BAJO");
    list->dvarList[2]=LocalLanguage::caption("MEDIUM","MEDIO");
    list->dvarList[3]=LocalLanguage::caption("HIGH","ALTO");
}

template <class MakeLayer>
static void BO1_AddFilmicRows(menuDef_t *menu,int insert,const itemDef_s *back,
    const itemDef_s *label,const itemDef_s *choice,const itemDef_s *slider,MakeLayer layer)
{
    using namespace Bo1FilmUi;
    if(UI_NX_FindItem(menu,"bo1_film_mode",nullptr))return;
    static GenericEventScript focusScript{.action="play uin_navigation_over ; setLocalVarInt ui_highlight 0 ; setLocalVarString ui_choicegroup \"\" ;"};
    static GenericEventScript leaveScript{.action="setLocalVarInt ui_highlight 0 ;"};
    static GenericEventScript clickScript{.action="play uin_mouse_click_t ;"};
    static GenericEventHandler leave{"leaveFocus",&leaveScript,nullptr};
    static GenericEventHandler focus{"onFocus",&focusScript,&leave};
    static GenericEventHandler click{"action",&clickScript,&focus};
    itemDef_s *added[6]{};
    for(int i=0;i<2;++i){
        const auto *source=i?slider:choice;
        auto *bg=layer(back,i?"bo1_film_strength_bg":"bo1_film_mode_bg",back->window.rectClient);
        auto *caption=layer(label,i?"bo1_film_strength_label":"bo1_film_mode_label",back->window.rectClient);
        auto *input=layer(source,i?"bo1_film_strength":"bo1_film_mode",source->window.rectClient);
        auto *data=(focusItemDef_s*)UI_NX_MenuAlloc(menu,sizeof(focusItemDef_s));
        if(!bg || !caption || !input || !data)return;
        auto *title=caption->typeData.textDef;
        title->textalignx=-10.f;title->textAlignMode=10;
        auto *text=input->typeData.textDef;
        text->textTypeData.focusItemDef=data;
        // Retain each retail control's text origin and list arrow positions.
        text->textalignx=source->typeData.textDef->textalignx;
        text->textaligny=source->typeData.textDef->textaligny;
        text->textAlignMode=source->typeData.textDef->textAlignMode;
        input->dvar=i?strength:mode;
        input->onEvent=&click;
        if(i){
            auto *edit=(editFieldDef_s*)UI_NX_MenuAlloc(menu,sizeof(editFieldDef_s));
            if(!edit)return;
            edit->minVal=0.f;edit->maxVal=2.f;edit->defVal=1.f;edit->range=2.f;
            data->focusTypeData.editField=edit;
        }else{
            auto *list=(multiDef_s*)UI_NX_MenuAlloc(menu,sizeof(multiDef_s));
            if(!list)return;
            data->focusTypeData.multi=list;
            list->count=4;
            for(int j=0;j<4;++j)list->dvarValue[j]=float(j);
            BO1_FilmLanguage(list);
        }
        added[3*i]=bg;added[3*i+1]=caption;added[3*i+2]=input;
    }
    const int count=int(ARRAY_COUNT(added));
    auto **items=(itemDef_s**)UI_NX_MenuAlloc(menu,(menu->itemCount+count)*sizeof(itemDef_s*));
    if(!items)return;
    // Follow the same order on screen and on the D-pad, including when
    // the conditional SMAA sharpness or motion strength slider disappears.
    memcpy(items,menu->items,insert*sizeof(itemDef_s*));
    memcpy(items+insert,added,sizeof(added));
    memcpy(items+insert+count,menu->items+insert,(menu->itemCount-insert)*sizeof(itemDef_s*));
    menu->items=items;menu->itemCount+=count;
}

static bool BO1_FilmHidden(const itemDef_s *item)
{
    using namespace Bo1FilmUi;
    const char *part=item->window.name+9;
    const bool master=!strncmp(part,"mode",4);
    if(!master && !Dvar_GetInt(mode))return true;
    if(item->type==0){
        auto *menu=item->parent;
        auto *control=UI_NX_FindItem(menu,master?"bo1_film_mode":"bo1_film_strength",nullptr);
        auto *title=UI_NX_FindItem(menu,master?"bo1_film_mode_label":"bo1_film_strength_label",nullptr);
        if(!control || !title)return true;
        const bool white=Window_HasFocus(0,&control->window);
        auto *band=UI_NX_FindItem(menu,item->window.name,nullptr);
        if(!band)return true;
        auto *bg=band->window.backColor,*fg=title->window.foreColor;
        bg[0]=bg[1]=bg[2]=white?1.f:0.f;
        bg[3]=white?1.f:.36f;
        fg[0]=fg[1]=fg[2]=white?0.f:1.f;
    }else if(item->type==1){
        auto *text=item->typeData.textDef;
        if(master){
            const char *name=LocalLanguage::caption("MOTION BLUR","DESENFOQUE");
            if(text->text!=name){text->text=name;text->textRect[0]={};}
        }else if(!strcmp(part,"strength_label")){
            static char caption[128];
            const int percent=int(Dvar_GetFloat(strength)*100.+.5);
            snprintf(caption,sizeof(caption),"%s  %d%%",LocalLanguage::caption("BLUR STRENGTH","INTENSIDAD"),percent);
            text->text=caption;text->textRect[0]={};
        }
    }
    return false;
}

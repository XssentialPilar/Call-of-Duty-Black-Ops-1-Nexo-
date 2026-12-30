// The retail fastfile has two mutually exclusive sample lists (with and
// without 16x) and an in-game read-only value. Preserve their visibility
// expressions, actions, hit targets and stock Off/MSAA ordering.
static bool BO1_AaRow(const itemDef_s *item)
{
    return item && item->type==10 && item->dvar && !I_stricmp(item->dvar,"ui_r_aasamples") &&
        item->parent && item->parent->window.name &&
        !I_stricmp(item->parent->window.name,"options_graphics");
}

// The native quality selector and both help strings use the same catalog.
static Bo1SmaaUi::Copy BO1_AaCopy(int quality,int available)
{
    auto &base=Bo1SmaaUi::description(quality,available,false);
    auto &es=Bo1SmaaUi::description(quality,available,true);
    return {LocalLanguage::caption(base.label,es.label), LocalLanguage::caption(base.impact,es.impact),
            LocalLanguage::caption(base.help,es.help)};
}

// Negative IDs exist only in the menu list. Keep ui_r_aaSamples legal even
// while the original graphics scripts compare, copy or discard the preview.
static int BO1_AaPreview()
{
    return Dvar_GetInt("ui_r_aasamples")==1 ?
        Bo1SmaaUi::effective(Dvar_GetInt("ui_smaa"),Dvar_GetInt("r_smaaMax")) : 0;
}

#include "bo1_filmic_menu.inl"

static bool BO1_AaCycle(itemDef_s *item,float value)
{
    if(BO1_FilmCycle(item,value))return true;
    if(!BO1_AaRow(item) || !UI_NX_FindItem(item->parent,"bo1_smaa_slider",nullptr))return false;
    const int aaSamples=value<0 ? 1 : int(value);
    Dvar_SetFromStringByName(item->dvar,va("%d",aaSamples));
    Dvar_SetIntByName("ui_smaa",value<0 ? -int(value) : 0);
    return true;
}

static void BO1_AaRefresh(menuDef_t *menu,int quality)
{
    using namespace Bo1SmaaUi;
    auto *aa=UI_NX_FindItemByDvar(menu,"ui_r_aasamples");
    auto *aspect=UI_NX_FindItemByDvar(menu,"ui_r_aspectratio");
    if(!aa || !aspect)return;
    const auto &base=aa->window.rectClient;
    // Infer previous geometry from the native aspect control. This is
    // instance-local and survives overlaid menus and video restarts.
    const float gap=aspect->window.rectClient.y-base.y;
    const int before=gap>59.f?3:gap>45.f?2:gap>26.f?1:0;
    const bool sharp=temporal(quality);
    const bool film=UI_NX_FindItem(menu,"bo1_film_mode",nullptr)!=nullptr;
    const int extra=int(sharp)+(film?1+int(Dvar_GetInt(Bo1FilmUi::mode)!=0):0);
    const float pitch=extra==1?18.f:extra==2?17.5f:16.f;
    const float height=pitch-1.f;
    const int cap=limit(Dvar_GetInt("r_smaaMax"));
    for(int i=0;i<menu->itemCount;++i){
        auto *row=menu->items[i];
        if(!row)continue;
        if(BO1_AaRow(row)){
            auto *values=row->typeData.textDef->textTypeData.focusItemDef->focusTypeData.multi;
            if(!values || values->count<0 || values->count>32)continue;
            while(values->count && values->dvarValue[values->count-1]<0)--values->count;
            for(int q=1;q<=cap && values->count<32;++q){
                const int slot=values->count++;
                values->dvarValue[slot]=-float(q);
                values->dvarList[slot]=BO1_AaCopy(q,cap).label;
            }
        }
        const char *name=row->window.name;
        if(name && !strncmp(name,"bo1_smaa_",9)){
            if(!strcmp(name,"bo1_smaa_track") || !strcmp(name,"bo1_smaa_caption") ||
               !strcmp(name,"bo1_smaa_slider"))BO1_GraphicsMove(row,base.y+18.f,height);
            continue;
        }
        if(name && !strncmp(name,"bo1_film_",9)){
            if(!strcmp(name,"bo1_film_mode"))
                BO1_FilmLanguage(row->typeData.textDef->textTypeData.focusItemDef->focusTypeData.multi);
            const int line=int(sharp)+int(!strncmp(name+9,"strength",8));
            BO1_GraphicsMove(row,base.y+18.f+line*pitch,height);
            continue;
        }
        if(before==extra || row->rectExpData)continue;
        const auto &r=row->window.rectClient;
        if(r.x<base.x || r.h<15.f || r.h>17.f ||
           r.horzAlign!=base.horzAlign || r.vertAlign!=base.vertAlign)continue;
        // Move every layer of a stock control, including the inactive list
        // and the alternate values offset by one unit in the in-game menu.
        for(int n=0;n<12;++n){
            const float from=BO1_GraphicsOffset(n,before);
            const float dy=r.y-base.y-from;
            if(dy<-1.f || dy>1.f)continue;
            BO1_GraphicsMove(row,base.y+BO1_GraphicsOffset(n,extra)+dy,height);
            break;
        }
    }
}


// Graphics lists contain pointers, not lookup keys. Rebind every copy,
// including the inactive 16x variant and the in-game read-only selector.
// Avoid moving controls, changing dvars or resetting focus on a text change.
bool BO1_ChooseMenuLanguage(LocalLanguage::Kind kind, int index)
{
    if(!LocalLanguage::choose(kind,index))return false;
    if(kind!=LocalLanguage::Game)return true;
    auto *dc=&UI_GetInfo(0)->uiDC;
    for(int i=0;i<dc->menuCount;++i){
        auto *page=dc->Menus[i];
        if(!page || !page->window.name || I_stricmp(page->window.name,"options_graphics"))continue;
        for(int j=0;j<page->itemCount;++j){
            auto *row=page->items[j];
            if(!row || row->dataType!=10 || !row->typeData.textDef ||
               !row->typeData.textDef->textTypeData.focusItemDef)continue;
            const bool aa=BO1_AaRow(row);
            const bool film=row->window.name && !strcmp(row->window.name,"bo1_film_mode");
            if(!aa && !film)continue;
            auto *list=Item_GetMultiDef(row);
            if(!list || list->strDef || list->count<=0 || list->count>32)continue;
            if(film && list->count==4)BO1_FilmLanguage(list);
            if(aa){
                for(int k=0;k<list->count;++k){
                    const float q=-list->dvarValue[k];
                    if(q>=1.f && q<=4.f && q==int(q))
                        list->dvarList[k]=BO1_AaCopy(int(q),4).label;
                }
            }
            row->typeData.textDef->textRect[0]={};
        }
    }
    return true;
}

static void BO1_SmaaMenu(menuDef_t *menu)
{
    if(!menu || !menu->window.name || I_stricmp(menu->window.name,"options_graphics") ||
       UI_NX_FindItem(menu,"bo1_smaa_slider",nullptr))return;
    auto *choice=UI_NX_FindItemByDvar(menu,"ui_r_aasamples");
    auto *slider=UI_NX_FindItemByDvar(menu,"r_gamma");
    auto *aspect=UI_NX_FindItemByDvar(menu,"ui_r_aspectratio");
    if(!choice || choice->type!=10 || !aspect || !slider || slider->type!=8 ||
       !slider->typeData.textDef)return;
    int pivot=0,insert=0;
    for(int i=0;i<menu->itemCount;++i){
        auto *it=menu->items[i];
        if(it==choice)pivot=i;
        if(!BO1_AaRow(it))continue;
        auto *text=it->typeData.textDef;
        auto *focus=text?text->textTypeData.focusItemDef:nullptr;
        auto *list=focus?focus->focusTypeData.multi:nullptr;
        if(!list || list->strDef || list->count<1 || list->count+4>int(ARRAY_COUNT(list->dvarValue)) ||
           list->dvarValue[0]!=1)return;
        if(it->window.name)insert=i+1;
    }
    if(pivot<4 || insert<=pivot)return;
    auto *back=menu->items[pivot-4],*label=menu->items[pivot-2];
    if(!back || back->type!=0 || !label || label->type!=1 || !label->typeData.textDef)return;
    const auto &base=back->window.rectClient;
    if(base.h!=17.f || aspect->window.rectClient.y!=base.y+19.f)return;
    const rectDef_s *column=nullptr;
    for(int i=0;i<pivot;++i){
        const auto *it=menu->items[i];
        if(!it || it->rectExpData)continue;
        const auto &r=it->window.rectClient;
        if(r.x+r.w>base.x || r.w!=base.w || r.h!=base.h ||
           r.horzAlign!=base.horzAlign || r.vertAlign!=base.vertAlign)continue;
        if(!column || r.y>column->y)column=&r;
    }
    if(!column || column->w<166.f)return;
    static GenericEventScript focusScript{.action="play uin_navigation_over ; setLocalVarInt ui_highlight 0 ; setLocalVarString ui_choicegroup \"\" ;"};
    static GenericEventScript leaveScript{.action="setLocalVarInt ui_highlight 0 ;"};
    static GenericEventScript actionScript{.action="play uin_navigation_click ; setLocalVarBool ui_showApply 1 ;"};
    static GenericEventHandler blur{"leaveFocus",&leaveScript,nullptr};
    static GenericEventHandler focus{"onFocus",&focusScript,&blur};
    static GenericEventHandler action{"action",&actionScript,&focus};
    auto *edit=(editFieldDef_s*)UI_NX_MenuAlloc(menu,sizeof(editFieldDef_s));
    auto *sliderFocus=(focusItemDef_s*)UI_NX_MenuAlloc(menu,sizeof(focusItemDef_s));
    if(!edit || !sliderFocus)return;
    edit->minVal=0.f;edit->maxVal=1.f;edit->defVal=.25f;edit->range=1.f;
    sliderFocus->focusTypeData.editField=edit;
    auto layer=[&](const itemDef_s *source,const char *name,rectDef_s r){
        auto *copy=UI_NX_CloneItem(menu,source,name,0,false);
        if(!copy)return copy;
        auto &window=copy->window;
        window.rect=window.rectClient=r;
        window.dynamicFlags[0]=4;window.group=nullptr;
        copy->visibleExp={};copy->forecolorAExp={};
        copy->hideBits=~0ULL;copy->showBits=0;copy->dvarFlags=0;
        copy->dvarTest=nullptr;copy->enableDvar=nullptr;copy->dvar=nullptr;
        if(source==back){
            window.style=1;window.border=0;window.background=nullptr;
            window.backColor[0]=window.backColor[1]=window.backColor[2]=0.f;
            window.backColor[3]=.36f;
        }else{
            auto *text=copy->typeData.textDef;
            text->text=nullptr;text->textExpData=nullptr;text->textRect[0]={};
            text->textalignx=5.f;text->textaligny=0.f;text->textAlignMode=8;
            text->textTypeData.focusItemDef=nullptr;
        }
        return copy;
    };
    auto line=base;line.y+=19.f;
    auto control=slider->window.rectClient;control.y=line.y;
    auto info=*column;info.y+=info.h+24.f;
    auto *impact=layer(label,"bo1_smaa_impact",info);
    info.y+=19.f;info.w-=10.f;info.h=slider->window.rectClient.y-info.y;
    auto *help=layer(label,"bo1_smaa_help",info);
    auto *caption=layer(label,"bo1_smaa_caption",line);
    auto *sharp=layer(slider,"bo1_smaa_slider",control);
    itemDef_s *added[]={impact,help,layer(back,"bo1_smaa_track",line),caption,sharp};
    for(auto *it:added)if(!it)return;
    impact->typeData.textDef->textscale=.275f;
    auto *color=impact->window.foreColor;
    color[0]=1.f;color[1]=.65f;color[2]=.1f;color[3]=1.f;
    help->window.staticFlags|=0x800000;
    help->typeData.textDef->textscale=.265f;
    help->typeData.textDef->textAlignMode=4;
    auto *title=caption->typeData.textDef;
    title->textalignx=-10.f;title->textAlignMode=10;
    sharp->dvar="ui_smaaSharpness";sharp->onEvent=&action;
    sharp->typeData.textDef->textalignx=slider->typeData.textDef->textalignx;
    sharp->typeData.textDef->textTypeData.focusItemDef=sliderFocus;
    const int count=int(ARRAY_COUNT(added));
    auto **items=(itemDef_s**)UI_NX_MenuAlloc(menu,(menu->itemCount+count)*sizeof(itemDef_s*));
    if(!items)return;
    memcpy(items,menu->items,insert*sizeof(itemDef_s*));
    memcpy(items+insert,added,sizeof(added));
    memcpy(items+insert+count,menu->items+insert,(menu->itemCount-insert)*sizeof(itemDef_s*));
    menu->items=items;
    menu->itemCount+=count;
    BO1_AddFilmicRows(menu,insert+count,back,label,choice,slider,layer);
    BO1_AaRefresh(menu,BO1_AaPreview());
}

static bool BO1_SmaaHidden(const itemDef_s *item)
{
    using namespace Bo1SmaaUi;
    const int mode=BO1_AaPreview();
    const char *part=item->window.name+9;
    if(!strcmp(part,"impact"))BO1_AaRefresh(item->parent,mode);
    // Both effects use the same native help area. Only override its text
    // while one of the two live motion controls actually owns focus.
    if(!strcmp(part,"impact") || !strcmp(part,"help")){
        auto *list=UI_NX_FindItem(item->parent,"bo1_film_mode",nullptr);
        auto *slider=UI_NX_FindItem(item->parent,"bo1_film_strength",nullptr);
        const bool amount=slider && Window_HasFocus(0,&slider->window) && Dvar_GetInt(Bo1FilmUi::mode);
        if(amount || (list && Window_HasFocus(0,&list->window))){
            const char *line;
            if(!strcmp(part,"impact")){
                line=amount?(LocalLanguage::caption("BLUR STRENGTH","INTENSIDAD")):(LocalLanguage::caption("MOTION BLUR","DESENFOQUE"));
            }else if(amount){
                line=LocalLanguage::caption("Adjusts the blur during camera turns. The default is 100%. Lower it to keep targets clearer.","Ajusta la estela al girar la c\xE1mara. El nivel normal es 100%. B\xE1jalo para ver los objetivos con mayor claridad.");
            }else{
                line=LocalLanguage::caption("Softens camera motion while keeping the crosshair sharp. Higher quality uses more samples per pixel.","Suaviza el movimiento de la c\xE1mara y conserva la mira n\xEDtida. Una calidad mayor usa m\xE1s muestras por p\xEDxel.");
            }
            auto *text=item->typeData.textDef;
            if(text->text!=line){text->text=line;text->textRect[0]={};}
            return false;
        }
    }
    if(!mode)return true;
    if(!strcmp(part,"slider"))return !temporal(mode);
    if(!strcmp(part,"track")){
        if(!temporal(mode))return true;
        auto *menu=item->parent;
        auto *band=UI_NX_FindItem(menu,"bo1_smaa_track",nullptr);
        auto *control=UI_NX_FindItem(menu,"bo1_smaa_slider",nullptr);
        auto *label=UI_NX_FindItem(menu,"bo1_smaa_caption",nullptr);
        if(!band || !control || !label)return true;
        const bool white=Window_HasFocus(0,&control->window);
        auto *bg=band->window.backColor;
        bg[0]=bg[1]=bg[2]=white?1.f:0.f;
        bg[3]=white?1.f:.36f;
        auto *fg=label->window.foreColor;
        fg[0]=fg[1]=fg[2]=white?0.f:1.f;
        return false;
    }
    auto *text=item->typeData.textDef;
    const auto &copy=BO1_AaCopy(mode,4);
    const char *value=text->text;
    if(!strcmp(part,"caption")){
        if(!temporal(mode))return true;
        static char caption[128];
        const int percent=int(Dvar_GetFloat("ui_smaaSharpness")*100.+.5);
        snprintf(caption,sizeof(caption),"%s  %d%%",LocalLanguage::caption("SHARPNESS","NITIDEZ"),percent);
        text->textRect[0]={};value=caption;
    }else if(!strcmp(part,"impact"))value=copy.impact;
    else if(!strcmp(part,"help"))value=copy.help;
    if(text->text!=value){text->text=value;text->textRect[0]={};}
    return false;
}

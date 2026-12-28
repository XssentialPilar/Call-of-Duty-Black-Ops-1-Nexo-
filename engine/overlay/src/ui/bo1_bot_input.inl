// Route only the T5 bot selector. Decorative labels and highlight layers
// must never become the target of an edit. Use the engine's own rectangles,
// values, navigation events and clicks, including the native arrow boxes.
#ifdef KISAK_MP
static bool NexoBotKey(int local,UiContext *dc,menuDef_t *menu,int key,int down)
{
    if(!UI_IsCustomBotMenu(menu) || Menu_GetFocused(dc)!=menu)return false;
    const bool pointer=key==K_MOUSE1 || key==K_MOUSE2;
    const bool prev=key==K_UPARROW || key==K_APAD_UP || key==K_DPAD_UP;
    const bool next=key==K_DOWNARROW || key==K_APAD_DOWN || key==K_DPAD_DOWN;
    const bool less=key==K_LEFTARROW || key==K_DPAD_LEFT || key==K_APAD_LEFT || key==K_MWHEELDOWN;
    const bool more=key==K_RIGHTARROW || key==K_DPAD_RIGHT || key==K_APAD_RIGHT || key==K_MWHEELUP;
    const bool pick=key==K_ENTER || key==K_KP_ENTER || key==K_BUTTON_A;
    if(!pointer && !prev && !next && !less && !more && !pick)return false;
    if(!down || (down>1 && (pick || pointer)))return true;
    itemDef_s *rows[4]={};
    const int ctx=dc->contextIndex;
    int n=0,focused=-1,hit=-1;
    for(int j=0;j<menu->itemCount && n<4;j++){
        auto *it=menu->items[j];
        if(!it || it->type!=10 || !it->dvar || !Item_IsVisible(local,ctx,it))continue;
        if(Window_HasFocus(ctx,&it->window))focused=n;
        if(dc->isCursorVisible && Rect_ContainsPoint(ctx,Window_GetRect(&it->window),
                dc->cursor.x,dc->cursor.y))hit=n;
        rows[n++]=it;
    }
    if(!n)return false;
    if(pointer && hit<0)return false; // Leave the stock Back control alone.
    int index=focused<0?0:focused;
    if(pointer || ((key==K_MWHEELUP || key==K_MWHEELDOWN) && hit>=0))index=hit;
    else if(prev || next)index=focused<0?(prev?n-1:0):(index+(prev?n-1:1))%n;
    auto *it=rows[index];
    if(index!=focused)Item_SetFocus(local,dc,it,it->window.rect.x,it->window.rect.y);
    if(prev || next)return true;
    bool minus=less || key==K_MOUSE2;
    if(key==K_MOUSE1){
        const auto &value=it->typeData.textDef->textRect[ctx];
        auto arrow=*Window_GetRect(&it->window);
        arrow.x=value.x-value.h-3.f;arrow.w=value.h+3.f;
        minus=value.h>0 && Rect_ContainsPoint(ctx,&arrow,dc->cursor.x,dc->cursor.y);
    }
    auto *values=Item_GetMultiDef(it);
    if(values && values->count>1 && values->count<=32){
        const int current=Item_Multi_FindDvarByValue(it);
        const int target=(current+(minus?values->count-1:1))%values->count;
        if(values->strDef)Dvar_SetStringByName(it->dvar,const_cast<char *>(values->dvarStr[target]));
        else Dvar_SetIntByName(it->dvar,int(values->dvarValue[target]));
        Item_Action(local,dc,it);
    }
    return true;
}
#endif

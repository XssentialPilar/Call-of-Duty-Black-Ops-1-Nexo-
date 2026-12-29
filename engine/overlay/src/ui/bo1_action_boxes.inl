// Compact native PC actions. Text, button glyphs, frame, hover and mouse
// clicks all consume the same window rect. rectClient remains the authoring
// geometry and is the starting point for every language / device change.
#include "bo1_action_row.h"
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

static bool compact(itemDef_s *item) {
    if(!item || item->type!=3 || item->window.border!=1 || item->window.rotation ||
       item->window.rect.h<12 || item->window.rect.h>29 || item->window.rect.w<=0 ||
       (item->window.staticFlags&0x800000))return false;
    auto *def=Item_GetTextDef(item);
    return def && def->text && def->text[0] && def->textscale>0 && !def->textExpData;
}
struct Group {
    rectDef_s box{};
    Font_s *font{};
    char token[12]{};
    float x{},size{},width{},scale{},gap{},pad{};
    bool layout(int context,itemDef_s *item,const char *label=nullptr,bool fitting=true) {
        if (!compact(item))return false;
        auto *def=Item_GetTextDef(item);
        if(!label){
            label=*def->text=='@'?UI_SafeTranslateString(def->text+1):def->text;
            label=LocalLanguage::menu(label);
        }
        font=Item_GetFont(context,item);
        if (!font || !label || !*label || strchr(label,'\n') || strchr(label,1))return false;
        box=*Window_GetRect(&item->window);
        pad=(std::max)(4.f+item->window.borderSize,box.h*.28f);
        const int key=shortcut(item);
        if(key){
            char raw[]={char(key),0};
            if (bo1pad::translate(raw,token,sizeof token)==token && bo1pad::tagged(token+1)){
                gap=box.h*.135f;
                size=box.h*.70f;
            }
        }
        scale=(std::min)(def->textscale,box.h*.020f);
        width=float(UI_TextWidth(label,0,font,scale));
        if(!std::isfinite(width) || width<=0)return false;
        if(fitting){
            static const bool diagnostic=std::getenv("NEXO_QA_LAYOUT")!=nullptr;
            if(diagnostic && strstr(def->text,"BACK")){
                static unsigned logged=0;
                if(logged++<80)BO1_Trace(va("Paint action %s %s exp=%d rect=%.2f %.2f %.2f %.2f measured=%.2f pad=%.2f",
                    item->parent && item->parent->window.name?item->parent->window.name:"-",def->text,!!item->rectExpData,
                    box.x,box.y,box.w,box.h,width,pad));
            }
            const float maxText=box.w-pad*2-gap-size;
            if(maxText<1.f)return false;
            for(int i=0;i<3 && width>maxText;++i){
                scale*=maxText/width*.995f;
                width=float(UI_TextWidth(label,0,font,scale));
            }
        }
        x=box.x+(box.w-(size+gap+width))*.5f;
        return true;
    }
    void paint(int context,char *text,const float *color,int style) {
        const float center=box.y+.5f*box.h;
        if(size>0){
            const float white[]={1,1,1,color[3]};
            UI_DrawText(&scrPlaceView[context],token,12,font,x,center+size*.50f,
                        box.horzAlign,box.vertAlign,size/46.f,white,0);
        }
        UI_DrawText(&scrPlaceView[context],text,0x7FFFFFFF,font,x+size+gap,center+scale*23.f,
                    box.horzAlign,box.vertAlign,scale,color,style);
    }
};
struct Button {
    itemDef_s *item;
    float y,bottom,pixelScale;
    NexoActionRow::Cell rect;
};
// Pre-layout all visible buttons as rows. Convert into the same pixel space
// before comparing a left-anchored action with a right-anchored neighbour.
// A nested menu, a disabled animation or a skipped action must keep
// evaluating the engine's expressions. Only suppress the second evaluation
// for rectangles resolved successfully by this exact paint call.
struct Frame {
    static constexpr int cap=64;
    itemDef_s *placed[cap];
    int used=0;
    Frame *previous;
    static Frame *&active(){static thread_local Frame *scope=nullptr;return scope;}
    Frame():previous(active()){active()=this;}
    ~Frame(){active()=previous;}
    static bool contains(itemDef_s *item){
        auto *p=active();
        if(p && item && item->type==3 && item->window.border==1)
            for(int j=0;j<p->used;++j)if(p->placed[j]==item)return true;
        return false;
    }
};
static void arrange(int local,UiContext *dc,menuDef_t *menu,Frame &resolved) {
    if(!menu || !menu->items || menu->itemCount<1)return;
    const int context=dc->contextIndex;
    const auto &place=scrPlaceView[context];
    if(!(place.scaleVirtualToReal[0]>0) || !(place.realViewportSize[0]>0))return;
    const float inset=4.f*place.scaleVirtualToReal[0];
    const float start=place.realViewportBase[0]+place.realViewableMin[0]+inset;
    const float end=place.realViewportBase[0]+place.realViewableMax[0]-inset;
    if(!(end>start))return;
    constexpr int cap=Frame::cap;
    Button buttons[cap];int n=0;
    const auto &frame=menu->window.rect;
    const float border=menu->window.border?menu->window.borderSize:0.f;
    for(int j=0;j<menu->itemCount && n<cap;++j){
        auto *it=menu->items[j];
        if(!compact(it) || (it->animInfo && it->animInfo->animating) ||
           !Item_IsVisible(local,context,it))continue;
        // Rebuild from the original width rather than an earlier translation.
        Item_SetScreenCoords(context,it,frame.x+border,frame.y+border,frame.horzAlign,frame.vertAlign);
        // Button bars may have expressions for horizontal anchoring or
        // label width. Resolve those before distributing the row.
        if(auto *r=it->rectExpData){
            auto &area=it->window.rect;
            if(r->rectXExp.filename)area.x=GetExpressionFloat(local,it,&r->rectXExp)+frame.x;
            if(r->rectYExp.filename)area.y=GetExpressionFloat(local,it,&r->rectYExp)+frame.y;
            if(r->rectWExp.filename)area.w=GetExpressionFloat(local,it,&r->rectWExp);
            if(r->rectHExp.filename)area.h=GetExpressionFloat(local,it,&r->rectHExp);
        }
        Group g;
        if(!g.layout(context,it,nullptr,false))continue;
        auto r=g.box;
        ScrPlace_ApplyRect(&place,&r.x,&r.y,&r.w,&r.h,r.horzAlign,r.vertAlign);
        if(!(r.w>0 && r.h>0 && g.box.w>0) || !std::isfinite(r.x+r.y+r.w+r.h))continue;
        const float s=r.w/g.box.w;
        const float fixed=(2*g.pad+g.size+g.gap)*s;
        const float mid=r.x+r.w*.5f-.5f*(start+end);
        const float pivot=fabsf(mid)<r.h*.7f?.5f:(mid>0?1.f:0.f);
        buttons[n++]={it,r.y,r.y+r.h,s,{r.x,r.w,fixed+(g.width+1.f)*s,fixed,pivot}};
    }
    if(!n)return;
    std::sort(buttons,buttons+n,[](const Button &a,const Button &b){return a.y<b.y;});
    for(int first=0;first<n;){
        int last=first+1;
        float bottom=buttons[first].bottom;
        while(last<n && buttons[last].y<bottom-.1f){
            bottom=(std::max)(bottom,buttons[last].bottom);++last;
        }
        std::sort(buttons+first,buttons+last,[](const Button &a,const Button &b){
            return a.rect.origin+a.rect.width*.5f<b.rect.origin+b.rect.width*.5f;
        });
        NexoActionRow::Cell row[cap];
        for(int j=first;j<last;++j)row[j-first]=buttons[j].rect;
        if(NexoActionRow::solve(row,last-first,start,end,inset)){
            for(int j=first;j<last;++j){
                auto &b=buttons[j];
                auto &r=b.item->window.rect;
                const auto &c=row[j-first];
                r.x+=(c.left-c.origin)/b.pixelScale;
                r.w=c.length/b.pixelScale;
                resolved.placed[resolved.used++]=b.item;
                static const bool diagnostic=std::getenv("NEXO_QA_LAYOUT")!=nullptr;
                if(diagnostic && strstr(Item_GetTextDef(b.item)->text,"BACK")){
                    static unsigned logged=0;
                    if(logged++<80)BO1_Trace(va("Action row %s %s exp=%d h=%d original=%.2f desired=%.2f x=%.2f w=%.2f top=%.2f",
                        menu->window.name?menu->window.name:"-",Item_GetTextDef(b.item)->text,
                        !!b.item->rectExpData,r.horzAlign,c.width,c.desired,r.x,r.w,r.y));
                }
            }
        }
        first=last;
    }
}
}

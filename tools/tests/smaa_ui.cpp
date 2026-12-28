// C++20 standalone test of the Graphics menu extensions without a renderer.
#ifdef NDEBUG
#error Tests require assertions
#endif
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "../../engine/overlay/src/ui/bo1_smaa_ui.h"

namespace {
#define ARRAY_COUNT(a) (sizeof(a)/sizeof((a)[0]))
struct rectDef_s {float x,y,w,h; int horzAlign,vertAlign;};
struct Window {
    const char *name,*group;
    rectDef_s rect,rectClient;
    int dynamicFlags[1],staticFlags,style,border;
    float foreColor[4],backColor[4];
    void *background;
};
struct GenericEventScript{const char *action;};
struct GenericEventHandler{const char *name;GenericEventScript *eventScript;GenericEventHandler *next;};
struct multiDef_s{const char *dvarList[32];float dvarValue[32];int count,actionOnEnterPressOnly,strDef;};
struct editFieldDef_s{float minVal,maxVal,defVal,range;};
struct focusItemDef_s{struct {multiDef_s *multi;editFieldDef_s *editField;} focusTypeData;};
struct Text {
    const char *text;
    void *textExpData;
    rectDef_s textRect[1];
    float textalignx,textaligny,textscale;
    int textAlignMode;
    struct {focusItemDef_s *focusItemDef;} textTypeData;
};
struct menuDef_t;
struct AnimState {rectDef_s rectClient;};
struct Anim {int animStateCount;AnimState **animStates,currentAnimState,nextAnimState;};
struct itemDef_s {
    Anim *animInfo;
    menuDef_t *parent;
    Window window;
    int type,dvarFlags;
    unsigned long long hideBits,showBits;
    const char *dvar,*dvarTest,*enableDvar;
    void *rectExpData,*visibleExp,*forecolorAExp;
    struct {Text *textDef;} typeData;
    GenericEventHandler *onEvent;
};
struct menuDef_t {Window window;int itemCount;itemDef_s **items;};
static std::vector<void*> arena;
static void *UI_NX_MenuAlloc(menuDef_t*,size_t size){
    auto *p=std::calloc(1,size);assert(p);arena.push_back(p);return p;
}
static int I_stricmp(const char *a,const char *b){return std::strcmp(a,b);}
static itemDef_s *UI_NX_FindItem(menuDef_t *m,const char *key,int*){
    for(int i=0;i<m->itemCount;++i)if(auto *n=m->items[i]->window.name;n && !I_stricmp(n,key))return m->items[i];
    return nullptr;
}
static bool Window_HasFocus(int,const Window *w){return (w->dynamicFlags[0]&2)!=0;}
static itemDef_s *UI_NX_FindItemByDvar(menuDef_t *m,const char *key){
    for(int i=0;i<m->itemCount;++i)if(auto *d=m->items[i]->dvar;d && !I_stricmp(d,key))return m->items[i];
    return nullptr;
}
static itemDef_s *UI_NX_CloneItem(menuDef_t *m,const itemDef_s *item,const char *name,float,bool){
    auto *copy=(itemDef_s*)UI_NX_MenuAlloc(m,sizeof(itemDef_s));
    *copy=*item;copy->parent=m;
    copy->window.name=name;
    if(item->typeData.textDef){
        auto *text=(Text*)UI_NX_MenuAlloc(m,sizeof(Text));*text=*item->typeData.textDef;
        copy->typeData.textDef=text;
    }
    return copy;
}
static int maxQuality,smaa,samples,language;
static constexpr int LANGUAGE_SPANISH=6;
static bool forceEnglish;
static bool Dvar_GetBool(const char *key){assert(!strcmp(key,"loc_forceEnglish"));return forceEnglish;}
static void UI_NX_MoveItem(itemDef_s *it,float dy){
    it->window.rectClient.y+=dy;it->window.rect.y+=dy;
}
struct UiContext { struct {float x,y;} cursor; menuDef_t *menu; };
static struct {UiContext uiDC;} testInfo{};
static int filmMode,filmQuality=1;
static bool Item_IsTextDefType(const itemDef_s *it){return it->type!=0;}
static constexpr int K_F11=177;
static const char *bindings[2]{};
static bool bindingCapture,g_editingField,itemCapture,bypassing,animating;
static const char *Key_GetBinding(int player,int key,int index){
    assert(player==0 && key==K_F11 && index>=0 && index<2);return bindings[index];
}
static bool Display_KeyBindPending(){return bindingCapture;}
static bool UI_KeysBypassMenu(int){return bypassing;}
static bool Menu_ItemsAreAnimating(int,UiContext*,menuDef_t*){return animating;}
static auto *UI_GetInfo(int){return &testInfo;}
static menuDef_t *Menu_GetFocused(UiContext *dc){return dc->menu;}
static bool Item_SetFocus(int,UiContext *dc,itemDef_s *target,float,float){
    for(int i=0;i<dc->menu->itemCount;++i)dc->menu->items[i]->window.dynamicFlags[0]&=~2;
    target->window.dynamicFlags[0]|=2;return true;
}
static bool Dvar_FindVar(const char *key){return !strcmp(key,"r_filmicMotionBlur");}
static double Dvar_GetFloat(const char *key){
    if(!strcmp(key,"r_filmicMotionBlurStrength"))return 1.25;
    assert(!strcmp(key,"ui_smaaSharpness"));return .25;
}
static int Dvar_GetInt(const char *key){
    if(!strcmp(key,"r_filmicMotionBlurQuality"))return filmQuality;
    if(!strcmp(key,"r_filmicMotionBlur"))return filmMode;
    if(!strcmp(key,"r_smaaMax"))return maxQuality;
    if(!strcmp(key,"ui_smaa"))return smaa;
    if(!strcmp(key,"ui_r_aasamples"))return samples;
    assert(!strcmp(key,"loc_language"));return language;
}
static void Dvar_SetIntByName(const char *key,int n){
    if(!strcmp(key,"r_filmicMotionBlurQuality")){filmQuality=n;return;}
    if(!strcmp(key,"r_filmicMotionBlur")){filmMode=n;return;}
    assert(!strcmp(key,"ui_smaa"));smaa=n;
}
static char *va(const char *pattern,int n){static char s[32];snprintf(s,sizeof(s),pattern,n);return s;}
static void Dvar_SetFromStringByName(const char *key,char *s){
    assert(!strcmp(key,"ui_r_aasamples"));samples=atoi(s);assert(samples>=1 && samples<=16);
}
#include "../../engine/overlay/src/ui/bo1_smaa.inl"
}

int main(){
    using namespace Bo1SmaaUi;
    static_assert(limit(-1)==0 && limit(9)==4 && effective(4,2)==2 && effective(-1,3)==0);
    itemDef_s rows[24]{},*items[24]{};
    Text text[24]{};
    menuDef_t menu{{},24,items};
    auto setup=[&](int index,int type,float x,float y,float w,const char *dvar=nullptr){
        auto *it=items[index]=rows+index;
        it->type=type;it->dvar=dvar;it->parent=&menu;
        it->window.rectClient=it->window.rect={x,y,w,17,2,2};
        if(type)it->typeData.textDef=&text[index];
    };
    setup(0,0,-266.47f,-134,170);
    setup(1,3,-266.47f,-1,170);
    for(int i=2;i<6;++i)setup(i,i>=4?1:0,-75.47f,-77,170);
    multiDef_s lists[3]{};focusItemDef_s focus[3]{};
    for(int i=0;i<3;++i){
        setup(6+i,10,i==2?5124.53f:-75.47f,i==2?-76.f:-77.f,290,"ui_r_aasamples");
        if(i!=2)rows[6+i].window.name="options_graphics_24";
        focus[i].focusTypeData.multi=&lists[i];text[6+i].textTypeData.focusItemDef=&focus[i];
        lists[i].count=i?5:4;
        for(int j=0;j<lists[i].count;++j)lists[i].dvarValue[j]=float(1<<j);
    }
    constexpr float y[]={-58,-39,-20,9,28,47,76,95,114,133,152,171};
    for(int i=0;i<12;++i)setup(i+9,i==10?8:10,-75.47f,y[i],290);
    rows[9].dvar="ui_r_aspectratio";rows[19].dvar="r_gamma";
    setup(21,10,5124.53f,-57,170,"ui_r_aspectratio");
    setup(22,10,5124.53f,46.5f,170);
    setup(23,10,5124.53f,95,170);
    menu.window.name="options_sound";
    BO1_SmaaMenu(&menu);assert(menu.items==items);
    menu.window.name="options_graphics";
    lists[0].count=29;BO1_SmaaMenu(&menu);assert(menu.items==items);lists[0].count=4;
    BO1_SmaaMenu(&menu);BO1_SmaaMenu(&menu);
    assert(menu.itemCount==35 && !UI_NX_FindItemByDvar(&menu,"r_smaa"));
    auto *slider=UI_NX_FindItemByDvar(&menu,"ui_smaaSharpness");
    assert(slider && slider->window.rectClient.y==-59);
    auto *impact=UI_NX_FindItem(&menu,"bo1_smaa_impact",nullptr);
    auto *caption=UI_NX_FindItem(&menu,"bo1_smaa_caption",nullptr);
    auto *toggle=UI_NX_FindItemByDvar(&menu,"r_filmicMotionBlur");
    auto *quality=UI_NX_FindItemByDvar(&menu,"r_filmicMotionBlurQuality");
    auto *strength=UI_NX_FindItemByDvar(&menu,"r_filmicMotionBlurStrength");
    auto *hint=UI_NX_FindItem(&menu,"bo1_film_mode_label",nullptr);
    auto *percent=UI_NX_FindItem(&menu,"bo1_film_strength_label",nullptr);
    auto *help=UI_NX_FindItem(&menu,"bo1_smaa_help",nullptr);
    assert(toggle && !quality && strength && hint && percent && help);
    assert(toggle->type==10 && strength->type==8);
    assert(toggle->typeData.textDef->textTypeData.focusItemDef->focusTypeData.multi->count==4);
    auto *range=strength->typeData.textDef->textTypeData.focusItemDef->focusTypeData.editField;
    assert(range->minVal==0.f && range->maxVal==2.f && range->defVal==1.f);
    assert(!strstr(toggle->onEvent->eventScript->action,"ui_showApply"));
    assert(toggle->window.rect.x==rows[6].window.rect.x);
    assert(strength->window.rect.x==rows[19].window.rect.x);
    assert(BO1_FilmValue(rows+6)==-1);
    for(int i:{1,2,3,0,3,2,1,0}){
        assert(BO1_AaCycle(toggle,float(i)));
        assert(BO1_FilmValue(toggle)==i && !!filmMode==!!i);
        assert(!i || filmQuality==i-1);
        assert(BO1_FilmHidden(strength)==!i);
    }
    assert(!BO1_FilmicShortcut(true));
    testInfo.uiDC.menu=&menu;
    assert(!BO1_FilmHidden(toggle) && BO1_FilmHidden(strength));
    for(auto &binding:bindings){
        binding="screenshotJpeg";
        assert(!BO1_FilmicShortcut(true) && !BO1_FilmicShortcut(false) && !filmMode);
        assert(!BO1_FilmHidden(hint) && !strstr(hint->typeData.textDef->text,"F11"));
        binding=nullptr;
    }
    for(bool *blocked:{&bindingCapture,&itemCapture,&g_editingField,&animating,&bypassing}){
        *blocked=true;assert(!BO1_FilmicShortcut(true) && !filmMode);*blocked=false;
    }
    assert(BO1_FilmicShortcut(false) && filmMode==1);
    assert(!BO1_FilmHidden(strength));
    assert(!BO1_FilmHidden(hint) && !strcmp(hint->typeData.textDef->text,"MOTION BLUR"));
    assert(!BO1_FilmHidden(percent) && strstr(percent->typeData.textDef->text,"125%"));
    assert(Item_SetFocus(0,&testInfo.uiDC,strength,0,0) && BO1_FilmicShortcut(true));
    assert(!filmMode && Window_HasFocus(0,&toggle->window) && !Window_HasFocus(0,&strength->window));
    assert(BO1_FilmHidden(strength));
    assert(!BO1_SmaaHidden(impact) && !strcmp(impact->typeData.textDef->text,"MOTION BLUR"));
    assert(!BO1_SmaaHidden(help) && strstr(help->typeData.textDef->text,"crosshair"));
    assert(BO1_FilmCycle(toggle,2.f) && Item_SetFocus(0,&testInfo.uiDC,strength,0,0));
    assert(!BO1_SmaaHidden(impact) && !strcmp(impact->typeData.textDef->text,"BLUR STRENGTH"));
    assert(!BO1_SmaaHidden(help) && strstr(help->typeData.textDef->text,"100%"));
    auto *choices=toggle->typeData.textDef->textTypeData.focusItemDef->focusTypeData.multi;
    language=LANGUAGE_SPANISH;
    forceEnglish=true;
    assert(!BO1_SmaaHidden(impact) && !strcmp(impact->typeData.textDef->text,"BLUR STRENGTH"));
    assert(!BO1_FilmHidden(hint) && !strcmp(hint->typeData.textDef->text,"MOTION BLUR"));
    assert(!strcmp(choices->dvarList[2],"MEDIUM"));
    forceEnglish=false;
    assert(!BO1_SmaaHidden(impact) && !strcmp(impact->typeData.textDef->text,"INTENSIDAD"));
    assert(!BO1_SmaaHidden(help) && strstr(help->typeData.textDef->text,"100%"));
    assert(Item_SetFocus(0,&testInfo.uiDC,rows+9,0,0));
    assert(BO1_SmaaHidden(impact) && BO1_SmaaHidden(help));
    assert(Item_SetFocus(0,&testInfo.uiDC,rows+6,0,0));
    maxQuality=4;
    assert(BO1_AaCycle(rows+6,-4.f));
    assert(!BO1_SmaaHidden(impact) && !strcmp(impact->typeData.textDef->text,"IMPACTO EN GPU: ALTO"));
    assert(!BO1_SmaaHidden(help) && !strcmp(help->typeData.textDef->text,description(4,4,true).help));
    assert(BO1_AaCycle(rows+6,1.f) && BO1_FilmCycle(toggle,0.f));
    std::puts("Native filmic controls and F11 checks passed");
    int checks=0;
    for(int lang:{0,LANGUAGE_SPANISH}){
        language=lang;
        for(int cap:{4,2,0,1,3,4}){
            maxQuality=cap;
            for(int i=0;i<=cap;++i){
                assert(BO1_AaCycle(rows+6,i?-float(i):1.f));assert(samples==1);
                for(int n:{0,1,2,3,2,0})for(int repeat=0;repeat<3;++repeat){
                    filmMode=n!=0;if(n)filmQuality=n-1;
                    assert(BO1_SmaaHidden(impact)==!i);
                    assert(!BO1_FilmHidden(hint));
                    assert(!strcmp(hint->typeData.textDef->text,lang?"DESENFOQUE":"MOTION BLUR"));
                    const char *names[][4]={{"OFF","LOW","MEDIUM","HIGH"},{"DESACTIVADO","BAJO","MEDIO","ALTO"}};
                    assert(!strcmp(choices->dvarList[BO1_FilmValue(toggle)],names[lang!=0][n]));
                    assert(BO1_SmaaHidden(slider)==!temporal(i));
                    assert(BO1_SmaaHidden(caption)==!temporal(i));
                    if(temporal(i))assert(!strcmp(caption->typeData.textDef->text,
                        lang?"NITIDEZ  25%":"SHARPNESS  25%"));
                    float edge=rows[6].window.rectClient.y+rows[6].window.rectClient.h;
                    auto check=[&](itemDef_s *it){
                        auto &box=it->window.rectClient;
                        assert(box.y-edge>=1.f && box.h>=15.f && box.h<=17.f);
                        edge=box.y+box.h;
                    };
                    if(temporal(i))check(slider);
                    check(toggle);
                    if(n)check(strength);
                    for(int j=0;j<12;++j)check(rows+j+9);
                    assert(edge<=188.f && rows[21].window.rect.y==rows[9].window.rect.y+1);
                    assert(rows[22].window.rect.y==rows[14].window.rect.y-.5f);
                    assert(rows[23].window.rect.y==rows[16].window.rect.y);
                    for(int j=0;j<3;++j){
                        int base=j?5:4;
                        auto &list=lists[j];
                        assert(list.count==base+cap);
                        for(int k=0;k<base;++k)assert(list.dvarValue[k]==float(1<<k));
                        for(int k=1;k<=cap;++k){
                            assert(list.dvarValue[base+k-1]==-float(k));
                            assert(!strcmp(list.dvarList[base+k-1],description(k,cap,lang!=0).label));
                        }
                    }
                    ++checks;
                }
            }
            assert(BO1_AaCycle(rows+6,8.f) && !smaa && samples==8 && BO1_SmaaHidden(impact));
        }
    }
    for(auto *p:arena)std::free(p);
    std::printf("%d native AA menu checks passed\n",checks);
}

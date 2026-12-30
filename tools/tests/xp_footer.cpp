// Exercise the production UI transform without a renderer or a player profile.
// Compile with a C++17 compiler with assertions enabled.
#ifdef NDEBUG
#error This test requires assertions
#endif
#include <cassert>
#include <cmath>
#include <initializer_list>
#include <cstdio>
#include <cstring>
#include <limits>
struct Rect { float x,y,w,h; int horzAlign,vertAlign; };
struct Window { const char *name; Rect rect,rectClient; };
struct UiContext { int contextIndex; };
struct View { float virtualViewableMax[2],virtualViewableMin[2]; } scrPlaceView[1];
struct Menu;
struct Exp { const char *filename="xp"; };
struct ExpData { Exp textExp; } expression;
struct Text {
    float textscale=.275f,textalignx=0;
    Rect textRect[2]{};
    const char *text=nullptr;
    ExpData *textExpData=&expression;
};
struct itemDef_s { Menu *parent; Window window; int type; bool rectExpData; Text text{}; };
struct Menu { Window window; int itemCount; itemDef_s **items; };
static bool BO1_Local(){return true;}
static int I_stricmp(const char *a,const char *b){return std::strcmp(a,b);}
// Engine measurements of MPUI_NEXT_LEVEL_CAPS at .275 and .315 scale,
// alongside MPUI_AAR_XP_NEEDED_CAPS at the same two scales. Last case
// stresses unusually wide type. The actual number replaces &&1 at runtime.
struct Widths { int prefix,value,reportPrefix,reportValue; };
static const Widths widths[]={
    {76,78,87,89},{74,62,85,71},{85,84,98,97},{125,77,143,88},
    {87,86,100,99},{44,64,50,73},{53,55,60,63},{72,97,82,111},
    {77,72,88,82},{78,63,89,72},{109,86,125,98},{43,55,49,63},
    {77,91,88,104},{180,145,196,162},{2400,4100,5100,8100}
};
static Widths current;
static bool N4_BackgroundTest(){return false;}
static int digits;
static const char *GetExpressionResultString(int,itemDef_s*,Exp*){return "^311400 XP ^7NECESARIOS";}
static Text *Item_GetTextDef(itemDef_s *it){return &it->text;}
static const char *UI_SafeTranslateString(const char *key){return key;}
static Text *Item_GetFont(int,itemDef_s *it){return &it->text;}
static int UI_TextWidth(const char *key,int,Text *font,float scale){
    assert(scale==font->textscale);
    if(std::strcmp(key,"MPUI_NEXT_LEVEL_CAPS"))
        return (scale>.3f?current.reportValue:current.value)+digits;
    return scale>.3f?current.reportPrefix:current.prefix;
}
#include "../../engine/overlay/src/ui/bo1_xp_footer.inl"
#include "../../engine/overlay/src/ui/bo1_menu_fit.h"

// Sweep every percentage on a moving track with changing XP digits.
static float ratios[110];
static void bounds(const Rect &base,const Rect &arrow,const Rect &prefix,const Rect &value,
                   int caption,int natural,bool fits){
    assert(value.x>=base.x+4-.001f && value.x+value.w<=base.x+base.w-4+.001f);
    assert(prefix.x+prefix.w<=value.x+.001f);
    assert(value.y>=base.y+1.99f && value.y+value.h<=base.y+base.h-1.99f);
    assert(prefix.y==value.y && prefix.h==value.h);
    assert(value.w>=24.f && prefix.w>=24.f);
    assert(fits);
    for(const bool isPrefix:{false,true}){
        const auto& box=isPrefix?prefix:value;
        const float textWidth=float(isPrefix?caption:natural);
        for(const float height:{13.f,19.f,47.f}){
            const auto metric=[&](float scale){
                return NexoMenuFit::Metrics{std::ceil(textWidth*scale),std::ceil(height*scale)};
            };
            const auto result=NexoMenuFit::fit(box.w,box.h,0,1,false,0,metric);
            const auto text=metric(result.scale);
            for(float origin:{-5000.f,0.f,5000.f}){
                const float x=NexoMenuFit::anchor(origin,text.width,box.x,box.w,result.pad);
                const float y=NexoMenuFit::baseline(origin,box.y,box.h,text.height);
                assert(x>=box.x+2.99f && x+text.width<=box.x+box.w-2.99f);
                assert(y-text.height>=base.y+1.99f && y<=base.y+base.h-1.99f);
            }
        }
    }
    const bool right=value.x+.001f>=arrow.x+arrow.w+4;
    const bool left=value.x+value.w<=arrow.x-4+.001f;
    assert(right || left);
    if(arrow.x+arrow.w+4+natural+8<base.x+base.w-4-.001f)assert(right);
    if(left)assert(std::fabs(value.x+value.w-(arrow.x-4))<.002f);
    if(!fits)assert(value.w>=natural);
    const auto measured=NexoMenuFit::fit(value.w,value.h,0,1,false,0,[=](float scale){
        return NexoMenuFit::Metrics{natural*scale,13*scale};
    });
    assert(measured.scale>0 && natural*measured.scale+2*measured.pad<=value.w+.001f);
}
// Coordinates measured in menu_playercard_self. The two rank variants
// are alternatives, and paint restores each rect after each widget.
static int playercard(){
    UiContext dc{};
    int checked=0;
    struct Size {int width,height;};
    for(const auto size:{Size{800,600},Size{1280,720},Size{1920,1200},Size{2560,1080},Size{3840,2160}}){
        const float scale=size.height/480.f;
        const float center=size.width*.5f;
        scrPlaceView[0].virtualViewableMax[0]=center/scale;
        scrPlaceView[0].virtualViewableMin[0]=-center/scale;
        for(const char *name:{"menu_playercard_self","menu_playercard_self_basictraining","menu_cr_career_summary"}){
            const bool career=!std::strcmp(name,"menu_cr_career_summary");
            const float dx=career?10.f:0.f;
            for(float dy:{-375.91f,0.f}){
                for(float ratio:ratios){
                    digits=std::isfinite(ratio)?int(std::fabs(ratio)*10000)%51:0;
                    itemDef_s rows[12]{}, *items[12]{};
                    Menu menu{{name,{0,dy,640,480,2,2},{}},12,items};
                    auto put=[&](int n,int type,float x,float y,float w,float h,bool expression=false){
                        rows[n]={&menu,{nullptr,{x,y+dy,w,h,2,2},{}},type,expression};
                        items[n]=rows+n;
                    };
                    put(0,2,70,-108.5f,190,190);
                    for(int i:{1,2})put(i,2,-214.42f+dx,156.5f,433.83f,20);
                    put(3,2,70,156.5f,433.83f*ratio,20,true);
                    put(4,2,65,176.5f,10,10,true);
                    put(5,1,-269.42f+dx,160.5f,10,20);
                    put(6,1,-209.42f+dx,160.5f,10,20);
                    for(int i:{7,8})put(i,1,222.42f+dx,158.5f,17,17);
                    for(int i:{9,10})put(i,2,515.83f,158.5f,17,17,true);
                    put(11,2,-272.42f,108.5f,11,11);
                    auto draw=[&](int i){
                        const Rect saved=rows[i].window.rect;
                        BO1_PauseFooter(&dc,items[i]);
                        const Rect painted=rows[i].window.rect;
                        rows[i].window.rect=saved;
                        return painted;
                    };
                    const auto base=draw(1),shade=draw(2),bar=draw(3),arrow=draw(4);
                    const float limit=base.x+base.w,expected=!(ratio>0)?0:ratio>1?1:ratio;
                    assert(draw(0).x==70 && draw(11).x==-272.42f);
                    assert(base.x==shade.x && base.w==shade.w && base.w>260.f);
                    assert(base.x==bar.x && base.y==bar.y && base.h==bar.h);
                    assert(std::fabs(bar.w-base.w*expected)<.001f);
                    assert(arrow.x>=base.x-.001f && arrow.x+arrow.w<=limit+.001f);
                    if(expected==.536f)assert(std::fabs(arrow.x+arrow.w*.5f-(bar.x+bar.w))<.001f);
                    assert(arrow.y==base.y+base.h-2);
                    rows[6].text.textRect[0].w=15;
                    assert(draw(5).x+draw(5).w<=base.x+.001f && draw(6).x>base.x);
                    const auto value=draw(6);
                    bounds(base,arrow,draw(5),value,current.prefix,current.value+digits,
                           NexoMenuFit::localizedRow(name,value.w,value.h));
                    assert(rows[6].text.textRect[0].w==0);

                    const float left=center+scale*draw(5).x;
                    for(int i:{7,8}){
                        const auto rank=draw(i),badge=draw(i+2);
                        assert(rank.x>limit && rank.x+rank.w<=badge.x);
                        assert(badge.y>=base.y && badge.y+badge.h<=base.y+base.h);
                        const float right=center+scale*(badge.x+badge.w);
                        assert(left>0 && right<size.width);
                        if(!career)assert(std::fabs(left+right-size.width)<.001f);
                        else assert(std::fabs(rank.x-232.42f)<.001f);
                    }
                    menu.window.name="unrelated";
                    assert(draw(1).w==433.83f && draw(3).x==70 && draw(9).x==515.83f);
                    menu.window.name=name;
                    menu.itemCount=9;
                    assert(draw(1).w==433.83f && draw(3).x==70);
                    ++checked;
                }
            }
        }
    }
    return checked;
}

static int otherMenus(){
    itemDef_s rows[10]{}, *items[10]{};
    Menu menu{{},10,items};
    UiContext dc{};
    int checked=0;
    for(bool report:{false,true}){
        menu.window.name=report?"menu_aar_summary":"class";
        for(float safe:{480.f,580.f,640.f,708.f,830.f,1147.f,1630.f,2560.f}){
            scrPlaceView[0].virtualViewableMax[0]=safe/2;
            scrPlaceView[0].virtualViewableMin[0]=-safe/2;
            for(float ratio:ratios){
                    digits=std::isfinite(ratio)?int(std::fabs(ratio)*10000)%51:0;
                const Rect track=report?Rect{-194.4f,141.7f,408.8f,20,2,2}:Rect{-692,115,592,20,3,2};
                for(int n=0;n<10;++n){
                    items[n]=rows+n;
                    rows[n]={&menu,{report&&(n==2||n==3)?"xp_bar":nullptr,track,{}},
                             n>=4&&n<8?(report?1:3):2,true};
                }
                auto &fill=rows[2].window.rect;
                fill.w=track.w*ratio;
                if(report){
                    fill.x=90;
                    rows[4].window.rect.x=-259.4f;
                    rows[5].window.rect.x=-184.4f;
                    rows[4].text.textscale=rows[5].text.textscale=.315f;
                }
                auto &pointer=rows[3].window.rect;
                pointer.w=pointer.h=10;
                pointer.y+=18;
                for(int n:{8,9}){
                    auto &badge=rows[n].window.rect;
                    badge.x=510.8f;badge.w=badge.h=15;badge.y+=2;
                }
                auto draw=[&](int i){
                    const Rect saved=rows[i].window.rect;
                    BO1_PauseFooter(&dc,items[i]);
                    const Rect painted=rows[i].window.rect;
                    rows[i].window.rect=saved;
                    return painted;
                };
                const auto base=draw(0),bar=draw(2),arrow=draw(3);
                const float limit=base.x+base.w,expected=!(ratio>0)?0:ratio>1?1:ratio;
                assert(base.x==bar.x && base.y==bar.y && base.h==bar.h);
                assert(std::fabs(bar.w-base.w*expected)<.001f);
                assert(arrow.x>=base.x-.001f && arrow.x+arrow.w<=limit+.001f);
                const auto prefix=draw(4),value=draw(5);
                assert(prefix.x+prefix.w<=value.x+.001f);
                bounds(base,arrow,prefix,value,report?current.reportPrefix:current.prefix,
                       (report?current.reportValue:current.value)+digits,
                       !report || NexoMenuFit::localizedRow(menu.window.name,value.w,value.h));
                if(report)assert(std::fabs(limit-track.x-track.w)<.001f);
                for(int n:{8,9}){
                    const auto badge=draw(n);
                    assert(badge.x>limit && badge.x+badge.w<=(report?289.f:0.f));
                }
                ++checked;
            }
        }
    }
    return checked;
}

static int cardFocus(){
    using namespace NexoMenuFit;
    assert(!localizedRow("menu_playercard_self",200,20)); // title
    assert(!localizedRow("menu_playercard_self",145,17)); // alias
    assert(!localizedRow("menu_playercard_self",179,36)); // wrapped help
    assert(!localizedRow("menu_playercard_self",10,20));  // XP expression
    assert(!localizedRow("menu_playercards_lb",190,17));
    int checked=0;
    for(const char *name:{"menu_playercard_self","menu_playercard_self_basictraining",
                          "menu_playercard_challenges","menu_playercard_challenges_primaryweapon"}){
        const float width=family(name,"menu_playercard_challenges")?240.f:190.f;
        for(const float natural:{55.f,162.f,192.f,216.f,300.f,410.f}){
            for(const float left:{-269.42f,-240.f,0.f}){
                auto metric=[=](float scale){
                    return Metrics{std::ceil(natural*scale/.4f),std::ceil(47.5f*scale)};
                };
                for(int type:{1,3}){
                    assert(type==3 || localizedRow(name,width,17));
                    const auto result=fit(width,17,0,.4f,false,16.5f,metric);
                    const auto size=metric(result.scale);
                    const float x=anchor(left+16.5f,size.width,left,width,result.pad);
                    const float y=baseline(17,0,17,size.height);
                    assert(x>=left+16.49f && x+size.width<=left+width-3);
                    assert(y-size.height>=0 && y<=17);
                    ++checked;
                }
            }
        }
    }
    return checked;
}

int main(){
    int checked=0;
    for(int i=0;i<=100;++i)ratios[i]=i*.01f;
    int at=101;
    for(float r:{-1.f,0.f,.001f,.536f,.999f,1.f,4.f,std::numeric_limits<float>::quiet_NaN(),.5f})
        ratios[at++]=r;
    for(const auto &lang:widths){
        current=lang;
        checked+=otherMenus()+playercard();
    }
    std::printf("%d XP layout checks and %d button checks passed\n",checked,cardFocus());
}

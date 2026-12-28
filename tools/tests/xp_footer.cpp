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
struct itemDef_s { Menu *parent; Window window; int type; bool rectExpData; };
struct Menu { Window window; int itemCount; itemDef_s **items; };
static bool BO1_Local(){return true;}
static int I_stricmp(const char *a,const char *b){return std::strcmp(a,b);}
#include "../../engine/overlay/src/ui/bo1_xp.inl"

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
        for(const char *name:{"menu_playercard_self","menu_playercard_self_basictraining"}){
            for(float dy:{-375.91f,0.f}){
                for(float ratio:{-1.f,0.f,.001f,.536f,.999f,1.f,4.f,std::numeric_limits<float>::quiet_NaN()}){
                    itemDef_s rows[12]{}, *items[12]{};
                    Menu menu{{name,{0,dy,640,480,2,2},{}},12,items};
                    auto put=[&](int n,int type,float x,float y,float w,float h,bool expression=false){
                        rows[n]={&menu,{nullptr,{x,y+dy,w,h,2,2},{}},type,expression};
                        items[n]=rows+n;
                    };
                    put(0,2,70,-108.5f,190,190);
                    for(int i:{1,2})put(i,2,-214.42f,156.5f,433.83f,20);
                    put(3,2,70,156.5f,433.83f*ratio,20,true);
                    put(4,2,65,176.5f,10,10,true);
                    put(5,1,-269.42f,160.5f,10,20);
                    put(6,1,-209.42f,160.5f,10,20);
                    for(int i:{7,8})put(i,1,222.42f,158.5f,17,17);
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
                    assert(base.x==shade.x && base.w==shade.w && base.w>433.83f);
                    assert(base.x==bar.x && base.y==bar.y && base.h==bar.h);
                    assert(std::fabs(bar.w-base.w*expected)<.001f);
                    assert(arrow.x>=base.x-.001f && arrow.x+arrow.w<=limit+.001f);
                    if(expected==.536f)assert(std::fabs(arrow.x+arrow.w*.5f-(bar.x+bar.w))<.001f);
                    assert(arrow.y==base.y+base.h-2);
                    assert(draw(5).x<base.x && draw(6).x>base.x && draw(6).x<limit);
                    const float left=center+scale*draw(5).x;
                    for(int i:{7,8}){
                        const auto rank=draw(i),badge=draw(i+2);
                        assert(rank.x>limit && rank.x+rank.w<=badge.x);
                        assert(badge.y>=base.y && badge.y+badge.h<=base.y+base.h);
                        const float right=center+scale*(badge.x+badge.w);
                        assert(left>0 && right<size.width && std::fabs(left+right-size.width)<.001f);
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

int main(){
    itemDef_s rows[10]{}, *items[10]{};
    Menu menu{{},10,items};
    UiContext dc{};
    int checked=0;
    for(bool report:{false,true}){
        menu.window.name=report?"menu_aar_summary":"class";
        for(float safe:{480.f,580.f,640.f,708.f,830.f,1147.f,1630.f,2560.f}){
            scrPlaceView[0].virtualViewableMax[0]=safe/2;
            scrPlaceView[0].virtualViewableMin[0]=-safe/2;
            for(float ratio:{-1.f,0.f,.001f,.536f,.999f,1.f,4.f,std::numeric_limits<float>::quiet_NaN()}){
                const Rect track=report?Rect{-194.4f,141.7f,408.8f,20,2,2}:Rect{-692,115,592,20,3,2};
                for(int n=0;n<10;++n){
                    items[n]=rows+n;
                    rows[n]={&menu,{report&&(n==2||n==3)?"xp_bar":nullptr,track,{}},
                             n>=4&&n<8?(report?1:3):2,true};
                }
                auto &fill=rows[2].window.rect;
                fill.w=track.w*ratio;
                if(report)fill.x=90;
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
                for(int n:{8,9}){
                    const auto badge=draw(n);
                    assert(badge.x>limit && badge.x+badge.w<=(report?289.f:0.f));
                }
                ++checked;
            }
        }
    }
    std::printf("%d XP layout checks passed\n",checked+playercard());
}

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
    std::printf("%d XP layout checks passed\n",checked);
}

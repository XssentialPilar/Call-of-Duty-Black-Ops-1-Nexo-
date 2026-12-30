"""Exercise MP path checks, training modes and single-line menu fit without launching BO1."""
import argparse
import subprocess
import tempfile
from pathlib import Path


def between(path, start, end):
    text = path.read_text(encoding="utf-8")
    at = text.index(start)
    return text[at:text.index(end, at)]


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("src", type=Path, help="Expanded engine/src after applying patches")
    args = cli.parse_args()
    src = args.src.resolve()
    structs = between(src / "game/pathnode.h", "struct pathpoint_t //", "struct node_field_t")
    checks = between(src / "game_mp/actor_mp.cpp", "// Read the actual path points", "//BLOPS_NULLSUB();")
    end = "|| retailTraining;"
    training = between(src / "game_mp/ui_gameinfo_mp.cpp", "const bool retailTraining =", end) + end
    test = r'''
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstring>
#include "ui/bo1_menu_fit.h"
static int I_stricmp(const char *a, const char *b) { return _stricmp(a,b); }
static bool supportsTraining(const char *v1, const char *v4){
    struct Mode { bool basictraining; };
    struct Info { Mode customMatchGameTypes[1]; } sharedUiInfo{};
    constexpr int i=0;
''' + training + r'''
    return sharedUiInfo.customMatchGameTypes[0].basictraining;
}
using team_t=int;
''' + structs + r'''
static_assert(sizeof(pathpoint_t)==28 && offsetof(pathpoint_t,fOrigLength)==20);
static_assert(offsetof(path_t,fCurrLength)==0x3c8);
struct actor_s { path_t Path; };
static int failures;
static bool Assert_MyHandler(const char*,int,int,const char*,...){ ++failures;return true; }
static const char *va(const char *,...){return "";}
static bool Path_HasNegotiationNode(const path_t *p){
    return p->wPathLen>0 && p->wNegotiationStartNode>0;
}
#define __debugbreak() assert(false)
static int think(actor_s *self){
    int eThinkResult=19;
    const char *v1;
    bool v3;
''' + checks + r'''
    return eThinkResult;
}
static void expect(actor_s &actor,int count){
    failures=0;
    assert(think(&actor)==19 && failures==count);
}
int main(){
    assert(supportsTraining("tdm","MPUI_TEAM_DEATHMATCH"));
    assert(supportsTraining("dm","MPUI_DEATHMATCH"));
    assert(supportsTraining("dom","YES"));
    assert(!supportsTraining("dm","NO"));
    assert(!supportsTraining("tdm","MPUI_DEATHMATCH"));
    assert(!supportsTraining("dom","MPUI_TEAM_DEATHMATCH"));
    assert(!supportsTraining("tdm",nullptr));
    assert(!supportsTraining(nullptr,"MPUI_DEATHMATCH"));
    assert(!supportsTraining("dm",""));
    actor_s actor{};
    auto &p=actor.Path;
    expect(actor,0);
    p.wPathLen=1;
    expect(actor,0);
    // Observed state at the MP assertion. Direction is not a distance.
    p.wPathLen=30;
    p.wNegotiationStartNode=25;
    p.lookaheadNextNode=25;
    p.fCurrLength=215.67547607421875f;
    p.pts[28].fOrigLength=215.675689697265625f;
    p.pts[28].fDir2D[0]=-.3245613873f;
    p.pts[24].fDir2D[1]=-.4f;
    expect(actor,0);
    for(int length=2;length<=32;++length){
        p={};
        p.wPathLen=length;
        p.fCurrLength=4;
        p.pts[length-2].fOrigLength=4;
        p.pts[length-2].fDir2D[0]=-1;
        for(int n=0;n<length;++n){
            p.wNegotiationStartNode=n;
            expect(actor,0);
            if(n){
                for(int j=n-1;j<=n;++j){
                    p.pts[j].iNodeNum=-1;
                    expect(actor,1);
                    p.pts[j].iNodeNum=0;
                }
            }
        }
        p.fCurrLength=5;
        expect(actor,1);
        p.fCurrLength=4;
        p.wNegotiationStartNode=length;
        expect(actor,1);
        p.wNegotiationStartNode=-1;
        expect(actor,1);
    }
    p.wPathLen=-1;expect(actor,1);
    p.wPathLen=33;expect(actor,1);
    using namespace NexoMenuFit;
    for(int width:{88,120,180,300}){
        for(int pixels:{10,80,143,196,320,540}){
            for(bool arrows:{false,true}){
                auto metric=[&](float s){
                    // Discrete font selection and integer measurement in the real menu.
                    return Metrics{std::ceil(pixels*s/.4f*(s<.32f?1.08f:1.f)),std::floor(s*48.f)};
                };
                auto result=fit(width,17,0,.4f,arrows,17,metric);
                auto m=metric(result.scale);
                assert(m.height>0 && m.height<=17 && result.scale>0 && result.scale<=.4f);
                assert(result.pad>=3+(arrows?m.height:0));
                for(float x:{-200.f,-60.f,200.f}){
                    float a=anchor(x,m.width,-77,width,result.pad);
                    assert(a>=-77+result.pad && a+m.width<=-77+width-result.pad);
                    if(width==180 && pixels==196 && !arrows && x==-60)assert(a==x);
                }
            }
        }
    }
    assert(statusRow("popup_fetchstats",1,240,20));
    assert(statusRow("popup_connectingtolobby",1,240,20));
    assert(statusRow("menu_fileshare_aar_transfer_confirm",1,240,20));
    assert(!statusRow("menu_fileshare_aar_transfer_error",1,240,20));
    assert(!statusRow("popup_fetchstats",1,240,48));
    assert(!statusRow("popup_fetchstats",10,240,20));
    assert(!statusRow("popup_account_not_available",1,240,20));
    assert(!statusRow(nullptr,1,240,20));
    const Cell full{-68,375,17};
    for(float h:{9.f,17.f,28.f}){
        const auto name=split(full,h,230,false), value=split(full,h,230,true);
        assert(name.width<full.width && name.x+name.width==value.x);
        assert(value.x+value.width==full.x+full.width && value.indent==0);
        assert(value.x+h+3==full.x+230 && name.indent==full.indent);
        for(float line:{1.f,h-1,h}){
            for(float top:{-30.f,0.f,100.f}){
                for(float base:{-300.f,0.f,300.f}){
                    float y=baseline(base,top,h,line);
                    assert(y-line>=top && y<=top+h);
                }
            }
        }
    }
    for(float invalid:{-120.f,0.f,150.f,375.f,400.f})
        assert(split(full,17,invalid,true).width==full.width);
    assert(baseline(14,0,17,12)==14 && baseline(4,0,17,18)==4);
    assert(sharedRow("popup_team_settings") && !sharedRow("menu_aar_summary"));
    assert(localizedRow("menu_aar_summary") && !localizedRow(nullptr));
    auto fixed=fit(180,17,0,.32f,false,17,[](float){return Metrics{98,15};});
    assert(fixed.scale==.32f && fixed.pad==3);
}
'''
    with tempfile.TemporaryDirectory() as directory:
        sample = Path(directory) / "checks.cpp"
        binary = sample.with_suffix(".exe")
        sample.write_text("#include <initializer_list>\n" + test, encoding="utf-8")
        subprocess.run(["clang++", "-std=c++20", "-fms-extensions", "-I", src, sample,
                        "-o", binary], check=True)
        subprocess.run([binary], check=True)
    print("PASS MP path checks (0-32 points, invalid indices, length and node errors), training tables and menu metrics")


if __name__ == "__main__":
    main()

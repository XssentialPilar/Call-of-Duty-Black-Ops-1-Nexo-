"""Run the engine's x86 texture passes against a per-image reference and a stalled loader."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from validate_secure_lan import compiler_environment


FIXTURE = r'''
#include "gfx_d3d/bo1_stream_walk.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <intrin.h>
#include <mutex>
constexpr int STREAM_IMAGES=9216, STREAM_IMAGE_WORDS=STREAM_IMAGES/32;
struct Pool {
    unsigned imageTouchBits[2][STREAM_IMAGE_WORDS], imageForceBits[STREAM_IMAGE_WORDS],
        imageUseBits[STREAM_IMAGE_WORDS], imageInitialBits[STREAM_IMAGE_WORDS],
        imageImportanceBits[STREAM_IMAGE_WORDS], imageInSortedListBits[STREAM_IMAGE_WORDS];
    int sortedImages[STREAM_IMAGES];
    float imageImportance[STREAM_IMAGES];
    int sortedImageCount;
    unsigned activeImageTouchBits;
    bool diskOrderImagesNeedSorting, preloadCancelled;
    int initialLoadAllocFailures;
} streamFrontendGlob, seed, expected;
std::mutex streamListMutex;
namespace ZoneHistory {float retention(unsigned i){return (i%7)*.001f;}}
unsigned ticks, waits, events, closes;
bool cancelled;
double progress;
unsigned Sys_Milliseconds(){return ticks;}
void R_BeginRemoteScreenUpdate(){waits=events=closes=0;}
bool R_IsRemoteScreenUpdateActive(){return true;}
void R_EndRemoteScreenUpdate(void(*)()){++closes;}
bool R_StreamIsEnabled(){return !cancelled;}
void R_StreamAlloc_Lock(){}
void R_StreamAlloc_Unlock(){}
double R_Stream_GetProgress(){return progress;}
void NET_Sleep(unsigned ms){ticks+=ms;++waits;assert(waits<=810);}
void Com_PrintWarning(int,const char*,double){++events;}
#define BO1_LOCAL_MODULES 1
'''
CHECKS = r'''
static void reference(){
    auto &g=streamFrontendGlob;
    g.activeImageTouchBits^=1u;
    for(unsigned i=0;i<STREAM_IMAGES;++i){
        const auto w=i>>5,b=1u<<(i&31);
        if((g.imageTouchBits[0][w]|g.imageTouchBits[1][w])&b)
            R_Stream_AddImagePartImportance(i,9.f);
        else if(g.imageForceBits[w]&b) R_Stream_AddImagePartImportance(i,4.f);
        else if(g.imageUseBits[w]&b) R_Stream_AddImagePartImportance(i,ZoneHistory::retention(i));
    }
    memset(g.imageTouchBits[g.activeImageTouchBits^1],0,sizeof g.imageTouchBits[0]);
    for(unsigned i=0;i<STREAM_IMAGES;++i)
        if(g.imageInitialBits[i>>5]&(1u<<(i&31)))R_Stream_AddImagePartImportance(i,5.f);
}
void batch(){
    R_StreamUpdate_AddForcedImages(4.f,9.f);
    R_StreamUpdate_AddInitialImages(5.f);
}
void individual(){
    Individual_AddForcedImages(4.f,9.f);
    Individual_AddInitialImages(5.f);
}
double measure(void(*fn)()){
    using Clock=std::chrono::steady_clock;
    auto start=Clock::now();
    for(int i=0;i<500;++i){streamFrontendGlob=seed;fn();}
    return std::chrono::duration<double,std::micro>(Clock::now()-start).count()/500;
}
int main(){
    unsigned state=1;
    auto rnd=[&](){state=state*1664525u+1013904223u;return state;};
    for(int trial=0;trial<128;++trial){
        seed={};
        seed.activeImageTouchBits=trial&1;
        for(int j=0;j<STREAM_IMAGE_WORDS;++j){
            seed.imageUseBits[j]=trial==0?0:trial==1?~0u:rnd()&rnd();
            seed.imageForceBits[j]=trial<2?0:rnd()&rnd()&rnd();
            seed.imageTouchBits[trial&1][j]=trial<2?0:rnd()&rnd();
            seed.imageTouchBits[1-(trial&1)][j]=trial<2?0:rnd()&rnd()&rnd();
            seed.imageInitialBits[j]=trial<2?0:rnd()&rnd();
        }
        streamFrontendGlob=seed;reference();reference();expected=streamFrontendGlob;
        streamFrontendGlob=seed;individual();individual();
        assert(!memcmp(&streamFrontendGlob,&expected,sizeof expected));
        streamFrontendGlob=seed;batch();batch();
        assert(!memcmp(&streamFrontendGlob,&expected,sizeof expected));
    }
    double before=0,after=0;
    for(int n=0;n<6;++n){
        if(n&1){after+=measure(batch);before+=measure(individual);}
        else {before+=measure(individual);after+=measure(batch);}
    }
    printf("x86 dense query fixture, per-image lock %.2f us, batch %.2f us\n",before/6,after/6);
    ticks=~0u-100;progress=0.75;
    R_StreamUpdate_CompletePreload(nullptr);
    assert(events==1 && waits==800 && closes==1);
    for(int i=0;i<4;++i){
        progress=i==0?1.:0.;
        streamFrontendGlob.preloadCancelled=i==1;
        streamFrontendGlob.initialLoadAllocFailures=i==2;
        cancelled=i==3;
        R_StreamUpdate_CompletePreload(nullptr);
        assert(!events && !waits && closes==1);
    }
    puts("PASS 128 double-pass comparisons, clock rollover, stalled, ready, cancelled, failed, disabled");
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", type=Path)
    parser.add_argument("--vcvars", type=Path)
    args = parser.parse_args()
    src = args.src.resolve()
    code = (src / "gfx_d3d/r_stream.cpp").read_text(encoding="utf-8")
    blocks = [
        ("void __cdecl R_StreamUpdate_CompletePreload(", "char __cdecl R_StreamUpdate("),
        ("static inline void R_Stream_AddImagePartImportanceLocked(", "void __cdecl R_StreamUpdate_EndQuery()"),
        ("void __cdecl R_StreamUpdate_AddInitialImages(", "void R_StreamUpdatePreventedMaterials()"),
    ]
    with tempfile.TemporaryDirectory() as tmp:
        wd = Path(tmp)
        env = compiler_environment(wd, args.vcvars)
        cc = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        assert cc, "Win32 C++ compiler required"
        sample = wd / "batch.cpp"
        bodies = [code[code.index(a):code.index(b, code.index(a))] for a, b in blocks]
        # Time identical sparse bit walks. The independent dense reference above
        # checks the ordering, touch history, priorities and deduplication.
        individual = bodies[2].replace("std::lock_guard<std::mutex> guard(streamListMutex);", "")
        individual = individual.replace("R_StreamUpdate_Add", "Individual_Add")
        individual = individual.replace("R_Stream_AddImagePartImportanceLocked(", "R_Stream_AddImagePartImportance(")
        sample.write_text(FIXTURE + "\n".join(bodies) + individual + CHECKS, encoding="utf-8")
        binary = wd / "batch.exe"
        subprocess.run([cc, "/nologo", "/O2", "/std:c++20", "/EHsc", "/UNDEBUG", f"/I{src}",
                        sample, f"/Fe:{binary}"], env=env, cwd=wd, check=True)
        subprocess.run([binary], cwd=wd, check=True, timeout=30)


if __name__ == "__main__":
    main()

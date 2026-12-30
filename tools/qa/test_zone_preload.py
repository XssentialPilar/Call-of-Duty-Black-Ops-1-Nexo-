"""Exercise the real BO1 zone overlay with a small, offline image pool."""
import argparse
from pathlib import Path
import subprocess
import tempfile


HARNESS = r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#define GlobalMemoryStatusEx testMemoryStatus
#else
#include <strings.h>
#define _strnicmp strncasecmp
using LONG=int;
int InterlockedCompareExchange(volatile int* p,int,int){return *p;}
struct MEMORYSTATUSEX { unsigned length; unsigned long long ullAvailVirtual,ullAvailPhys,ullAvailPageFile; };
constexpr int MAX_PATH=260, MOVEFILE_REPLACE_EXISTING=1;
unsigned long GetCurrentProcessId(){return 1;}
bool MoveFileExA(const char *a,const char *b,int){return !std::rename(a,b);}
void DeleteFileA(const char *p){std::remove(p);}
void CreateDirectoryA(const char *,void*){} // Backslashes are literal in Unix temp paths.
template<size_t N,class... A>
int sprintf_s(char (&buf)[N],const char *fmt,A... a){return std::snprintf(buf,N,fmt,a...);}
#endif
unsigned long long virtualBytes=4ull<<30;
bool GlobalMemoryStatusEx(MEMORYSTATUSEX *m){m->ullAvailVirtual=virtualBytes;m->ullAvailPhys=8ull<<30;m->ullAvailPageFile=8ull<<30;return true;}
constexpr unsigned STREAM_IMAGES=128,STREAM_IMAGE_WORDS=4;
int Image_TrackBytes=0,locked=0;
unsigned clockMs=0;
struct Dvar {struct {int integer=1;bool enabled=false;}current;} setting;
auto *r_streamFreezeState=&setting,*r_stream=&setting,*com_waitForStreamer=&setting;
bool Sys_IsMainThread(){return true;}
bool R_IsRemoteScreenUpdateActive(){return true;}
bool R_StreamIsEnabled(){return true;}
unsigned Sys_Milliseconds(){return clockMs;}
void (*tick)()=nullptr;
void NET_Sleep(unsigned ms){assert(!locked);clockMs+=ms;if(tick)tick();}
void R_StreamAlloc_Lock(){assert(!locked++);}
void R_StreamAlloc_Unlock(){assert(!--locked);}
struct GfxImage { unsigned streaming,skippedMipLevels,baseSize; const char *name; struct {void *basemap;} texture; };
struct Pool { GfxImage entry; } images[STREAM_IMAGES];
struct XAssetHeader { GfxImage *image; };
constexpr int ASSET_TYPE_IMAGE=1;
struct Texture { int semantic; struct { GfxImage *image; } u; } texture[STREAM_IMAGES+2];
struct Material { int textureCount; Texture *textureTable; } material[STREAM_IMAGES+2];
struct Surface { Material *material; } surfaces[STREAM_IMAGES+100];
struct Model {unsigned numsurfs; Material **materialHandles;};
struct Instance {Model *model;};
struct World { int surfaceCount; struct { Surface *surfaces; Instance *smodelDrawInsts; unsigned smodelCount; } dpvs; } world;
struct { World *world; } rgp{&world};
struct { unsigned views,limit=5; } streamWindow;
struct Frontend { unsigned frame, initialLoadAllocFailures; bool preloadCancelled; unsigned imageUseBits[STREAM_IMAGE_WORDS],imageLoading[STREAM_IMAGE_WORDS],imageInitialBits[STREAM_IMAGE_WORDS]; int mainBufferSize=128*1024*1024; } streamFrontendGlob;
struct StreamUpdateCmd { Frontend *frontend; float viewPos[3], maxDistSq, distanceScale[2]; };
int r_stream_updateWorkerCmd;
void Sys_AddWorkerCmdInternal(int*,unsigned char*,int){assert(false);}
namespace BO1Clock { struct Clock { long long hz; }; Clock get(){return {1000};} long long read(){return 500;} }
char names[STREAM_IMAGES][32];
bool lowRoom=false;
const char *home=".";
const char *BO1_Home(){return home;}
bool BO1_LowTextureRoom(){return lowRoom;}
void BO1_Trace(const char *message){assert(std::strstr(message,"preloadHints=")||std::strstr(message,"preload waitMs="));}
Pool *DB_GetImageAtIndex(unsigned i){assert(i<STREAM_IMAGES);return &images[i];}
int DB_GetImageIndex(const GfxImage *image){
    for(unsigned i=0;i<STREAM_IMAGES;++i)if(image==&images[i].entry)return i;
    return -1;
}
const char *extraOwner=nullptr;
void BO1_EnumLevelImages(void(*fn)(XAssetHeader,const char *,void*),void *data){
    for(auto &slot:images)fn({&slot.entry},&slot==&images[127]?extraOwner:"common",data);
}
unsigned issued[STREAM_IMAGES],calls,bytes;
void R_Stream_AddImagePartImportance(int i,float importance){
    assert(importance>0.f && importance<.03f && unsigned(i)<STREAM_IMAGES);
    ++issued[i];++calls;bytes+=images[i].entry.baseSize;
}
#include "gfx_d3d/bo1_zone.inl"
using namespace ZoneHistory;
void fixture(unsigned size){
    BO1_ZoneClose();
    streamWindow.views=0;
    streamFrontendGlob={};
    std::memset(issued,0,sizeof issued);
    for(unsigned i=0;i<STREAM_IMAGES;++i){
        std::snprintf(names[i],sizeof names[i],"texture%u",i);
        images[i].entry={1,1,size,names[i]};
        texture[i]={2,{&images[i].entry}};
        material[i]={1,&texture[i]};
        surfaces[i]={&material[i]};
    }
    // No material references for the final image. One image in many surfaces.
    for(unsigned i=127;i<200;++i)surfaces[i]={&material[110]};
    world={200,{surfaces}};
}
bool marked(unsigned i){return streamFrontendGlob.imageInitialBits[i/32]&(1u<<(i&31));}
void idle(){
    calls=bytes=0;
    primeLoading();
    for(unsigned i=0;i<STREAM_IMAGES;++i)if(marked(i)){
        ++calls;bytes+=images[i].entry.baseSize;
    }
    assert(bytes<=s.budget && s.budget<=preloadBytes);
}
int main(){
    constexpr auto mb=bo1memory::MiB;
    streamFrontendGlob.mainBufferSize=1152*1024*1024;
    assert(loadingBudget()==1024*mb);
    assert(bo1memory::initialRoom(1152*mb,2600*mb,8ull<<30,8ull<<30)==1024*mb);
    assert(bo1memory::initialRoom(1152*mb,4096*mb,8ull<<30,320*mb)==0);
    assert(bo1memory::initialRoom(1152*mb,511*mb,8ull<<30,4096*mb)==0);
    assert(bo1memory::initialRoom(128*mb,3000*mb,8ull<<30,4096*mb)==64*mb);
    assert(bo1memory::initialRoom(1152*mb,3000*mb,640*mb,4096*mb)==0);
    for(unsigned v=0;v<=4096;v+=16){
        auto room=bo1memory::hostRoom(v*mb,8192*mb,8192*mb,true);
        auto warm=bo1memory::initialRoom(room,v*mb,8192*mb,8192*mb);
        assert(warm<=room && warm<=1024*mb && warm<=v*mb/2);
    }
    virtualBytes=960ull*1024*1024;
    assert(loadingBudget()==160*1024*1024);
    Image_TrackBytes=streamFrontendGlob.mainBufferSize-80*1024*1024;
    assert(loadingBudget()==40*1024*1024);
    Image_TrackBytes=0;virtualBytes=4ull<<30;
    fixture(1536*1024);
    streamFrontendGlob.mainBufferSize=24*1024*1024;
    BO1_ZoneOpen("mp_test",11);
    assert(s.seedCount==127 && s.seed[0].id==110 && s.seed[1].id==0);
    for(auto n:s.used)assert(n==0);
    lowRoom=true;idle();assert(!calls);lowRoom=false;
    streamFrontendGlob.preloadCancelled=true;idle();assert(!calls);
    streamFrontendGlob.preloadCancelled=false;
    streamFrontendGlob.initialLoadAllocFailures=1;idle();assert(!calls);
    streamFrontendGlob.initialLoadAllocFailures=0;
    for(int i=0;i<30;++i)idle();
    assert(calls==8 && s.warm==8 && s.warmBytes==12*1024*1024);
    clockMs=~100u;BO1_AwaitZoneImages();assert(clockMs==549u);
    readyCount=0;outstanding=1730;clockMs=0;
    tick=[](){if(!(clockMs%4)){++readyCount;--outstanding;}};
    BO1_AwaitZoneImages();assert(clockMs==6920 && readyCount==1730 && !outstanding);
    readyCount=0;outstanding=4096;clockMs=0;
    tick=[](){if(!(clockMs%100)){++readyCount;--outstanding;}};
    BO1_AwaitZoneImages();assert(clockMs==12000 && outstanding>0);
    // 530-image classic map with a steady 50 commits/sec. The original
    // 6500 ms deadline cut this off with 205 images still pending.
    readyCount=0;outstanding=530;clockMs=0;
    tick=[](){if(!(clockMs%20)){++readyCount;--outstanding;}};
    BO1_AwaitZoneImages();assert(clockMs==10600 && readyCount==530 && !outstanding);
    readyCount=0;outstanding=530;clockMs=0;
    tick=[](){if(clockMs<=7000 && !(clockMs%20)){++readyCount;--outstanding;}};
    BO1_AwaitZoneImages();assert(clockMs==7650 && outstanding==180);
    readyCount=0;outstanding=530;clockMs=0;
    tick=[](){if(!(clockMs%100)){++readyCount;--outstanding;}};
    BO1_AwaitZoneImages();assert(clockMs==6500 && outstanding==465);
    readyCount=0;outstanding=530;clockMs=0;
    tick=[](){if(!(clockMs%40)){++readyCount;--outstanding;}};
    BO1_AwaitZoneImages();assert(clockMs==12000 && outstanding==230);
    tick=nullptr;clockMs=0;
    fixture(32768);
    Material *skin=&material[127];
    Model model{1,&skin};
    Instance inst[]{ {&model},{nullptr} };
    world.dpvs.smodelDrawInsts=inst;world.dpvs.smodelCount=2;
    BO1_ZoneOpen("mp_extra",4);idle();
    assert(s.modelRefs==1 && marked(127) && s.warm==128);
    streamFrontendGlob.imageUseBits[3]|=1u<<31;idle();
    assert(!marked(127) && readyCount.load()==0);
    images[127].entry.skippedMipLevels=0;idle();assert(!readyCount.load());
    images[127].entry.texture.basemap=&model;idle();assert(readyCount.load()==1);
    streamFrontendGlob.imageLoading[3]=1u<<31;idle();assert(!readyCount.load());
    BO1_ZoneClose();for(auto bits:streamFrontendGlob.imageInitialBits)assert(!bits);
    fixture(32*1024);
    texture[0].semantic=11; // Water union.
    GfxImage foreign{1,1,1024,"outside_pool"};
    texture[1].u.image=&foreign;
    images[2].entry.streaming=3;
    images[3].entry.baseSize=0;
    images[4].entry.baseSize=8*1024*1024+1;
    images[5].entry.skippedMipLevels=0;
    images[6].entry.name=nullptr;
    BO1_ZoneOpen("mp_test",11);
    assert(s.seed[1].id==7);
    images[110].entry.name=names[15]; // Reused slot after enumeration.
    images[7].entry.baseSize*=2;
    for(int i=0;i<20;++i)idle();
    for(unsigned i=0;i<8;++i)assert(!marked(i));
    assert(!marked(110) && s.warm==120);
    streamWindow.views=1;
    prime();assert(!s.queued && !s.loading);
    prime();assert(!s.queued);
    prime();assert(s.queued==1 && issued[8]==1); // Idle hints may be deferred by the native queue.
    assert(!retention(STREAM_IMAGES));
    struct Entry { int id; float priority; };
    Entry list[]={{-1,.05f},{128,.05f},{9,std::numeric_limits<float>::quiet_NaN()},{127,.05f}};
    streamFrontendGlob.imageUseBits[0]=(1u<<8)|(1u<<9)|(1u<<10);
    streamFrontendGlob.imageLoading[0]=1u<<9;
    images[10].entry.name=names[15];
    images[8].entry.skippedMipLevels=0;
    images[8].entry.texture.basemap=&model;
    observe(list,4);
    assert(s.firstViewChecked && s.readyAtFirstView==1);
    streamFrontendGlob.imageLoading[0]=0;
    observe(list,4);
    assert(s.readyAtFirstView==1);
    assert(s.observations==2 && retention(127)>0.f);
    fixture(32*1024);
    BO1_ZoneOpen("mp_test",11);
    assert(s.seed[0].id==127); // Learned history above cold BSP count.
    streamWindow.views=1;prime();streamWindow.views=0;idle();
    assert(!calls && !s.loading); // Later menu pauses never restart load hints.
    const Map saved=s.data;
    char file[MAX_PATH];std::strcpy(file,s.file);
    BO1_ZoneClose();
    for(int bad=0;bad<4;++bad){
        Map disk=saved;
        if(bad==0)disk.world^=1;
        if(bad==1)disk.entry[0].heat=256;
        FILE *f=std::fopen(file,"wb");assert(f);
        assert(std::fwrite(&disk,bad==2?sizeof disk-1:sizeof disk,1,f)==1);
        if(bad==3)std::fputc(1,f);
        assert(!std::fclose(f));
        BO1_ZoneOpen("mp_test",11);
        assert(s.seed[0].id==110);
        BO1_ZoneClose();
    }
    home=nullptr;
    BO1_ZoneOpen("mp_test",11);idle();assert(calls>16);
    BO1_ZoneOpen("menu_frontend",11);idle();assert(!calls && !s.data.version);
    extraOwner="mp_test_dlc";
    BO1_ZoneOpen("maps/mp/mp_test.d3dbsp",11);assert(!s.zoneExtra);
    extraOwner="MP_TEST";
    BO1_ZoneOpen("maps/mp/mp_test.d3dbsp",11);
    assert(s.zoneExtra==1 && s.seed[s.seedCount-1].id==127);
    extraOwner=nullptr;
    world.surfaceCount=-1;
    BO1_ZoneOpen("mp_test",11);idle();assert(!calls);
    BO1_ZoneClose();
}
'''


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("src", type=Path, nargs="?", help="Optional expanded engine/src to check the integration")
    args = cli.parse_args()
    overlay = Path(__file__).resolve().parents[2] / "engine/overlay/src"
    if args.src:
        expanded = args.src / "gfx_d3d"
        relative = "gfx_d3d/bo1_zone.inl"
        assert (args.src / relative).read_text() == (overlay / relative).read_text()
        source = (expanded / "r_stream.cpp").read_text(encoding="utf-8")
        assert source.count("ZoneHistory::primeLoading();") == 1
        start = source.index("ZoneHistory::primeLoading();")
        assert "R_StreamUpdate_AddInitialImages(streamFrontendGlob.initialImageImportance);" in source[start:source.index("sortCmd.frontend", start)]
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        (root / "database").mkdir()
        (root / "database/db_registry.h").touch()
        sample = root / "test.cpp"
        big = HARNESS[:HARNESS.index("int main(){")].replace(
            "STREAM_IMAGES=128,STREAM_IMAGE_WORDS=4;", "STREAM_IMAGES=4128,STREAM_IMAGE_WORDS=129;")
        big += r"""
int main(){
    home=nullptr;
    fixture(256*1024);
    streamFrontendGlob.mainBufferSize=1152*1024*1024;
    for(unsigned i=0;i<STREAM_IMAGES;++i)surfaces[i]={&material[i]};
    world.surfaceCount=STREAM_IMAGES;
    BO1_ZoneOpen("maps/test.d3dbsp",1);idle();
    assert(s.seedCount==4128 && calls==4096 && s.warm==4096);
    assert(s.requested>preloadBytes && bytes==1024*1024*1024 && s.warmBytes==bytes);
    for(unsigned i=0;i<4096;++i){
        assert(marked(i));
        auto &img=images[i].entry;
        img.texture.basemap=&img;
        img.skippedMipLevels=0;
        streamFrontendGlob.imageUseBits[i/32]|=1u<<(i%32);
    }
    idle();
    assert(!calls && readyCount==4096 && outstanding==0);
    BO1_ZoneClose();
    puts("PASS 4128 simulated candidates, 4096 committed, exact 1 GiB byte limit");
}
"""
        for code in (HARNESS, big):
            sample.write_text(code, encoding="utf-8")
            binary = root / "test.exe"
            subprocess.run(["clang++", "-std=c++20", "-I", root, "-I", overlay,
                            sample, "-o", binary], check=True, cwd=root)
            subprocess.run([binary], check=True, cwd=root, timeout=20)
    print("PASS zone preload, cold/warm maps, CPU-side budgets, cancellation, invalid cache and recycled image slots")


if __name__ == "__main__":
    main()

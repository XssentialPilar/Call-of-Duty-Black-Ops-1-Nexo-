"""Compile and run the production visibility kernel with a small Win32 world.

Pass --previous /path/to/old/r_dpvs_static.cpp to time the previous leaf
kernel on the same batches. Timings are CPU microbenchmarks, not game FPS.
"""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile
from validate_secure_lan import compiler_environment

SUPPORT = r"""
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <bit>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <cmath>
#include <random>

struct DpvsPlane {float coeffs[4]; unsigned char side[3],pad;};
struct DpvsClipPlanes {DpvsPlane planes[16]; unsigned count;};
struct GfxAabbTree {
    float mins[3],maxs[3]; unsigned short childCount,surfaceCount,startSurfIndex,smodelIndexCount;
    unsigned short *smodelIndexes; int childrenOffset;
};
struct GfxCell {GfxAabbTree *aabbTree; int cullGroupCount; int *cullGroups;};
struct DpvsStaticCellCmd {const DpvsPlane *planes; GfxCell *cell; unsigned char planeCount; unsigned viewIndex;};
struct Model {float mins[3],maxs[3];};
struct Group {float mins[3],maxs[3]; int surfaceCount,startSurfIndex;};
struct Surface {float bounds[2][3];};
struct WorldDPVS {
    unsigned smodelCount,staticSurfaceCount;
    unsigned char *surfaceVisData[3],*smodelVisData[3];
    Surface *surfaces; Model *smodelInsts; Group *cullGroups; unsigned short *sortedSurfIndex;
} dw,*g_worldDpvs=&dw;
struct { unsigned surfaceCount; } brush;
struct World {decltype(brush)*models; int cullGroupCount;} world{&brush,4};
struct {World *world;} rgp{&world};
struct {bool drawWorld, drawSModels;} rg{true,true};
struct {float occluderPlanes[320][4]; int numOccluders;} dpvsGlob;
struct {int debugGlobals;} front,*frontEndDataOut=&front;
struct {struct{int integer;} current;} flag,*r_showPortals=&flag,*r_showOccluders=&flag,*r_showAabbTrees=&flag;
int colorCyan,colorOrange,colorYellow,colorBlue,colorGreen,colorLtYellow;
unsigned char *g_smodelVisData, *g_surfaceVisData;
void R_AddDebugBox(int*,const float*,const float*,int){assert(false);}
"""

LEGACY = r"""
#define LEGACY_TIMING
using _QWORD=uint64_t;
#define LODWORD(v) (((uint32_t*)&(v))[0])
#define HIDWORD(v) (((uint32_t*)&(v))[1])
#define COERCE_FLOAT(v) std::bit_cast<float>(uint32_t(v))
#define __PAIR64__(a,b) ((uint64_t(uint32_t(a))<<32)|uint32_t(b))
union Mask {unsigned v[4]; struct {unsigned packed;} unitVec[4];};
Mask g_keepXYZ={{~0u,~0u,~0u,0}};
"""

CHECKS = r"""
// Independent oracle evaluates the eight geometric corners, with no support
// mapping and no inherited clipping. Intersections keep the original index.
int oracle(const float *lo,const float *hi,const float (*p)[4]){
    bool full=true;
    for(int j=0;j<5;++j){
        bool any=false;
        for(int k=0;k<8;++k){
            const auto *q=p[j];
            const bool inner=q[0]*(k&1?hi[0]:lo[0])+q[1]*(k&2?hi[1]:lo[1])+
                             q[2]*(k&4?hi[2]:lo[2])-q[3]<0.f;
            full &= inner;any |= inner;
        }
        if(!any)return 0;
    }
    return full?2:1;
}
using BO1Cell::Candidates;
static Surface boxes[2049];
static std::mt19937 rng(9107);
int rnd(int limit){return int(rng()%(limit*2+1))-limit;}
void box(Surface &b){
    for(int j=0;j<3;++j){
        b.bounds[0][j]=float(rnd(17));
        b.bounds[1][j]=b.bounds[0][j]+float(rng()%12);
    }
}
void planes(unsigned n){
    for(unsigned i=0;i<n*5;++i){
        auto &p=dpvsGlob.occluderPlanes[i];
        p[0]=rnd(5); p[1]=rnd(5); p[2]=rnd(5); p[3]=rnd(50);
    }
}
void geometry(){
    for(unsigned n=0;n<=64;++n){
        planes(n);
        Candidates set(dpvsGlob.occluderPlanes,n);
        for(int trial=0;trial<512;++trial){
            Surface b; box(b);
            uint64_t partial=0;
            bool hidden=false;
            for(unsigned i=0;i<n;++i){
                const auto state=oracle(b.bounds[0],b.bounds[1],dpvsGlob.occluderPlanes+5*i);
                if(state==1)partial|=uint64_t(1)<<i;
                hidden |= state==2;
            }
            assert(hidden == bool(TestOccluders(b.bounds,n,dpvsGlob.occluderPlanes)));
            unsigned count=n;
            assert(hidden == BO1Cell::prune(b.bounds[0],b.bounds[1],set,count));
            assert(count<=n);
            uint64_t seen=0;
            for(unsigned i=0;i<n;++i){
                assert(set.order[i]<n);
                auto bit=uint64_t(1)<<set.order[i];
                assert(!(seen&bit));seen|=bit;
                if(!hidden)assert((i<count)==bool(partial&bit));
            }
        }
    }
    // First volume misses, last hides. Swapping cannot skip the last entry.
    for(int i=0;i<10;++i)dpvsGlob.occluderPlanes[i][3]=i<5?-10000.f:10000.f;
    Candidates pair(dpvsGlob.occluderPlanes,2);
    unsigned n=2;
    assert(BO1Cell::prune(boxes[0].bounds[0],boxes[0].bounds[1],pair,n));
    // A corner exactly on the wall belongs to the visible half-space.
    for(int i=0;i<10;++i)dpvsGlob.occluderPlanes[i][3]=0;
    assert(!TestOccluders(boxes[0].bounds,2,dpvsGlob.occluderPlanes));
    SYSTEM_INFO si;GetSystemInfo(&si);
    auto *pages=(char *)VirtualAlloc(nullptr,2*si.dwPageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    DWORD old;assert(pages && VirtualProtect(pages+si.dwPageSize,si.dwPageSize,PAGE_NOACCESS,&old));
    auto *last=(Surface*)(pages+si.dwPageSize-sizeof(Surface));
    box(*last);planes(64);Candidates all(dpvsGlob.occluderPlanes,64);
    unsigned count=64;
    assert(bool(TestOccluders(last->bounds,64,dpvsGlob.occluderPlanes))==
           BO1Cell::prune(last->bounds[0],last->bounds[1],all,count));
    assert(VirtualFree(pages,0,MEM_RELEASE));
    puts("PASS 33280 boxes against eight-corner oracle, siblings, capacity, contact and guard page");
}
void cameras(){
    unsigned short ids[]{0,1,2,3,1234};
    unsigned char visible[4]{},models[4]{};
    g_surfaceVisData=visible;g_smodelVisData=models;
    Group groups[4]{};
    for(int i=0;i<4;++i){
        groups[i].startSurfIndex=i;groups[i].surfaceCount=1;
        groups[i].mins[0]=i<2?-10:8; groups[i].maxs[0]=groups[i].mins[0]+1;
    }
    groups[1].surfaceCount=0;
    groups[3].surfaceCount=2;
    int order[]{0,1,-1,9,2,3};
    GfxCell cell{nullptr,6,order};
    dw.cullGroups=groups;dw.sortedSurfIndex=ids;dw.staticSurfaceCount=5;brush.surfaceCount=4;
    DpvsPlane p{{1,0,0,0},{12,4,8},0};
    DpvsStaticCellCmd cmd{&p,&cell,1,0};
    R_AddCellCullGroupsInFrustum(&cmd);
    assert(!visible[0]&&!visible[1]&&visible[2]&&visible[3]);
    Surface surfaces[4]{};
    Model instances[4]{};
    GfxAabbTree nodes[5]{};
    auto &root=nodes[0];root.mins[0]=-12;root.maxs[0]=12;root.childCount=4;
    root.childrenOffset=sizeof(GfxAabbTree);
    cell.aabbTree=nodes;dw.surfaces=surfaces;dw.smodelInsts=instances;dw.smodelCount=4;
    for(int i=0;i<4;++i){
        auto &leaf=nodes[1+i]; leaf.startSurfIndex=i;leaf.surfaceCount=leaf.smodelIndexCount=1;
        leaf.smodelIndexes=ids+i;
        leaf.mins[0]=surfaces[i].bounds[0][0]=instances[i].mins[0]=groups[i].mins[0];
        leaf.maxs[0]=surfaces[i].bounds[1][0]=instances[i].maxs[0]=groups[i].maxs[0];
    }
    dpvsGlob.numOccluders=0;
    for(int camera=0;camera<4;++camera){
        memset(visible,0,4);memset(models,0,4);
        p.coeffs[0]=camera&1?-1:1;p.side[0]=camera&1?0:12;
        assert(R_AddCellStaticSurfacesInFrustum(&cmd)==1);
        for(int i=0;i<4;++i)assert(visible[i]==(i<2?camera&1:!(camera&1)) && visible[i]==models[i]);
    }
    puts("PASS four opposing views, independent groups, model/surface visibility and invalid indices");
}

void scene(){
    // 4 cameras x 4 shadow/camera plane counts x 128 scenes. Compare the
    // complete recursive traversal with direct, unpruned per-object tests.
    constexpr int k=32;
    Surface surfaces[k]{};
    Model instances[k]{};
    GfxAabbTree nodes[k+1]{};
    unsigned short ids[k]{};
    unsigned char visible[k]{},models[k]{};
    g_surfaceVisData=visible; g_smodelVisData=models;
    brush.surfaceCount=dw.staticSurfaceCount=dw.smodelCount=k;
    dw.sortedSurfIndex=ids;dw.surfaces=surfaces;dw.smodelInsts=instances;
    auto &root=nodes[0];root.childCount=root.surfaceCount=root.smodelIndexCount=k;
    root.smodelIndexes=ids;root.childrenOffset=sizeof(GfxAabbTree);
    for(int i=0;i<3;++i){root.mins[i]=-30;root.maxs[i]=30;}
    GfxCell cell{nodes,0,nullptr};
    DpvsPlane p[16]{};
    DpvsStaticCellCmd cmd{p,&cell,1,0};
    int tested=0;
    for(int sample=0;sample<128;++sample){
        for(int i=0;i<k;++i){
            ids[i]=static_cast<unsigned short>(i);
            auto &leaf=nodes[i+1];
            leaf.startSurfIndex=i;leaf.surfaceCount=leaf.smodelIndexCount=1;
            leaf.smodelIndexes=ids+i;
            box(surfaces[i]);
            for(int j=0;j<3;++j){
                const float lo=surfaces[i].bounds[0][j],hi=surfaces[i].bounds[1][j];
                instances[i].mins[j]=lo; instances[i].maxs[j]=hi;
                leaf.mins[j]=lo-1;leaf.maxs[j]=hi+1;
            }
        }
        for(int camera=0;camera<4;++camera){
            dpvsGlob.numOccluders=(sample+camera)%65;
            planes(dpvsGlob.numOccluders);
            for(auto &plane:p){
                for(int j=0;j<3;++j){
                    plane.coeffs[j]=float(rnd(4));
                    plane.side[j]=4*j+(plane.coeffs[j]>0?12:0);
                }
                plane.coeffs[3]=float(1+rng()%100);
            }
            for(auto count:{0,1,6,16}){
                cmd.viewIndex=count==16?1:0;
                cmd.planeCount=count;
                memset(visible,0,k);memset(models,0,k);
                R_AddCellStaticSurfacesInFrustum(&cmd);
                for(int i=0;i<k;++i){
                    const auto &b=surfaces[i].bounds;
                    bool expected=true;
                    for(int j=0;j<count;++j){
                        bool any=false;
                        const auto *q=p[j].coeffs;
                        for(int n=0;n<8;++n)
                            any |= q[0]*b[n&1][0]+q[1]*b[(n>>1)&1][1]+q[2]*b[(n>>2)&1][2]+q[3]>0;
                        expected &= any;
                    }
                    if(!cmd.viewIndex)
                        for(int a=0;expected && a<dpvsGlob.numOccluders;++a)
                            expected &= oracle(b[0],b[1],dpvsGlob.occluderPlanes+5*a)!=2;
                    assert(visible[i]==unsigned(expected) && models[i]==unsigned(expected));
                    ++tested;
                }
            }
        }
    }
    printf("PASS %d model and surface pairs in randomized multi-view trees\n",tested);
}
#ifdef LEGACY_TIMING
using Leaf=char(__cdecl *)(const float(*)[3],int,float(*)[4]);
double time_leaf(Leaf fn,int n){
    using clock=std::chrono::steady_clock;
    double elapsed[11];int total=0;
    for(double &t:elapsed){
        const auto start=clock::now();
        for(int run=0;run<8;++run)
            for(int i=0;i<2048;++i)total+=fn(boxes[i].bounds,n,dpvsGlob.occluderPlanes);
        t=std::chrono::duration<double,std::micro>(clock::now()-start).count()/8;
    }
    printf("sum=%d ",total);std::sort(elapsed,elapsed+11);return elapsed[5];
}
void benchmark(){
    for(auto &b:boxes)box(b);
    for(int n:{1,4,16}){
        planes(n);
        // The last array member pads the legacy overread for this comparison.
        for(int i=0;i<2048;++i)
            assert(LegacyLeaf(boxes[i].bounds,n,dpvsGlob.occluderPlanes)==
                   TestOccluders(boxes[i].bounds,n,dpvsGlob.occluderPlanes));
        double before=time_leaf(LegacyLeaf,n);
        double after=time_leaf(TestOccluders,n);
        printf("%d volumes, 2048 boxes, median us: %.2f -> %.2f\n",n,before,after);
    }
}
#endif
int main(){
    static_assert(sizeof(void*)==4);
    geometry();cameras();scene();
#ifdef LEGACY_TIMING
    benchmark();
#endif
}
"""


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("src", type=Path)
    cli.add_argument("--previous", type=Path)
    cli.add_argument("--vcvars", type=Path)
    args = cli.parse_args()
    cpp = (args.src / "gfx_d3d/r_dpvs_static.cpp").read_text(encoding="latin1")
    setup = (args.src / "gfx_d3d/r_dpvs.cpp").read_text(encoding="latin1")
    start = setup.index("out = dpvsGlob.occluderPlanes;")
    assert setup.index("dpvsGlob.numOccluders >= capacity", start) < setup.index("(*out)[0]", start)
    kernel = cpp[cpp.index("namespace BO1Cell"):cpp.index("void __cdecl R_AddCellStaticSurfacesInFrustumCmd")]
    visit = cpp[cpp.index("static int R_VisitCellTree"):cpp.index("void __cdecl R_AddSkySurfacesDpvs")]
    previous = ""
    if args.previous:
        old = args.previous.read_text(encoding="latin1")
        leaf = old[old.index("char __cdecl TestOccluders("):old.index("float (*__cdecl TestOccludersPartial(")]
        previous = LEGACY + leaf.replace("TestOccluders(", "LegacyLeaf(")
    with tempfile.TemporaryDirectory() as tmp:
        wd = Path(tmp)
        env = compiler_environment(wd, args.vcvars)
        cl = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        assert cl, "Win32 compiler required"
        code = wd / "cells.cpp"
        code.write_text(SUPPORT + kernel + "double R_DpvsPlaneMinSignedDistToBox(const DpvsPlane *,const float *);\n" +
                        visit + previous + CHECKS, encoding="latin1")
        subprocess.run([cl, "/nologo", "/O2", "/std:c++20", "/EHsc", "/UNDEBUG", code], cwd=wd, env=env, check=True)
        subprocess.run([wd / "cells.exe"], cwd=wd, check=True, timeout=30)


if __name__ == "__main__":
    main()

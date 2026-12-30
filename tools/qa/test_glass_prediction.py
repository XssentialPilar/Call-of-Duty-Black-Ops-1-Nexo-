"""Run the actual server glass query and prediction code in an optimized x86 fixture."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from validate_secure_lan import compiler_environment

FIXTURE = r"""
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#define iassert assert
#define PROF_SCOPED(x)
struct Glass {
    unsigned index;
    float absmin[3], absmax[3], outlineAxis[3][3], outlineOrigin[3];
};
struct GlassServer {
    struct {struct {int i;} val;} state;
    Glass *glass;
};
struct {unsigned numGlasses; GlassServer glasses[1000];} svGlasses;
struct Vehicle { struct {float vel[3];} phys; };
struct Actor { struct {float vVelocity[3];} Physics; };
struct gentity_s {
    int physObjId;
    Vehicle *scr_vehicle;
    Actor *actor;
    struct {float absmin[3],absmax[3],currentOrigin[3];} r;
};
static Glass panes[1000];
static unsigned contacts, hits;
static bool contact=true;
static bool Flame_GetLocalClientSourceRange(){return true;}
static void Phys_ObjGetVelocities(int, float *v, float *){v[1]=200.f;}
static __declspec(noinline) bool SV_EntityContact(const float *a, const float *b, const gentity_s *) {
    ++contacts;
    for (int k=0;k<3;++k)assert(std::isfinite(a[k]) && a[k]<=b[k]);
    assert(std::fabs(a[2]+673.875f)<0.001f && std::fabs(b[2]+573.875f)<0.001f);
    return contact;
}
static void GlassSv_Touch(unsigned index,gentity_s *){assert(index<svGlasses.numGlasses);++hits;}
"""

CASES = r"""
int main() {
    static_assert(sizeof(void*)==4);
    Vehicle v{{0,200,0}};
    Actor a{{0,200,0}};
    gentity_s obj{0,&v,nullptr,{{-10,-37,-624},{10,-23,-623},{0,-30,-623}}};
    for(unsigned i=0;i<1000;i++){
        panes[i]={i,{-50,-1,-624.875f},{50,1,-622.875f},{{},{},{0,1,0}},{0,0,-624}};
        svGlasses.glasses[i].glass=&panes[i];
    }
    // The original release overwrote count with the bits of -673.875f.
    for(unsigned n : {0u,1u,2u,17u,1000u}){
        svGlasses.numGlasses=n;
        for(int src=0;src<3;src++){
            obj.physObjId=(src==1);
            obj.scr_vehicle=(src==0?&v:nullptr);
            obj.actor=(src==2?&a:nullptr);
            hits=contacts=0;
            GlassSv_PredictTouch(&obj);
            assert(hits==n && contacts==n);
        }
    }
    svGlasses.numGlasses=17;
    svGlasses.glasses[0].state.val.i=2;
    panes[2].absmin[0]=4000;
    hits=contacts=0;
    GlassSv_PredictTouch(&obj);
    assert(contacts==15 && hits==15);
    hits=contacts=0;contact=false;
    GlassSv_PredictTouch(&obj);
    assert(contacts==15 && !hits);
    contact=true;
    for(float speed : {100.f,-200.f,200.f}){
        a.Physics.vVelocity[1]=speed;
        obj.r.absmin[1]=-64;obj.r.absmax[1]=64;
        contacts=hits=0;
        GlassSv_PredictTouch(&obj);
        assert(contacts==15 && hits==(speed>100 ? 15 : 0));
    }
    contacts=hits=0;
    a.Physics.vVelocity[0]=std::numeric_limits<float>::quiet_NaN();
    GlassSv_PredictTouch(&obj);
    assert(!contacts && !hits);
    obj.actor=nullptr;
    GlassSv_PredictTouch(&obj);
    assert(!contacts && !hits);
    std::puts("PASS x86 glass prediction: all axes, 0/1/2/17/1000 panes, vehicle/physics/actor, broken, remote, contact, direction, speed, invalid motion");
}
"""


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("src", type=Path)
    p.add_argument("--vcvars", type=Path)
    args = p.parse_args()
    code = (args.src / "glass/glass_server.cpp").read_text(encoding="latin1")
    area = code[code.index("unsigned int __cdecl GlassSv_AreaGlasses"):code.index("void __cdecl GlassSv_ClipMoveTrace")]
    predict = code[code.index("float PREDICT_TIME"):code.index("void __thiscall GlassesServer::WriteSnapshotToClient")]
    with tempfile.TemporaryDirectory() as temp:
        wd = Path(temp)
        env = compiler_environment(wd, args.vcvars)
        cc = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        source = wd / "glass.cpp"
        source.write_text("#include <initializer_list>\n" + FIXTURE + area + predict + CASES, encoding="latin1")
        subprocess.run([cc, "/nologo", "/O2", "/std:c++20", "/EHsc", "/UNDEBUG", source],
                       cwd=wd, env=env, check=True)
        subprocess.run([wd / "glass.exe"], cwd=wd, timeout=30, check=True)


if __name__ == "__main__":
    main()

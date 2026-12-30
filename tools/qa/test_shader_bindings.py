"""Verify the real pixel shader argument path against scalar submission on x86."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from validate_secure_lan import compiler_environment

SETUP = r"""
#include <cassert>
#include <random>
#include <cstdio>
#include <cstring>
constexpr int CONST_SRC_CODE_COUNT_FLOAT4=197;
using Vec=float[4];
struct MaterialConstantDef { unsigned nameHash; Vec literal; };
struct Material { MaterialConstantDef *localConstantTable; unsigned constantCount; };
struct MaterialShaderArgument {
    unsigned type, dest;
    struct {
        unsigned codeSampler;
        const float *literalConst;
        struct {unsigned index, rowCount;} codeConst;
    } u;
};
struct Source { Vec constants[197]; };
struct Device { Vec data[224]; unsigned count; };
struct State {
    Material *material;
    struct { Device *device; } prim;
    unsigned long long pixelShaderConstState[256];
};
struct GfxCmdBufContext {State *state; Source *source;};
void R_HW_SetPixelShaderConstant(Device *d,unsigned dest,const float *v,unsigned rows){
    assert(dest+rows<=224 && rows>0);
    std::memcpy(d->data[dest],v,16*rows);
    ++d->count;
}
bool R_IsPixelShaderConstantUpToDate(GfxCmdBufContext c,const MaterialShaderArgument *a){
    auto &v=c.state->pixelShaderConstState[a->dest];
    if(v==a->u.codeConst.index+1)return true;
    v=a->u.codeConst.index+1;return false;
}
const float *R_GetCodeConstant(GfxCmdBufContext c,unsigned slot){return c.source->constants[slot];}
"""
CHECK = r"""
int main(){
    Source src{};
    Device real{},reference{};
    MaterialConstantDef table[16]{};
    std::mt19937 rng(19123);
    for(auto &row:src.constants)for(float &x:row)x=float(rng());
    for(int i=0;i<16;++i){
        table[i].nameHash=i+12;
        for(float &x:table[i].literal)x=float(rng());
    }
    Material mat{table,16};
    State a{&mat,{&real}},b{&mat,{&reference}};
    GfxCmdBufContext prod{&a,&src},ref{&b,&src};
    MaterialShaderArgument args[96]{};
    R_SetPassPixelShaderStableArguments(prod,0,nullptr);
    for(unsigned n=0;n<60000;++n){
        unsigned count=rng()%96, dest=rng()%224;
        for(unsigned i=0;i<count;++i){
            if(dest==224 || rng()%10==0)dest=rng()%224;
            auto &r=args[i];r.dest=dest++;
            r.type=4+rng()%4;
            if(r.type<5)continue;
            unsigned id=rng()%16;
            auto &val=b.pixelShaderConstState[r.dest];
            const float *row=nullptr;
            if(r.type==5){
                r.u.codeConst={rng()%197,1};
                if(R_IsPixelShaderConstantUpToDate(ref,&r)) continue;
                row=src.constants[r.u.codeConst.index];
            }else{
                val=~0ull;
                if(r.type==6){r.u.codeSampler=table[id].nameHash;row=table[id].literal;}
                else row=r.u.literalConst=src.constants[rng()%197];
            }
            R_HW_SetPixelShaderConstant(&reference,r.dest,row,1);
        }
        R_SetPassPixelShaderStableArguments(prod,count,args);
        assert(!std::memcmp(real.data,reference.data,sizeof real.data));
        assert(!std::memcmp(a.pixelShaderConstState,b.pixelShaderConstState,sizeof a.pixelShaderConstState));
    }
    assert(real.count<reference.count);
    args[0]={6,2};args[0].u.codeSampler=0xFFFF;
    args[1]={7,223};args[2]={7,224};args[3]={5,1};
    args[3].u.codeConst={197,1};
    auto old=real.count;
    R_SetPassPixelShaderStableArguments(prod,4,args);
    assert(real.count-old==2);
    for(int i:{2,223})for(float f:real.data[i])assert(f==0);
    mat.localConstantTable=nullptr;
    R_SetPassPixelShaderStableArguments(prod,1,args);
    puts("PASS 60000 material passes, constant cache, gaps, repeats, missing names, null table, bounds");
}
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", type=Path)
    parser.add_argument("--vcvars", type=Path)
    args = parser.parse_args()
    src = args.src.resolve() / "gfx_d3d"
    code = (src / "r_shade.cpp").read_text(encoding="latin1")
    i = code.index('#include "bo1_ps_batch.h"')
    end = code.index("void __cdecl R_SetPixelShaderConstantFromLiteral(", i)
    with tempfile.TemporaryDirectory() as temp:
        wd = Path(temp)
        env = compiler_environment(wd, args.vcvars)
        cc = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        (wd / "pass.cpp").write_text(SETUP+code[i:end]+CHECK, encoding="utf-8")
        subprocess.run([cc, "/nologo", "/O2", "/std:c++20", "/EHsc", "/UNDEBUG", f"/I{src}", "pass.cpp"],
                       cwd=wd, env=env, check=True)
        subprocess.run([wd / "pass.exe"], cwd=wd, check=True, timeout=30)


if __name__ == "__main__":
    main()

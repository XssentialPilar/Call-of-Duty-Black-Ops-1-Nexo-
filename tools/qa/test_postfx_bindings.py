"""Check production post-FX D3D9 call sequences using a CPU-only x86 mock."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile
from validate_secure_lan import compiler_environment


def fixture(src):
    smaa = (src / "gfx_d3d/bo1_scene_smaa.inl").read_text(encoding="utf-8")
    filmic = (src / "gfx_d3d/filmic/pass.inl").read_text(encoding="utf-8")
    guard = smaa[smaa.index("struct Guard {"):smaa.index("static bool draw(View &")]
    patterns = smaa[smaa.index("struct Pattern {"):smaa.index("// Compare the GPU")]
    upload = smaa[smaa.index("        const bool centered=finalScene"):smaa.index("        if (!draw(*v,v->edges.rt")]
    draws = filmic[filmic.index("    bool draw(IDirect3DSurface9"):filmic.index("\n};", filmic.index("    bool execute("))]
    assert "!guard.begin() || !guard.samplers(D3DTEXF_LINEAR,false)" in smaa
    return r'''
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <initializer_list>
#include <d3d9.h>
static_assert(sizeof(void*)==4);
struct Block {
    int applied=0;
    HRESULT Capture(){return S_OK;}
    HRESULT Apply(){++applied;return S_OK;}
} block;
struct Device {
    int calls=0,fail=0,samplers=0,fvfs=0,shaders=0,draws=0;
    DWORD states[4][20]{},fvf=0;
    IDirect3DVertexShader9 *vs=nullptr;
    float packed[24]{};
    int detached[4]{};
    HRESULT step(){return ++calls==fail?E_FAIL:S_OK;}
    HRESULT SetTexture(int i,void* v){assert(i>=0&&i<4);if(!v)++detached[i];return step();}
    HRESULT SetSamplerState(int i,D3DSAMPLERSTATETYPE k,DWORD v){
        assert(i>=0&&i<4);states[i][k]=v;++samplers;return step();
    }
    HRESULT SetPixelShaderConstantF(UINT i,const float*p,UINT n){
        assert(i==0&&(n==6||n==18));if(n==6)memcpy(packed,p,sizeof packed);return step();
    }
    HRESULT SetVertexShader(IDirect3DVertexShader9*p){vs=p;++shaders;return step();}
    HRESULT SetFVF(DWORD f){fvf=f;++fvfs;return step();}
    HRESULT DrawPrimitiveUP(D3DPRIMITIVETYPE,UINT,const void*,UINT){
        assert(vs==(IDirect3DVertexShader9*)1 && fvf==(D3DFVF_XYZ|D3DFVF_TEX1));
        ++draws;return step();
    }
#define SIMPLE(f) HRESULT f(...){return step();}
    SIMPLE(GetRenderTarget) SIMPLE(GetViewport) SIMPLE(GetScissorRect) SIMPLE(GetDepthStencilSurface)
    SIMPLE(SetDepthStencilSurface) SIMPLE(SetRenderTarget) SIMPLE(SetStreamSourceFreq) SIMPLE(SetRenderState)
    SIMPLE(SetViewport) SIMPLE(SetScissorRect) SIMPLE(StretchRect) SIMPLE(SetVertexShaderConstantF) SIMPLE(SetPixelShader)
#undef SIMPLE
} device;
struct { Device *device; } dx{&device};
namespace NexoSmaa {
Block *state=&block;
UINT mrtCount=1;
void drop(IDirect3DSurface9*){}
#define IDirect3DDevice9 Device
#define IDirect3DStateBlock9 Block
''' + guard + r'''
#undef IDirect3DDevice9
#undef IDirect3DStateBlock9
}
''' + patterns + r'''
struct View {int w,h;struct {bool tex;} history;};
bool pack(Device*d,View*v,int index,int count,int sample,bool finalScene,float previous,
          float sharpness,const float (&rows)[3][4]) {
''' + upload + r'''
    return true;
}
struct GfxBackEndData {bool splitscreen;int viewInfoCount,frameCount;};
struct GfxViewInfo {struct {struct {int x,y;} sceneViewport;} cullViewInfo;};
bool N4_BackgroundTest(){return false;}
struct ObjectProbe {IDirect3DSurface9 *rt;int slot,w,h;unsigned frame,select[2];};
struct Models {
    unsigned skins=1,rigids=1;
    bool apply(const GfxBackEndData*,const GfxViewInfo*,ObjectProbe*) {
        assert(device.vs==(IDirect3DVertexShader9*)2);
        return true;
    }
};
struct Pass {
    struct {unsigned attempts;} objectResults[4][2]{};
    int w=960,h=540,tw=48,th=27,count=1;
    Block* state=&block;
    struct {IDirect3DSurface9*rt;IDirect3DTexture9*tex;} color{},resolve{},vel{},tx{},ty{},nmax{};
    IDirect3DVertexShader9 *quad=(IDirect3DVertexShader9*)1,*mesh=(IDirect3DVertexShader9*)2;
    IDirect3DPixelShader9 *motion{},*object{},*horizontal{},*vertical{},*adjacent{},*gather[3]{};
''' + draws + r'''
};
int main() {
    for (int n:{3,4}) {
        const int calls=n==3?18:28;
        auto filter=n==3?D3DTEXF_LINEAR:D3DTEXF_POINT;
        for(int fail=0;fail<=calls;++fail){
            device={}; device.fail=fail;
            NexoSmaa::Guard g;g.textures=n;
            assert(g.samplers(filter,n==4)==(fail==0));
            assert(device.calls==(fail?fail:calls));
            if(fail)continue;
            for(int j=0;j<n;++j){
                auto s=device.states[j];
                assert(device.detached[j]==(n==4));
                assert(s[D3DSAMP_ADDRESSU]==D3DTADDRESS_CLAMP&&s[D3DSAMP_ADDRESSV]==D3DTADDRESS_CLAMP);
                assert(!s[D3DSAMP_SRGBTEXTURE]&&s[D3DSAMP_MIPFILTER]==D3DTEXF_NONE);
                assert(s[D3DSAMP_MINFILTER]==filter&&s[D3DSAMP_MAGFILTER]==filter);
            }
        }
    }
    float rows[3][4]={{1,-2,3,4},{5,6,7,8},{-9,10,11,12}};
    int tests=0;
    for (int slot=0;slot<4;++slot)for(int count:{1,2})for(int i=0;i+count<=7;++i)
    for(int sample=0;sample<count;++sample)for(bool last:{true,false})for(bool history:{true,false}){
        View v{1920-slot*319,1080-slot*179,{history}};device={};
        assert(pack(&device,&v,i,count,sample,last,.375f,.625f,rows));
        const bool center=last&&count==2;
        float expected[24]={1.f/v.w,1.f/v.h,float(v.w),float(v.h)};
        memcpy(expected+4,patterns[center?0:i+sample].idx,16);
        float opts[]={.375f,last&&history?.625f:0.f,float(sample),float(center)};
        memcpy(expected+8,opts,sizeof opts);memcpy(expected+12,rows,sizeof rows);
        assert(device.calls==1&&!memcmp(device.packed,expected,sizeof expected));++tests;
        device={};device.fail=1;assert(!pack(&device,&v,i,count,sample,last,.375f,.625f,rows));
    }
    int failures=0;
    for(bool objects:{false,true}){
        Pass p;Models m;GfxViewInfo view{};float c[72]{};D3DSURFACE_DESC desc{};
        int total=0;
        for(int fail=0;fail<=total;++fail){
            device={};block={};device.fail=fail;
            bool ok=p.execute(nullptr,&view,(IDirect3DSurface9*)1,nullptr,desc,c,0,objects?&m:nullptr,0);
            assert(ok==(fail==0));
            if(fail==0||fail>4)assert(block.applied==1);
            if(fail){++failures;continue;}
            assert(device.draws==5&&device.samplers==26);
            assert(device.shaders==(objects?3:1)&&device.fvfs==device.shaders);
            total=device.calls;
        }
    }
    printf("x86 post-FX OK: %d SMAA packets, 46 sampler failures, %d filmic failures\n",tests,failures);
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", type=Path, help="engine/src or engine/overlay/src")
    parser.add_argument("--vcvars", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        wd = Path(tmp)
        code = wd / "bindings.cpp"
        code.write_text(fixture(args.src), encoding="utf-8")
        env = compiler_environment(wd, args.vcvars)
        cl = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        subprocess.run([cl, "/nologo", "/std:c++20", "/O2", "/EHsc", code], cwd=wd, env=env, check=True)
        subprocess.run([wd / "bindings.exe"], cwd=wd, check=True, timeout=8)


if __name__ == "__main__":
    main()

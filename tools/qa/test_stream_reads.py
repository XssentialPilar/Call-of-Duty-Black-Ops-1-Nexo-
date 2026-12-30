"""Compile the real ten-slot scheduler and loader with deterministic I/O faults on Win32."""
from pathlib import Path
import argparse
import tempfile
import shutil
import subprocess

from validate_secure_lan import compiler_environment

FIXTURE = r"""
#include <windows.h>
#include <cassert>
#include <cstring>
#include <cstdio>
#define BO1_LOCAL_MODULES 1
struct Pic { unsigned char platform[2]; };
struct GfxImage {
    int category=3; const char *name="demo"; Pic picmip{}; int noPicmip=0,streaming=0,skippedMipLevels=7;
};
struct GfxImageFileHeader {
    int dimensions[3]={512,512,1};
    int fileSizeForPicmip[8]={128,96,72,60,54,52,50,49};
    unsigned short format=11, flags=16;
} header;
static_assert(sizeof(header)==48);
enum { FREE,STREAM_STATUS_QUEUED,STREAM_STATUS_INPROGRESS,STREAM_STATUS_FINISHED,STREAM_STATUS_CANCELLED };
struct pendingRequest {
    int status; GfxImage *image; bool highMip; unsigned char *buffer; int bufferSize;
} s_pendingRequests[10];
struct Result { Pic picmip; int noPicmip,streaming,skipped; } stagedMip[10];
struct Fast { struct { bool enabled=true; } current; } fast,*useFastFile=&fast;
static bool locked=false;
static int lastIdx,wake,files,inUse,opened;
static int size=128,headerRead=48,payloadLoss=0;
static bool failAlloc=false;
static unsigned char bytes[10][128];
static void R_StreamAlloc_Lock(){assert(!locked);locked=true;}
static void R_StreamAlloc_Unlock(){assert(locked);locked=false;}
static void Sys_WakeStream(){assert(!locked);++wake;}
static int Com_sprintf(char *s,int n,const char *f,const char*a,const char*b,const char*c){return snprintf(s,n,f,a,b,c);}
static bool Assert_MyHandler(...){assert(false);return false;}
static void Com_PrintError(...){}
static void Image_PrintTruncatedFileError(...){}
static bool Image_ValidateHeader(...){return true;}
static void Image_GetPicmip(GfxImage*, Pic *p){p->platform[1]=1;}
namespace bo1fx {
    static bool effect(const char*){return false;}
    static int initialBytes(int,int,int,int,int,int,int level,int *sizes,bool){return sizes[level]-48;}
}
static int FS_FOpenFileRead(const char*,int *f){
    assert(!locked && !files);
    ++opened; *f=1; files=(size>=0);return size;
}
static int FS_Read(unsigned char *to,int len,int){assert(files && len==48);memcpy(to,&header,len);return headerRead;}
static void FS_FCloseFile(int){assert(files==1);--files;}
static void* Z_TryVirtualAlloc(int length,const char*,int){
    assert(files && length>48 && length<=128 && inUse<10);
    return failAlloc?nullptr:bytes[inUse++];
}
static void Z_VirtualFree(unsigned char *p,int){assert(inUse && p==bytes[inUse-1]);--inUse;}
static int Image_ReadPayload(unsigned char*,int n,int,GfxImageFileHeader&,const char*){return n-payloadLoss;}
"""
CASES = r"""
int main(){
    GfxImage images[10];
    for(int start=0;start<10;start++)for(int mask=0;mask<1024;mask++){
        lastIdx=start; opened=inUse=wake=0;
        int count=0;
        for(int i=0;i<10;i++){
            int queued=(mask>>i)&1;
            count+=queued;
            s_pendingRequests[i]={queued,&images[i],bool(i&1),nullptr,0};
        }
        for(int i=0;i<10;i++){
            int slot=(start+i)%10;
            if(!((mask>>slot)&1))continue;
            auto &r=s_pendingRequests[slot];
            wake=0;
            R_StreamUpdate_ReadTextures();
            assert(r.status==STREAM_STATUS_FINISHED && !files && !locked);
            assert(wake==int(--count>0));
            assert(r.bufferSize==(slot&1?128:72));
            GfxImageFileHeader h;memcpy(&h,r.buffer,48);
            assert(h.dimensions[0]==(slot&1?512:128));
            assert(h.dimensions[1]==h.dimensions[0]);
            assert(stagedMip[slot].skipped==(slot&1?0:2));
            assert(images[slot].skippedMipLevels==7 && !images[slot].picmip.platform[1]);
        }
        int prev=opened;wake=0;R_StreamUpdate_ReadTextures();
        assert(prev==opened && !wake && !locked && !count);
    }
    inUse=0;
    for(int fault=0;fault<8;fault++){
        size=fault==0?-1:fault==1?48:fault==2?127:128;
        headerRead=fault==3?32:48;
        failAlloc=fault==4;
        payloadLoss=fault==5?1:0;
        header.fileSizeForPicmip[2]=fault==6?129:fault==7?48:72;
        auto &r=s_pendingRequests[4];
        r={STREAM_STATUS_QUEUED,&images[4],false,nullptr,0};
        R_StreamUpdate_ReadTextures();
        assert(!files && !inUse && !r.bufferSize && !r.buffer && r.status==STREAM_STATUS_CANCELLED && !locked);
        assert(images[4].skippedMipLevels==7);
    }
    puts("PASS 10240 queue states, high/low mip publication, 8 failed read cases");
}
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", type=Path)
    parser.add_argument("--vcvars", type=Path)
    args = parser.parse_args()
    root = args.src / "gfx_d3d"

    def body(file, start):
        code = (root / file).read_text(encoding="latin1")
        begin = code.index(start)
        return code[begin:code.index("\n}", begin)+2] + "\n"

    source = (FIXTURE + body("r_image_load_obj.cpp", "unsigned __int8 __cdecl Image_GetPcStreamedMips(")
              + body("r_image_load_obj.cpp", "char __cdecl Image_LoadToBuffer(")
              + body("r_stream.cpp", "void __cdecl R_StreamUpdate_ReadTextures()\n{") + CASES)
    with tempfile.TemporaryDirectory() as tmp:
        wd = Path(tmp)
        env = compiler_environment(wd, args.vcvars)
        cc = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        (wd / "test.cpp").write_text(source, encoding="utf-8")
        subprocess.run([cc, "/nologo", "/O2", "/std:c++20", "/EHsc", "/UNDEBUG", "test.cpp"],
                       cwd=wd, env=env, check=True)
        subprocess.run([wd / "test.exe"], cwd=wd, check=True, timeout=30)


if __name__ == "__main__":
    main()

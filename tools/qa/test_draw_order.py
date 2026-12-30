"""Compare x86 scene sort keys against the previous std::sort in both passes."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile
from validate_secure_lan import compiler_environment

FIXTURE = r"""
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <random>
#include <cstring>

static_assert(sizeof(void*)==4);
union GfxDrawSurf { unsigned long long packed; };
constexpr unsigned long long primaryMask = 0x3full << 58;
__declspec(noinline) void reference(GfxDrawSurf *list,int n,bool reverse){
    if (reverse)
        std::sort(list,list+n,[](const GfxDrawSurf &a,const GfxDrawSurf &b){return (a.packed ^ primaryMask) < (b.packed ^ primaryMask);});
    else
        std::sort(list,list+n,[](const GfxDrawSurf &a,const GfxDrawSurf &b){return a.packed < b.packed;});
}
"""
CHECKS = r"""
constexpr int largest=8193;
static GfxDrawSurf original[largest], sorted[largest], sample[largest];
static volatile unsigned long long sink;
void candidate(GfxDrawSurf *list,int n,bool reverse){
    if (reverse) R_ReverseSortDrawSurfs(list,n);
    else R_SortDrawSurfs(list,n);
}
double measure(int n, bool fast){
    const auto start = std::chrono::steady_clock::now();
    unsigned long long checksum = 0;
    const int repeats = 16384 / n;
    for (int rep=0;rep<repeats;++rep){
        std::memcpy(sample,original,n*sizeof(GfxDrawSurf));
        if (fast) candidate(sample,n,false);
        else reference(sample,n,false);
        checksum += sample[rep%n].packed;
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    sink = checksum;
    return std::chrono::duration<double,std::micro>(elapsed).count()/repeats;
}
int main(){
    std::mt19937_64 rng(11);
    int comparisons=0;
    for (int n : {0,1,2,31,32,33,47,48,49,63,64,65,127,128,255,256,511,512,513,1023,1024,1536,2047,2048,2049,4096,8192,8193}){
        for(int kind=0;kind<7;++kind){
            for (int i=0;i<n;++i){
                unsigned long long key=0;
                switch(kind){
                    case 0:key=0xFFFFFFFFFFFFFFFFULL; break;
                    case 1:key=i; break;
                    case 2:key=n-i; break;
                    case 3:key=((rng()%128)<<31) | i; break;
                    case 4:key=rng(); break;
                    case 5:key=(rng()%64)<<58; break;
                    case 6: // primary, prepass, material, fade and object ID
                        key=((rng()%64)<<58) | ((rng()%4)<<55) | ((rng()%4096)<<31) |
                            ((rng()%16)<<16) | (i%17); break;
                }
                original[i].packed=key;
            }
            for (bool reverse:{false,true}){
                std::memcpy(sorted,original,sizeof(sorted));
                std::memcpy(sample,original,sizeof(sample));
                reference(sorted,n,reverse);
                candidate(sample,n,reverse);
                assert(!std::memcmp(sample,sorted,sizeof(sorted)));
                ++comparisons;
            }
            if((n==256 || n==1024 || n==2048 || n==8192) && (kind==1 || kind==3 || kind==4)){
                double before[7],after[7];
                for(int i=0;i<7;++i){
                    const auto a=measure(n,i&1);
                    const auto expected=sink;
                    const auto b=measure(n,!(i&1));
                    assert(sink==expected);
                    before[i]=(i&1)?b:a;
                    after[i]=(i&1)?a:b;
                }
                std::sort(before,before+7);
                std::sort(after,after+7);
                printf("%d keys, %s: %.2f us -> %.2f us\n",n,kind==1?"sorted":kind==3?"materials":"random",before[3],after[3]);
            }
        }
    }
    printf("PASS %d lists (forward and descending primary keys)\n",comparisons);
}
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", type=Path)
    parser.add_argument("--vcvars", type=Path)
    args = parser.parse_args()
    src = args.src.resolve()
    with tempfile.TemporaryDirectory() as tmp:
        wd = Path(tmp)
        env = compiler_environment(wd, args.vcvars)
        compiler = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        assert compiler, "Win32 C++ compiler required"
        sample = wd / "draw.cpp"
        sort = (src / "gfx_d3d/r_drawsurf.cpp").read_text(encoding="utf-8")
        impl = sort[sort.index("// The packed draw surface"):sort.index("void __cdecl R_SortWorldSurfaces()")]
        sample.write_text(FIXTURE + impl + CHECKS, encoding="ascii")
        binary = wd / "draw.exe"
        subprocess.run([compiler, "/nologo", "/O2", "/std:c++20", "/EHsc", "/UNDEBUG", f"/I{src}",
                        sample, f"/Fe:{binary}"], env=env, cwd=wd, check=True)
        subprocess.run([binary], cwd=wd, check=True, timeout=30)


if __name__ == "__main__":
    main()

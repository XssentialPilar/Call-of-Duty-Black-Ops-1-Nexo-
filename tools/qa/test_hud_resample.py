"""Compare the Win32 HUD resampler to its full-frame reference, including scratch allocations."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile
from validate_secure_lan import compiler_environment

REFERENCE = """
    std::vector<Linear> row(dim*h);
    for(int x=0;x<dim;++x) {
        Coeff c;kernel(c,x,w,dim);
        for(int y=0;y<h;++y) {
            Linear p{};
            for(int i=0;i<4;++i) {
                auto s=src[y*w+c.i[i]];
                float a=c.t[i]*s.a;
                p.b+=a*s.b;p.g+=a*s.g;p.r+=a*s.r;p.a+=a;
            }
            row[y*dim+x]=p;
        }
    }
    const float radius=dim*(20.f/42.f);
    for(int y=0;y<height;++y) {
        Coeff c;kernel(c,y,h,height);
        for(int x=0;x<dim;++x) {
            Linear p{};
            for(int i=0;i<4;++i) {
                auto s=row[c.i[i]*dim+x];
"""

SETUP = r"""
#include <algorithm>
#include <cmath>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
static size_t pending=0,peak=0;
template<typename T> struct Tracked : std::vector<T> {
    explicit Tracked(size_t n):std::vector<T>(n) {
        pending+=this->capacity()*sizeof(T);
        peak=std::max(pending,peak);
    }
    ~Tracked(){pending-=this->capacity()*sizeof(T);}
};
"""

CHECK = r"""
static std::mt19937 rng(1107);
static int cases=0;
static size_t pixels=0;
static void check(int w,int h,int dim,int height,int face,int pattern=0){
    std::vector<Pixel> src(w*h);
    for(auto &p:src){
        p={static_cast<unsigned char>(rng()),static_cast<unsigned char>(rng()),
           static_cast<unsigned char>(rng()),static_cast<unsigned char>(rng())};
        if(pattern==1)p.a=0;
        if(pattern==2)p.a=255;
        if(pattern==3)p.a=(&p-src.data())%2?0:255;
    }
    std::vector<Pixel> old(dim*height), out(dim*height);
    peak=0;
    full(src.data(),w,h,old.data(),dim,height,face);
    size_t previous=peak;
    assert(!pending && previous==sizeof(Linear)*dim*h);
    peak=0;
    resample(src.data(),w,h,out.data(),dim,height,face);
    assert(!pending && peak<=previous && peak<=96u*dim);
    assert(!std::memcmp(old.data(),out.data(),out.size()*sizeof(Pixel)));
    if(h>=512)
        printf("PASS %dx%d -> %dx%d peak scratch vector bytes %zu -> %zu\n",
            w,h,dim,height,previous,peak);
    ++cases;pixels+=out.size();
}
int main(){
    static_assert(sizeof(void*)==4 && sizeof(Pixel)==4);
    for(int i=0;i<200;++i)
        check(2+rng()%90,2+rng()%100,1+rng()%150,1+rng()%150,-100,i%4);
    for(int h=2;h<=9;++h)check(33,h,128,128,15);
    for(int f=1;f<=4;++f)for(int p=0;p<4;++p)check(42,42,128,128,f,p);
    check(512,1024,1024,2048,-101);
    check(1024,512,2048,1024,-101);
    check(512,512,1024,1024,-1);
    printf("PASS %d cases, %zu pixels byte-identical\n",cases,pixels);
}
"""


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("src", type=Path)
    cli.add_argument("--vcvars", type=Path)
    args = cli.parse_args()
    cpp = (args.src / "gfx_d3d/bo1_sampling.inl").read_text(encoding="latin1")
    support = cpp[cpp.index("struct Pixel {"):cpp.index("static void resample(")]
    func = cpp[cpp.index("static void resample("):cpp.index("static void halfSize(")]
    before = func[:func.index("{")+1].replace("resample(", "full(")
    reference = before + REFERENCE + func[func.index("                float t=c.t[i];p.b+="):]
    source = SETUP + support + (reference + func).replace("std::vector<", "Tracked<") + CHECK
    with tempfile.TemporaryDirectory() as tmp:
        wd = Path(tmp)
        env = compiler_environment(wd, args.vcvars)
        compiler = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        if not compiler:
            raise RuntimeError("Win32 compiler missing")
        sample = wd / "resample.cpp"
        sample.write_text(source, encoding="utf8")
        subprocess.run([compiler, "/nologo", "/O2", "/EHsc", "/UNDEBUG", sample],
                       env=env, cwd=wd, check=True)
        subprocess.run([wd / "resample.exe"], cwd=wd, check=True, timeout=30)


if __name__ == "__main__":
    main()

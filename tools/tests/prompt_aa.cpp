#include "../../engine/overlay/src/gfx_d3d/bo1_prompt_aa.h"
#include "../../engine/overlay/src/ui/bo1_buttons.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#ifdef NDEBUG
#error Build the prompt tests with assertions enabled
#endif

using PixelBytes = std::vector<unsigned char>;

static int checkLevel(const PixelBytes& art, int n) {
    const int pitch = 4*n + 12;
    PixelBytes padded(n*pitch, 0xcd);
    for (int y=0; y<n; ++y)
        std::memcpy(padded.data()+y*pitch, art.data()+4*y*n, n*4);
    bo1pad::smoothCoverage(padded.data(), pitch, n);
    int delta=0, changed=0;
    for (int y=0; y<n; ++y) {
        for (int x=0; x<n; ++x) {
            const auto *src = &art[4*(y*n+x)];
            const auto *dst = &padded[y*pitch+4*x];
            if (src[3]>=24) assert(!std::memcmp(src, dst, 3));
            bool solid=true, empty=true;
            for (int j=std::max(0,y-1); j<=std::min(y+1,n-1); ++j)
                for (int i=std::max(0,x-1); i<=std::min(x+1,n-1); ++i) {
                    solid &= art[4*(j*n+i)+3]==255;
                    empty &= art[4*(j*n+i)+3]==0;
                }
            if (solid || empty) assert(!std::memcmp(src, dst, 4));
            delta += int(dst[3])-src[3];
            changed += dst[3]!=src[3];
        }
        for (int i=n*4; i<pitch; ++i) assert(padded[y*pitch+i]==0xcd);
    }
    assert(std::abs(delta)*2<=n*n);
    return changed;
}

static void testBank(const char *path,int first,int end,int expected) {
    std::ifstream f(path, std::ios::binary);
    assert(f);
    int levels=0, changes=0, touched=0;
    for (int tile=first; tile<end; ++tile) {
        char tag[9];
        bo1pad::encode(tile,tag);
        assert(bo1pad::iconId(tag+1)==unsigned(tile));
        PixelBytes art;
        int edges=0;
        for (int n=tile<bo1pad::fullTiles || tile>=bo1pad::legacyTiles?128:64; n>=4; n/=2) {
            if (n>=16) {
                art.resize(n*n*4);
                f.read(reinterpret_cast<char*>(art.data()), art.size());
                assert(f);
            } else {
                const auto original=art;
                bo1pad::reduceCoverage(art.data(), n*2);
                art.resize(n*n*4);
                for (int y=0; y<n; ++y) for (int x=0; x<n; ++x) {
                    const int off=(y*n+x)*4, a=4*(2*y*2*n+2*x);
                    int alpha=0, channels[3]={};
                    for (int i : {a,a+4,a+n*8,a+n*8+4}) {
                        alpha+=original[i+3];
                        for (int c=0; c<3; ++c) channels[c]+=original[i+c]*original[i+3];
                    }
                    assert(art[off+3]==(alpha+2)/4);
                    for (int c=0; c<3; ++c)
                        assert(art[off+c]==(alpha?(channels[c]+alpha/2)/alpha:0));
                }
            }
            edges+=checkLevel(art,n);
            ++levels;
        }
        changes+=edges;
        touched+=edges>0;
    }
    assert(f.peek()==std::char_traits<char>::eof() && levels==expected && changes>0);
    std::printf("%d tiles, %d levels, %d edge updates on %d tiles. OK\n",end-first,levels,changes,touched);
}
int main(int argc,char **argv){
    assert(argc==2 || argc==3);
    testBank(argv[1],0,bo1pad::legacyTiles,852);
    if(argc==3)testBank(argv[2],bo1pad::legacyTiles,bo1pad::tiles,1728);
}

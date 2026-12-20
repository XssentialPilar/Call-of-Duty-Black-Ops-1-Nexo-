#pragma once
#include <cstring>
namespace bo1fx {
// IWI stores DXT blocks from the smallest mip up. Use a prefix only when
// both the complete chain and its selected prefix match the file header.
// Requests for full detail, non-2D data and custom layouts stay unchanged.
inline int initialBytes(int bytes,int format,unsigned flags,int w,int h,int depth,
                        int skip,const int *sizes,bool high) {
    if(high || skip<=0 || skip>=8 || bytes<=0 || depth!=1 || !sizes ||
       !(flags&16) || (flags&15) || format<11 || format>13 ||
       w<=0 || h<=0 || w>16384 || h>16384 || (w&(w-1)) || (h&(h-1)) ||
       !(w>>skip) || !(h>>skip))return bytes;
    int total=0, prefix=0;
    for(int level=0;;++level) {
        const int blocks=((w+3)/4)*((h+3)/4)*(format==11?8:16);
        total+=blocks;
        if(level>=skip)prefix+=blocks;
        if(w==1 && h==1)break;
        if(w>1)w>>=1;
        if(h>1)h>>=1;
    }
    return sizes[0]==total+48 && sizes[skip]==prefix+48 && prefix>0 && prefix<bytes ? prefix:bytes;
}
enum Kind { Other, Blast, Blood, Impact, Particles, Count };
inline Kind effect(const char *name) {
    if(!name)return Other;
    if(strstr(name,"blood"))return Blood;
    if(strstr(name,"impact_") || strstr(name,"bullet_hole") || strstr(name,"scorch"))return Impact;
    const char *fx=strstr(name,"fxt_");
    if(!fx)return Other;
    if(strstr(fx,"exp_") || strstr(fx,"fire_") || strstr(fx,"explosion"))return Blast;
    if(strstr(fx,"spark") || strstr(fx,"debris") || strstr(fx,"smoke") ||
       strstr(fx,"muzzle") || strstr(fx,"tracer") || strstr(fx,"bullet_trail"))return Particles;
    return Other;
}
}

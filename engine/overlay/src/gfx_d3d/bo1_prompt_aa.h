#pragma once
#include <vector>
#include <cstring>

namespace bo1pad {
// Once per texture, on upload. Blur coverage at the silhouette and extend
// the rim colour into transparent texels so linear filtering has no black
// fringe. Opaque artwork, including the lettering, stays byte-for-byte intact.
inline void smoothCoverage(unsigned char *base,int pitch,int side){
    // Only three rows are needed. Keep them on the stack during LockRect
    // so memory pressure cannot interrupt an upload. The largest D-pad is 256.
    if(!base || side<2 || side>256 || pitch<side*4)return;
    unsigned char source[3][256*4];
    std::memcpy(source[0],base,4*side);
    const int amount=side<=16?4:side<=32?6:side<=64?8:10;
    for(int y=0;y<side;++y){
        if(y+1<side)std::memcpy(source[(y+1)%3],base+(y+1)*pitch,4*side);
        for(int x=0;x<side;++x){
            const auto *center=&source[y%3][4*x];
            auto *dst=base+y*pitch+x*4;
            unsigned sum=0,c[3]={};
            for(int j=-1;j<=1;++j){
                const int row=y+j<0?0:y+j>=side?side-1:y+j;
                for(int i=-1;i<=1;++i){
                    const int col=x+i<0?0:x+i>=side?side-1:x+i;
                    const auto *src=&source[row%3][4*col];
                    const unsigned weight=src[3]*(i?1:2)*(j?1:2);
                    sum+=weight;
                    if(center[3]<24)for(int k=0;k<3;++k)c[k]+=weight*src[k];
                }
            }
            if(!sum || sum==16*255)continue;
            if(center[3]<24)for(int k=0;k<3;++k)dst[k]=static_cast<unsigned char>((c[k]+sum/2)/sum);
            dst[3]=static_cast<unsigned char>((center[3]*(16-amount)*16+amount*sum+128)/256);
        }
    }
}
// Tiny HUDs also need alpha-weighted lower mip levels.
inline void reduceCoverage(unsigned char *data,int side){
    for(int y=0;y<side;y+=2)for(int x=0;x<side;x+=2){
        auto *in=data+4*(y*side+x);
        unsigned rgb[3]={},a=0;
        for(int row=0;row<2;++row)for(int col=0;col<2;++col){
            auto *p=in+4*(row*side+col);
            a+=p[3];
            for(int c=0;c<3;++c)rgb[c]+=p[3]*p[c];
        }
        auto *out=data+4*((y/2)*(side/2)+x/2);
        for(int c=0;c<3;++c)out[c]=static_cast<unsigned char>(a?(rgb[c]+a/2)/a:0);
        out[3]=static_cast<unsigned char>((a+2)/4);
    }
}
}

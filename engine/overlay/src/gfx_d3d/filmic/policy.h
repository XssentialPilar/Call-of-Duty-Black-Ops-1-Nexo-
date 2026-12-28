#pragma once
#include <bit>
#include <cmath>
#include <cstdint>
namespace NexoMotion {
// /fp:fast may assume no NaNs during floating-point comparisons. Check
// the IEEE-754 exponent as an integer before accepting external state.
inline bool finiteScalar(float v){
    return (std::bit_cast<std::uint32_t>(v)&0x7f800000u)!=0x7f800000u;
}
inline bool finiteScalar(double v){
    return (std::bit_cast<std::uint64_t>(v)&0x7ff0000000000000ull)!=0x7ff0000000000000ull;
}
struct Point {float x,y,z;};
// R_SkinXModelCmd subtracts the scene origin before writing both skin buffers.
// Restore it once per frame, before retaining the pose for the next view.
inline Point skinWorld(const float *xyz,const float *offset){
    return {xyz[0]+offset[0],xyz[1]+offset[1],xyz[2]+offset[2]};
}
inline bool validVelocity(unsigned packed){
    return (packed&0x7c00)!=0x7c00 && (packed&0x7c000000)!=0x7c000000;
}
inline bool changedVelocity(unsigned a,unsigned b){
    // The two half floats can each encode either sign of zero.
    if(!(a&0x7fff))a&=~0x8000u;
    if(!(a&0x7fff0000))a&=~0x80000000u;
    if(!(b&0x7fff))b&=~0x8000u;
    if(!(b&0x7fff0000))b&=~0x80000000u;
    return a!=b;
}
struct Options {
    int mode,quality,objects,normalized;
    float strength,angle,reference,radius,weapon,cut,nearLimit;
};
inline float exposure(const Options &o,float ms) {
    if(!o.mode || !finiteScalar(ms) || ms<=0.f || ms>150.f ||
       !finiteScalar(o.strength) || o.strength<=0.f || o.strength>2.f ||
       !finiteScalar(o.angle) || o.angle<=0.f || o.angle>360.f ||
       (o.normalized && (!finiteScalar(o.reference) || o.reference<24.f || o.reference>240.f)))return 0;
    float factor=o.normalized?1000.f/(o.reference*ms):1.f;
    return o.strength*o.angle/720.f*(factor<.25f?.25f:factor>2.5f?2.5f:factor);
}
inline int tile(float radius,int height){
    if(!finiteScalar(radius) || radius<=0.f || height<=0)return 1;
    const float k=radius*float(height)/1080.f+.5f;
    return k>=128.f?128:k<1.f?1:int(k);
}
inline bool continuous(unsigned frameDelta,unsigned ms,bool teleported,bool sameScene,
                       float displacement2,float cut,float facing,float fx,float fy){
    return frameDelta==1 && ms>0 && ms<=150 && !teleported && sameScene &&
        finiteScalar(displacement2) && finiteScalar(cut) && finiteScalar(facing) &&
        finiteScalar(fx) && finiteScalar(fy) && displacement2>=0.f && cut>0.f &&
        displacement2<cut*cut && facing>.70710678f && fx>.65f && fx<1.54f && fy>.65f && fy<1.54f;
}
inline bool product(const float (&a)[4][4],const float (&b)[4][4],float (&result)[4][4]){
    for(int i=0;i<4;i++)for(int j=0;j<4;j++){
        double n=0;
        for(int k=0;k<4;k++)n+=double(a[i][k])*b[k][j];
        if(!finiteScalar(n) || n < -1.e9 || n > 1.e9)return false;
        result[i][j]=float(n);
    }
    return true;
}
}

#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

// GJK uses float squared distances, not just finite coordinates. This check
// must survive fast-math and x87 excess precision in the collision units.
namespace NexoContact {
inline bool finite(float x) {
    std::uint32_t bits;
    std::memcpy(&bits,&x,sizeof bits);
    return (bits & 0x7f800000u) != 0x7f800000u;
}
template<class Vector> inline bool bounded(const Vector &v) {
    return finite(v.x*v.x + v.y*v.y + v.z*v.z);
}
inline bool usable(float lengthSquared) {
    return finite(lengthSquared) && lengthSquared > 1.0e-12f;
}
template<class Vector> inline bool normal(const Vector &v) {
    return usable(v.x*v.x + v.y*v.y + v.z*v.z);
}
template<class Vector> inline bool normalize(Vector &v) {
    const float len2=v.x*v.x+v.y*v.y+v.z*v.z;
    if(!usable(len2))return false;
    const float scale=1.0f/std::sqrt(len2);
    v.x*=scale; v.y*=scale; v.z*=scale;
    return normal(v);
}
template<class Brush> inline bool hasHull(const Brush &b) {
    if(!b.numsides || !b.verts || !b.numverts)return false;
    // The streaming loader supplies authored axial bounds even if a brush
    // has no usable polytope. Keep the same box path as an axial-only brush.
    for(unsigned i=0;i<b.numverts;++i){
        const auto *p=b.verts[i];
        for(unsigned j=0;j<3;++j){
            if(!finite(p[j]) || p[j]<b.mins[j]-1.0f || p[j]>b.maxs[j]+1.0f)return false;
        }
    }
    return true;
}
}

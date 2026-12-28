#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

// GJK uses float squared distances, not just finite coordinates. This check
// must survive fast-math and x87 excess precision in the collision units.
namespace NexoContact {
// This arena is shared by two features, their hulls and the intersection.
// Check space before advancing the cursor. Callers commit only the portion
// they used, so a rejected polygon cannot invalidate the closest-point path.
template<class T, class Heap>
inline T *scratchStart(Heap *heap, std::size_t count) noexcept {
    if (!heap || !heap->m_buffer_start || !count) return nullptr;
    const auto begin = reinterpret_cast<std::uintptr_t>(heap->m_buffer_start);
    const auto cur = reinterpret_cast<std::uintptr_t>(heap->m_buffer_cur);
    const auto end = reinterpret_cast<std::uintptr_t>(heap->m_buffer_end);
    if (cur < begin || cur > end) return nullptr;
    const auto padding = (std::uintptr_t(0) - cur) & (alignof(T) - 1);
    if (padding > end - cur || count > (end - cur - padding) / sizeof(T)) return nullptr;
    heap->m_buffer_cur += padding;
    return reinterpret_cast<T *>(heap->m_buffer_cur);
}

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

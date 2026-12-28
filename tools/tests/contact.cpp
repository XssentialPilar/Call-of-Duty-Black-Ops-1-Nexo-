#include "../../engine/overlay/src/physics/bo1_contact.h"
#include <bit>
#include <initializer_list>
#include <cassert>
#include <cstdio>

struct V {float x,y,z;};
struct Brush {
    int numsides, numverts;
    float (*verts)[3];
    float mins[3],maxs[3];
};
int main() {
    using namespace NexoContact;
    // Observed point from the failing 24-vertex MP contact, not a NaN.
    const float bad = std::bit_cast<float>(0xff4f4f4fu);
    assert(NexoContact::finite(bad));
    V v{bad,5,1};
    assert(!bounded(v) && !normal(v) && !normalize(v));
    for(auto bits : {0x7fc00001u,0xff800000u,0x7f800000u}) {
        v={1,std::bit_cast<float>(bits),0};
        assert(!bounded(v) && !normalize(v));
    }
    v={0,0,0};
    assert(!normalize(v));
    v={3,4,0};
    assert(normalize(v) && std::abs(v.x-.6f)<.00001f && std::abs(v.y-.8f)<.00001f);
    float vertices[24][3]{};
    Brush b{8,24,vertices,{-20,-20,-20},{20,20,20}};
    assert(hasHull(b));
    for(auto &p:vertices) for(auto &x:p) {
        x=bad; assert(!hasHull(b));
        x=20.01f; assert(hasHull(b));
        x=22; assert(!hasHull(b));
        x=0;
    }
    b.numsides=0; assert(!hasHull(b));
    b.numsides=8; b.verts=nullptr; assert(!hasHull(b));
    std::puts("24 vertices / 3 axes, GJK overflow, normals, finite checks OK");
}

#ifdef NDEBUG
#error This test requires assertions
#endif
#include "../../engine/overlay/src/ui/bo1_fit.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {
struct Placement {
    float realViewportSize[2], realViewportBase[2];
    float scaleVirtualToReal[2], scaleRealToVirtual[2], scaleVirtualToFull[2];
};

struct Rect { float left, top, right, bottom; };
unsigned canvases, hits;

// ScrPlace_ApplyRect (alignment 2) and the matching ApplyX/Yinverse.
// Hardware coordinates include the viewport origin and high-resolution scale.
float draw(const Placement &p, int axis, float value, float hires) {
    return ((value * p.scaleVirtualToReal[axis] + .5f * p.realViewportSize[axis])
            + p.realViewportBase[axis]) * hires;
}
float inverse(const Placement &p, int axis, float pixel, float hires) {
    return (pixel / hires - p.realViewportBase[axis] - .5f * p.realViewportSize[axis])
            * p.scaleRealToVirtual[axis];
}

void target(const Placement &p, float hires, Rect area) {
    assert(area.right > area.left && area.bottom > area.top);
    for (int axis = 0; axis < 2; ++axis) {
        const float lo = axis ? area.top : area.left;
        const float hi = axis ? area.bottom : area.right;
        const float start = draw(p, axis, lo, hires);
        const float end = draw(p, axis, hi, hires);
        const float origin = p.realViewportBase[axis] * hires;
        assert(start >= origin && end <= origin + p.realViewportSize[axis] * hires);
        assert(std::abs(inverse(p, axis, start, hires) - lo) < .003f);
        assert(std::abs(inverse(p, axis, end, hires) - hi) < .003f);

        // Integer click at each end and in the middle of the drawn rectangle.
        // Sample adjacent outside pixels to catch offset and inverse-scale errors.
        const float first = std::floor(start) + 1.f;
        const float last = std::ceil(end) - 1.f;
        assert(first <= last);
        for (float px : {first, std::floor((start + end) * .5f), last}) {
            const float local = inverse(p, axis, px, hires);
            assert(local >= lo - .003f && local <= hi + .003f);
        }
        assert(inverse(p, axis, first - 2.f, hires) < lo);
        assert(inverse(p, axis, last + 2.f, hires) > hi);
    }
    ++hits;
}

void exercise(float width, float height, float sx, float sy, float hires, bool offset) {
    const float x = offset ? 913.f : 0.f, y = offset ? 521.f : 0.f;
    const Placement source{{width, height}, {x, y}, {sx, sy}, {1.f/sx, 1.f/sy},
                           {width/640.f, height/480.f}};
    const auto p = NexoFit::canvas(source);
    const float factor = NexoFit::factor(width, height, sx, sy);
    assert(factor > 0.f && factor <= 1.f);
    const float xr = p.scaleVirtualToReal[0], yr = p.scaleVirtualToReal[1];
    assert(std::abs(xr/sx - factor) < .00001f && std::abs(yr/sy - factor) < .00001f);
    assert(xr * 676.f <= width + .002f && yr * 464.f <= height + .002f);
    if (factor < 1.f)
        assert(std::abs(xr * 676.f - width) < .002f || std::abs(yr * 464.f - height) < .002f);
    for (int k = 0; k < 2; ++k) {
        assert(p.realViewportSize[k] == source.realViewportSize[k]);
        assert(p.realViewportBase[k] == source.realViewportBase[k]);
        assert(p.scaleVirtualToFull[k] == source.scaleVirtualToFull[k]);
        assert(std::abs(p.scaleRealToVirtual[k] * p.scaleVirtualToReal[k] - 1.f) < .00001f);
    }
    // Online panel art, tab boundaries, ten visible rows and four footer buttons.
    target(p, hires, {-330,-224,330,204});
    constexpr float tab[] = {-280,-191,-83,1,136,280};
    for (int i=0; i<5; ++i) target(p, hires, {tab[i],-166,tab[i+1],-142});
    for (int i=0; i<10; ++i) target(p, hires, {-279,-103+21.f*i,279,-82+21.f*i});
    target(p, hires, {-280,186,-201,218});
    target(p, hires, {-165,186,-67,218});
    target(p, hires, {-45,186,97,218});
    target(p, hires, {105,186,280,218});
    // Public-profile keyboard, including edge keys, field, OK and Back.
    target(p, hires, {-176,-67,176,-36});
    for (int row=0; row<6; ++row)
        for (int col=0; col<10; ++col)
            target(p, hires, {-165+33.f*col,4+24.f*row,-135+33.f*col,25+24.f*row});
    target(p, hires, {-275,189,-184,218});
    target(p, hires, {-178,189,-80,218});
    ++canvases;
}
}

int main() {
    assert(NexoFit::factor(0,480,1,1) == 1.f);
    assert(NexoFit::factor(640,-1,1,1) == 1.f);
    assert(NexoFit::factor(640,480,0,1) == 1.f);
    assert(NexoFit::factor(640,480,1,-1) == 1.f);
    assert(NexoFit::factor(676,464,1,1) == 1.f);
    assert(NexoFit::factor(1352,928,1,1) == 1.f);
    struct Size { float w, h; };
    const Size resolutions[] = {
        {640,480}, {800,600}, {1280,960}, {1280,800}, {1920,1200}, {1280,720},
        {1920,1080}, {3840,2160}, {2560,1080}, {3440,1440}, {5120,1440},
        {720,1280}, {1080,1920}, {960,600}, {1920,600}, {853,479}, {901,1601}
    };
    for (auto size : resolutions) {
        const float sx = size.w/640.f, sy = size.h/480.f;
        const float uniform = std::min(sx, sy);
        for (float hires : {1.f, 1.25f, 1.5f, 2.f})
            for (bool offset : {false,true}) {
                for (float gain : {.5f, 1.f, 1.25f, 2.f}) {
                    const float scale = gain * uniform;
                    exercise(size.w, size.h, scale, scale, hires, offset);
                }
                exercise(size.w, size.h, sy, sy, hires, offset);
                exercise(size.w, size.h, sx, sy, hires, offset);
            }
    }
    std::printf("PASS %u-bit centered canvas: %u placements, %u rectangle hit tests\n",
                unsigned(sizeof(void*) * 8), canvases, hits);
}

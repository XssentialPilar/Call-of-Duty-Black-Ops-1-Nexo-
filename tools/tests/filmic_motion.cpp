// Offline C++20 checks. Uses the renderer's policy directly; the pixel-space
// calculations below are a CPU reference for filmic.hlsl, not GPU readback.
#include "../../engine/overlay/src/gfx_d3d/filmic/policy.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
using namespace NexoMotion;
constexpr Options defaults{1, 1, 0, 1, 1, 180, 60, 24, .35f, 128, 12};
constexpr float invalid = std::numeric_limits<float>::quiet_NaN();
constexpr float inf = std::numeric_limits<float>::infinity();
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); std::exit(1); } } while (false)
bool near(float a, float b) { return std::abs(a - b) < .00001f; }

void shutter() {
    auto o = defaults;
    for (float ms : {-1.f, 0.f, 151.f, inf, invalid}) CHECK(exposure(o, ms) == 0);
    // At constant speed, the half-trail in pixels stays fixed across refresh rates.
    for (float fps : {24.f, 30.f, 60.f, 90.f, 120.f, 144.f}) {
        const float ms = 1000.f / fps;
        CHECK(near(exposure(o, ms) * ms, 250.f / 60.f));
    }
    CHECK(near(exposure(o, 150), .0625f));
    CHECK(near(exposure(o, 1), .625f));
    o.reference = 120;
    CHECK(near(exposure(o, 1000.f / 60), .125f));
    o.normalized = 0;
    CHECK(near(exposure(o, 1), .25f) && near(exposure(o, 150), .25f));
    o.angle = 360;
    o.strength = 1.5f;
    CHECK(near(exposure(o, 16), .75f));
    o.strength = 0;
    CHECK(exposure(o, 16) == 0);
    o = defaults;
    o.angle = 0;
    CHECK(exposure(o, 16) == 0);
    o = defaults;
    o.mode = 0;
    CHECK(exposure(o, 16) == 0);
}

void history() {
    auto valid = [](unsigned delta = 1, unsigned ms = 16, bool jumped = false, bool same = true,
                    float d2 = 0, float facing = 1, float fx = 1, float fy = 1) {
        return continuous(delta, ms, jumped, same, d2, defaults.cut, facing, fx, fy);
    };
    CHECK(valid(1, 1) && valid(1, 150));
    CHECK(!valid(0) && !valid(2) && !valid(1, 0) && !valid(1, 151));
    CHECK(!valid(1, 16, true) && !valid(1, 16, false, false));
    CHECK(valid(1, 16, false, true, 128 * 128 - 1, .708f, .651f, 1.539f));
    CHECK(!valid(1, 16, false, true, 128 * 128));
    CHECK(!valid(1, 16, false, true, invalid));
    CHECK(!valid(1, 16, false, true, 0, .70710678f));
    for (float ratio : {.65f, 1.54f, invalid}) {
        CHECK(!valid(1, 16, false, true, 0, 1, ratio, 1));
        CHECK(!valid(1, 16, false, true, 0, 1, 1, ratio));
    }
}

using Mat = float[4][4];
using Vec = std::array<float, 4>;
Vec transform(Vec v, const Mat& m) {
    Vec r{};
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 4; ++i) r[j] += v[i] * m[i][j];
    return r;
}

void matrices() {
    // HLSL mul(row, reproj): inverse-current, then previous. Translation
    // and anisotropic projection do not commute. Test all four columns.
    Mat inverse{{1,0,0,0}, {0,1,0,0}, {0,0,1,0}, {3,-4,5,1}};
    Mat previous{{2,0,0,0}, {0,3,0,0}, {0,0,1,1}, {0,0,-1,0}};
    Mat combined{};
    CHECK(product(inverse, previous, combined));
    Vec p{2, 1, 7, 1};
    Vec expected{10, -9, 11, 12};
    CHECK(transform(p, combined) == expected);
    CHECK(transform(transform(p, inverse), previous) == expected);
    // Double accumulation must retain a small residual between large terms.
    Mat a{{1.e8f, 1, -1.e8f, 0}}, b{{1}, {1}, {1}};
    CHECK(product(a, b, combined) && combined[0][0] == 1);
    for (float n : {invalid, inf, -inf, 2.e9f, -2.e9f}) {
        previous[3][3] = n;
        CHECK(!product(inverse, previous, combined));
    }
}

void poses() {
    // The skin cache is rebased once against the host. The same world point
    // must remain fixed for a stationary guest when only the host moves.
    const float host0[]{2048,-4096,24}, host1[]{2056,-4104,28};
    const float local0[]{6,10,22}, local1[]{-2,18,18}, moved[]{-1,18,18};
    const Point a=skinWorld(local0,host0), b=skinWorld(local1,host1), c=skinWorld(moved,host1);
    CHECK(a.x==2054 && a.y==-4086 && a.z==46);
    CHECK(a.x==b.x && a.y==b.y && a.z==b.z);
    Mat guest{{1,0,0,0},{0,1,0,0},{0,0,1,1},{-2050,4082,-25,-24}};
    const auto first=transform({a.x,a.y,a.z,1},guest);
    const auto next=transform({b.x,b.y,b.z,1},guest);
    const auto animated=transform({c.x,c.y,c.z,1},guest);
    CHECK(first==next && next[3]==22);
    CHECK(near(animated[0]/animated[3]-next[0]/next[3],1.f/22.f));
    CHECK(animated[1]==next[1] && animated[2]==next[2]);
    // Negative zero and NaN/Inf must not count as evidence of movement.
    CHECK(!changedVelocity(0x80008000u,0) && !changedVelocity(0x80003c00u,0x3c00u));
    CHECK(changedVelocity(0x3c00u,0xbc00u) && changedVelocity(0x3c000000u,0x40000000u));
    CHECK(validVelocity(0x7bfffbffu));
    for(unsigned v:{0x7c00u,0xfc00u,0x7e00u,0x7c000000u,0xfe000000u})CHECK(!validVelocity(v));
}

struct XY { float x, y; };
XY halfTrail(XY ndc, float w, float h, float scale = 1) {
    const float e = exposure(defaults, 1000.f / 60) * scale;
    const float x = ndc.x * .5f * w * e, y = ndc.y * -.5f * h * e;
    const float d2 = x*x + y*y;
    if (!(d2 >= .0625f && d2 < 1.e16f)) return {};
    const float gain = std::min(1.f, tile(defaults.radius, int(h)) / std::sqrt(d2));
    return {x * gain, y * gain};
}

void reprojection() {
    // One world unit of camera travel in a 90-degree horizontal FOV.
    // The two projected points should differ by 512 / depth pixels at 1024 px.
    Mat inverse{{1,0,0,0}, {0,1,0,0}, {0,0,0,-1}, {0,0,1,1}};
    Mat previous{{1,0,0,0}, {0,1,0,0}, {0,0,1,1}, {1,0,-1,0}};
    Mat reproj{};
    CHECK(product(inverse, previous, reproj));
    for (float depth : {8.f, 16.f, 32.f, 64.f}) {
        const float z = 1.f - 1.f / depth;
        const auto old = transform({.25f, -.5f, z, 1}, reproj);
        CHECK(old[3] > .00001f);
        const auto motion = halfTrail({.25f-old[0]/old[3], -.5f-old[1]/old[3]}, 1024, 768);
        CHECK(near(motion.x, -128.f / depth) && motion.y == 0);
    }
    previous[3][0] = 0;
    CHECK(product(inverse, previous, reproj));
    const Vec stationary{.25f, -.5f, .875f, 1};
    CHECK(transform(stationary, reproj) == stationary);
}

void viewports() {
    CHECK(tile(2, 120) == 1 && tile(27, 540) == 14 && tile(48, 4320) == 128);
    CHECK(tile(24, 540) == 12 && tile(24, 1080) == 24 && tile(24, 2160) == 48);
    for (XY size : {XY{1024,768}, XY{1920,1080}, XY{3440,1440}, XY{961,541}, XY{540,960}}) {
        const auto [w,h] = size;
        const XY ndc{16/w, -16/h};
        const auto [x,y] = halfTrail(ndc, w, h);
        CHECK(near(x, 2) && near(y, 2));
        CHECK(near(halfTrail(ndc, w, h, defaults.weapon).x, .7f));
        CHECK(halfTrail(ndc, w, h, 0).x == 0);
        const auto [u,v] = halfTrail({-600/w, -800/h}, w, h);
        const float k = float(tile(defaults.radius, int(h)));
        CHECK(near(u, -.6f * k) && near(v, .8f * k));
    }
    // Quarter-pixel dead zone is radial, with an inclusive lower edge.
    CHECK(halfTrail({1.999f/1024,0}, 1024,768).x == 0);
    CHECK(near(halfTrail({2.f/1024,0}, 1024,768).x, .25f));
    CHECK(near(halfTrail({1.5f/1024,1.5f/768}, 1024,768).y, -.1875f));
    for (float bad : {invalid, inf, 1.e9f}) {
        const XY result = halfTrail({bad, .1f}, 1024,768);
        CHECK(result.x == 0 && result.y == 0);
    }
}
}

int main() {
    shutter();
    history();
    matrices();
    poses();
    reprojection();
    viewports();
    std::puts("Filmic motion: shutter, cuts, projection, split skin poses, half vectors and pixel-space reference passed.");
}

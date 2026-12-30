"""Check BSP camera, decal and sunlight visibility on x86 without booting the game."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from validate_secure_lan import compiler_environment


TEST = r"""
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <random>
#include "gfx_d3d/bo1_bsp_visibility.h"

static_assert(sizeof(void*) == 4);
using namespace BO1Bsp;
constexpr unsigned count = 32768;
static unsigned char flags[count + 1];
static unsigned casters[count / 32];
static unsigned long long ranges, receivers;

void check(const unsigned char *bytes, unsigned begin, unsigned end, const unsigned *filter)
{
    VisibleSurfaces cursor(bytes, begin, end, filter);
    unsigned got = 0;
    for (unsigned i = begin; i < end; ++i)
    {
        if (!bytes[i] || (filter && !(filter[i >> 5] & (1u << (i & 31)))))
            continue;
        assert(cursor.next(got) && got == i);
    }
    assert(!cursor.next(got));
    ++ranges;
}

void testGuardPage()
{
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    const auto size = info.dwPageSize;
    auto *p = static_cast<unsigned char *>(VirtualAlloc(nullptr, size*2, MEM_RESERVE, PAGE_NOACCESS));
    assert(p && VirtualAlloc(p, size, MEM_COMMIT, PAGE_READWRITE));
    std::fill_n(p, size, 0xff);
    for (unsigned n = 1; n <= 160; ++n)
    {
        auto *mask = reinterpret_cast<unsigned *>(p + size) - (n + 31)/32;
        for (unsigned begin = 0; begin <= n; ++begin)
            check(p + size - n, begin, n, mask);
    }
    assert(VirtualFree(p, 0, MEM_RELEASE));
}

double I_fres(float value) { return 1.0 / value; }
// MODEL_INVERSE
void testModelLod()
{
    std::minstd_rand rng(64);
    for (int i = 0; i < 100000; ++i)
    {
        const float scale = (int(rng()%20000)-1000)*.001f;
        const float adjusted = float(rng()%32768);
        const float base = float(rng()%32768);
        const double inv = R_InstanceLodInverse(scale);
        const float reference = scale >= 1 ? scale : 1.f;
        assert(float(inv * adjusted) == float(I_fres(reference) * adjusted));
        assert(float(inv * base) == float(I_fres(reference) * base));
    }

    // The old sun pass assigned the previous model's scale to the next
    // instance's cull distance. An eightfold prop must not hide its neighbor.
    float size[] = {8, 1, 2, .125f};
    unsigned order[] = {0,1,2,3};
    do
    {
        const float viewScale = 1.5f;
        unsigned char seen[4]{1,1,1,1};
        VisibleSurfaces visible(seen,0,4);
        unsigned i, visited = 0;
        while (visible.next(i))
        {
            const float originDist = 100.f * viewScale + 25.f;
            assert(originDist < 200.f);
            const float lodDist = float(R_InstanceLodInverse(size[order[i]]) * originDist);
            assert(lodDist == 175.f / (std::max)(size[order[i]], 1.f));
            seen[i] = 0;
            ++visited;
        }
        assert(visited == 4);
    } while (std::next_permutation(order, order + 4));
    puts("PASS 100000 model inverse comparisons, 24 mixed-scale permutations");
}

void testReceivers()
{
    std::minstd_rand rng(42);
    for (const unsigned res : {512u, 1024u, 2048u, 4096u})
    {
        for (const float ratio : {4.f, 4.f/0.75f, 8.f})
        {
            const float sample = .25f;
            const float farSample = sample * ratio;
            const float limit = static_cast<float>(static_cast<double>(res)*farSample);
            assert(projectionDistance(res, sample, ratio) == limit);
            for (int i = 0; i < 8000; ++i)
            {
                float bounds[2][3], d[3];
                for (int axis = 0; axis < 3; ++axis)
                {
                    d[axis] = (int(rng()%201)-100)*.01f;
                    bounds[0][axis] = float(int(rng()%8192)-4096);
                    bounds[1][axis] = bounds[0][axis]+float(rng()%512);
                }
                const float origin = float(int(rng()%8192)-4096);
                ShadowReceivers view(d, origin, limit);
                bool outside = true;
                for (unsigned corner = 0; corner < 8; ++corner)
                {
                    float depth = 0;
                    for (unsigned axis = 0; axis < 3; ++axis)
                        depth += d[axis]*bounds[(corner>>axis)&1][axis];
                    outside &= depth - origin > limit;
                }
                assert(view.outside(bounds) == outside);
                ++receivers;
            }
        }
    }
    const float front[3] = {1,0,0}, back[3] = {-1,0,0};
    const float box[2][3] = {{11,0,0}, {20,1,1}};
    assert(!ShadowReceivers(front, 1, 10).outside(box)); // boundary is inclusive
    assert(ShadowReceivers(front, 0, 10).outside(box));
    assert(!ShadowReceivers(back, 0, 10).outside(box));  // another camera
}

using Walk = unsigned (*)(const unsigned char *, const unsigned *, unsigned);
__declspec(noinline) unsigned scalar(const unsigned char *bytes, const unsigned *mask, unsigned begin)
{
    unsigned sum = 0;
    for (unsigned i = begin; i < count; ++i)
        if (bytes[i] && (!mask || (mask[i>>5] & (1u << (i&31)))))
            sum += i;
    return sum;
}
__declspec(noinline) unsigned packed(const unsigned char *bytes, const unsigned *mask, unsigned begin)
{
    unsigned i, sum = 0;
    VisibleSurfaces cursor(bytes, begin, count, mask);
    while (cursor.next(i))
        sum += i;
    return sum;
}

static volatile unsigned sink;
double measure(Walk walk)
{
    unsigned checksum = 0;
    const auto start = std::chrono::steady_clock::now();
    constexpr unsigned runs = 48;
    for (unsigned i = 0; i < runs; ++i)
        checksum += walk(flags+1, (i & 1) ? nullptr : casters, i & 31u);
    const auto elapsed = std::chrono::steady_clock::now() - start;
    sink = checksum;
    return std::chrono::duration<double, std::micro>(elapsed).count()/runs;
}
int main()
{
    std::minstd_rand rng(731);
    check(nullptr, 7, 7, nullptr);
    check(nullptr, 8, 7, nullptr);
    for (unsigned density : {0u, 3u, 15u, 50u, 100u})
    {
        for (auto &word : casters)
            word = (rng() << 1) ^ rng();
        for (auto &byte : flags)
            byte = rng()%100 < density ? static_cast<unsigned char>(rng()%255+1) : 0;
        for (unsigned begin = 0; begin < 67; ++begin)
            for (unsigned len = 0; len < 129; ++len)
            {
                check(flags+1, begin, begin+len, nullptr);
                check(flags+1, begin, begin+len, casters);
            }
        check(flags+1, 0, count, nullptr);
        check(flags+1, 0, count, casters);
        double before[9], after[9];
        for (unsigned r = 0; r < 9; ++r)
        {
            const auto a = measure((r&1) ? packed : scalar);
            const unsigned reference = sink;
            const auto b = measure((r&1) ? scalar : packed);
            assert(reference == sink);
            before[r] = (r&1) ? b : a;
            after[r] = (r&1) ? a : b;
        }
        std::sort(before,before+9);
        std::sort(after,after+9);
        printf("32768 surfaces, %3u%% visible: scalar %.2f us, packed %.2f us (median, traversal only)\n",
            density, before[4], after[4]);
    }
    testGuardPage();
    testReceivers();
    testModelLod();
    printf("PASS %llu ordered ranges including guard-page tails, %llu projected bounds\n", ranges, receivers);
}
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("src", type=Path, help="Prepared engine src directory")
    parser.add_argument("--vcvars", type=Path)
    args = parser.parse_args()
    src = args.src.resolve()
    gfx = src / "gfx_d3d"
    workers = (gfx / "r_dpvs_static.cpp").read_bytes()
    draws = (gfx / "r_add_bsp.cpp").read_bytes()
    assert b"R_CalcSurfaceNoDynamicShadow" not in workers
    assert b"surfaceMaterials[32 *" not in workers
    assert draws.count(b"while (visible.next(sortedSurfIndex))") == 4
    assert b"drawSurf.fields.noDynamicShadow = receivers.outside(surface->bounds)" in draws
    with tempfile.TemporaryDirectory() as tmp:
        wd = Path(tmp)
        env = compiler_environment(wd, args.vcvars)
        compiler = shutil.which("cl.exe", path=next(v for k, v in env.items() if k.upper() == "PATH"))
        assert compiler, "Win32 C++ compiler required"
        sample = wd / "visibility.cpp"
        models = (gfx / "r_add_staticmodel.cpp").read_text(encoding="utf-8")
        assert models.count("while (visibleModels.next(") == 2
        shadow = models.split("void __cdecl R_AddAllStaticModelSurfacesRangeSunShadow(")[1]
        shadow = shadow.split("void __cdecl R_SkinStaticModelsShadowForLod(")[0]
        assert "const float viewScale = g_lodParms->ramp[0].scale;" in shadow
        assert "Vec3Distance(inst->placement.origin, origin) * viewScale + bias;" in shadow
        assert "baseDist = R_InstanceLodInverse(inst->placement.scale) * originDist;" in shadow
        start = models.index("static inline double R_InstanceLodInverse(")
        end = models.index("void __cdecl R_AddAllStaticModelSurfacesCamera(", start)
        sample.write_text(TEST.replace("// MODEL_INVERSE", models[start:end]), encoding="ascii")
        binary = wd / "visibility.exe"
        subprocess.run([compiler, "/nologo", "/O2", "/std:c++20", "/EHsc", "/UNDEBUG", f"/I{src}",
                        sample, f"/Fe:{binary}"], env=env, cwd=wd, check=True)
        subprocess.run([binary], cwd=wd, check=True, timeout=30)


if __name__ == "__main__":
    main()

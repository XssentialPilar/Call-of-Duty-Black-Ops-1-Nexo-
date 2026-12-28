"""Run extracted production collision methods against guarded x86 scratch buffers.

Usage: python tools/qa/validate_contact_scratch.py PATH/TO/engine/src
Requires i686-w64-mingw32-g++ (LLVM-MinGW) and Windows x86 execution.
"""
from pathlib import Path
import subprocess
import sys
import tempfile

physics = Path(sys.argv[1]).resolve() / "physics"


def impl(file, head):
    text = (physics / file).read_text(encoding="latin1")
    start = text.index(head)
    return text[start:text.index("\n}", start) + 2]


preamble = r"""
#include "bo1_contact.h"
#include <cassert>
#include <algorithm>
#include <limits>
struct alignas(16) phys_vec3 { float x, y, z, w; };
struct phys_vec2 { float x, y; };
struct alignas(16) contact_manifold_mesh_point { phys_vec3 m_p; phys_vec2 m_contact_p; };
struct phys_memory_heap { char *m_buffer_start, *m_buffer_end, *m_buffer_cur; };
struct phys_mat44;
"""
declaration = impl("phys_contact_manifold.h", "struct __declspec(align(16)) phys_contact_manifold")
declaration = declaration.replace("__declspec(align(16))", "alignas(16)")
declaration = declaration[:declaration.index("    void add_feature_point")] + r"""
    void add_feature_point(const phys_vec3 *);
    void __thiscall comp_feature_normal();
    void __thiscall set_get_feature_params(const phys_vec3 *, const phys_vec3 *, float, float);
};
"""
methods = [
    impl("phys_contact_manifold.cpp", "void __cdecl feature_qsort("),
    impl("phys_contact_manifold.cpp", "void __thiscall phys_contact_manifold::comp_feature_normal("),
    impl("phys_collision.cpp", "void __thiscall phys_contact_manifold::set_get_feature_params("),
    impl("phys_colgeom.cpp", "void phys_contact_manifold::add_feature_point("),
]
tests = r"""
int main() {
    using Point = contact_manifold_mesh_point;
    static_assert(sizeof(void*) == 4 && sizeof(Point) == 32 && sizeof(phys_contact_manifold) == 96);
    constexpr int fit = 2 * (sizeof(Point) + sizeof(Point*));
    alignas(16) char bytes[256];
    phys_memory_heap heap{};
    phys_contact_manifold m{};
    m.m_allocator = &heap;
    const phys_vec3 a{-1,0,0}, b{1,0,0}, c{0,1,0}, zero{}, up{0,0,1};
    auto reset = [&](int length, int skip, const phys_vec3 &n) {
        std::fill_n(bytes, sizeof(bytes), 'G');
        heap = {bytes, bytes+length, bytes+skip};
        m.set_get_feature_params(&zero, &n, .1f, .01f);
        assert(!m.m_list_mesh_point_count && !m.m_list_sorted_mesh_point && !m.m_list_contact_point);
        m.add_feature_point(&a);
        m.add_feature_point(&b);
    };
    // Reuse the manifold after both successful and failed allocations.
    for (int skip=0; skip<16; ++skip) {
        int aligned = skip ? 16 : 0;
        for (int length=fit+aligned; length>=skip; --length) {
            reset(length, skip, up);
            m.comp_feature_normal();
            assert(heap.m_buffer_cur <= heap.m_buffer_end);
            assert(m.m_list_mesh_point_count == (length==fit+aligned ? 2 : 0));
            if (m.m_list_mesh_point_count) {
                assert(heap.m_buffer_cur == heap.m_buffer_end);
                assert(m.m_feature_normal.z == 1.f);
            }
            for (int i=0; i<aligned; ++i) assert(bytes[i]=='G');
            for (int i=length; i<256; ++i) assert(bytes[i]=='G');
        }
    }
    reset(fit, 0, up);
    m.add_feature_point(&c); // a partial triangle is not a valid segment
    m.comp_feature_normal();
    assert(!m.m_list_mesh_point_count && !m.m_list_mesh_point);
    reset(fit, 0, zero);
    assert(m.m_list_mesh_point_count==2);
    m.comp_feature_normal();
    assert(!m.m_list_mesh_point_count && !m.m_list_sorted_mesh_point);
    reset(256, 0, up);
    m.add_feature_point(&c);
    m.comp_feature_normal();
    assert(m.m_list_mesh_point_count==3 && NexoContact::normal(m.m_feature_normal));
    auto saved = heap.m_buffer_cur;
    assert(!NexoContact::scratchStart<Point>(&heap, std::numeric_limits<size_t>::max()));
    assert(heap.m_buffer_cur == saved);
    heap.m_buffer_end = bytes;
    assert(!NexoContact::scratchStart<Point>(&heap, 1));
    assert(heap.m_buffer_cur == saved);
}
"""
with tempfile.TemporaryDirectory(prefix="nexo-contact-") as tmp:
    root = Path(tmp)
    cpp = root / "contact.cpp"
    exe = root / "contact.exe"
    cpp.write_text("\n".join([preamble, declaration, *methods, tests]), encoding="utf-8")
    subprocess.run(["i686-w64-mingw32-g++", "-std=c++20", "-O2", "-static", "-I",
                    physics, cpp, "-o", exe], check=True)
    subprocess.run([exe], check=True, timeout=15)
print("PASS x86 contact scratch: alignment, exact fit, short buffers, invalid normal, reuse, guards")

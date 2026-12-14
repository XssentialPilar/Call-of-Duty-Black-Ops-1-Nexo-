#pragma once
#include <cstring>
#include <xanim/dobj.h>

// An animated decal stores a model-local bone, while the pose and visibility
// mask use indices in the whole (possibly rebuilt) DObj.
namespace MarkBones
{
    inline bool visible(int first, int local, int count, int total, const unsigned int *hidden)
    {
        if (!hidden || first < 0 || local < 0 || local >= count || total > 160 ||
            first > total - count) return false;
        const int index = first + local;
        return !(hidden[index >> 5] & (0x80000000u >> (index & 31)));
    }

    // Inspect IEEE bits: the Release build can assume finite floats under /fp:fast.
    inline bool finite(float value)
    {
        unsigned int bits;
        static_assert(sizeof(bits) == sizeof(value));
        std::memcpy(&bits, &value, sizeof(bits));
        return (bits & 0x7f800000u) != 0x7f800000u;
    }
    inline bool valid(const DObjAnimMat &m)
    {
        for (float q : m.quat) if (!finite(q)) return false;
        for (float p : m.trans) if (!finite(p)) return false;
        return finite(m.transWeight) && (m.quat[0] != 0 || m.quat[1] != 0 ||
                                         m.quat[2] != 0 || m.quat[3] != 0);
    }
}

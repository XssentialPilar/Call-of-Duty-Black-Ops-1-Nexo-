#pragma once

#include <bit>
#if defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2) || defined(__SSE2__)
#include <emmintrin.h>
#endif

namespace BO1Bsp
{
// DPVS writes one byte per surface. Only the optional caster filter is a
// bitset, with the least significant bit corresponding to the first surface.
// The camera and shadow passes consume this after the static workers finish.
class VisibleSurfaces
{
    const unsigned char *visibility;
    const unsigned *casters;
    unsigned first, end, base = 0, pending = 0;

    void readWord()
    {
        base = first & ~31u;
#if defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2) || defined(__SSE2__)
        if (base == first && end - first >= 32)
        {
            const auto zero = _mm_setzero_si128();
            const auto a = _mm_loadu_si128(reinterpret_cast<const __m128i *>(visibility + first));
            const auto b = _mm_loadu_si128(reinterpret_cast<const __m128i *>(visibility + first + 16));
            const unsigned low = _mm_movemask_epi8(_mm_cmpeq_epi8(a, zero));
            const unsigned high = _mm_movemask_epi8(_mm_cmpeq_epi8(b, zero));
            pending = ~(low | (high << 16));
            first += 32;
        }
        else
#endif
        {
            // Partial words at either edge must not read outside the range.
            do
            {
                pending |= unsigned(visibility[first] != 0) << (first - base);
                ++first;
            } while (first < end && (first & 31u));
        }
        if (casters && pending)
            pending &= casters[base >> 5];
    }

public:
    VisibleSurfaces(const unsigned char *bytes, unsigned beginSurface,
                    unsigned endSurface, const unsigned *filter = nullptr)
        : visibility(bytes), casters(filter), first(beginSurface), end(endSurface) {}

    bool next(unsigned &index)
    {
        while (!pending)
        {
            if (first >= end)
                return false;
            readWord();
        }
        index = base + std::countr_zero(pending);
        pending &= pending - 1u;
        return true;
    }
};

// Match the native projection's draw distance even on the first single-view
// frame, where R_SetupSunShadowMapProjection runs AFTER BSP submission.
inline float projectionDistance(unsigned resolution, float nearSample, float partitionRatio)
{
    const float farSample = nearSample * partitionRatio;
    return static_cast<float>(static_cast<double>(resolution) * farSample);
}

// Nearest projected corner of the AABB, with the same arithmetic order as
// the split-camera and static-model paths. Compute signs once per view range.
class ShadowReceivers
{
    float x, y, z, origin, distance;
    unsigned i, j, k;
public:
    ShadowReceivers(const float *direction, float originProjection, float maxDistance)
        : x(direction[0]), y(direction[1]), z(direction[2]),
          origin(originProjection), distance(maxDistance), i(x < 0), j(y < 0), k(z < 0) {}

    bool outside(const float (&bounds)[2][3]) const
    {
        const float depth = bounds[i][0] * x + bounds[j][1] * y + bounds[k][2] * z - origin;
        return depth > distance;
    }
};
}

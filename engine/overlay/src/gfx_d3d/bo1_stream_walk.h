#pragma once
#include <bit>
#include <cstddef>
#if defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1) || defined(__SSE__)
#include <xmmintrin.h>
#endif

// The streaming query has finished writing these arrays before the combine
// pass. Visit in ascending asset order, including bit 31 in every word.
namespace BO1StreamWalk {
template<std::size_t Count, std::size_t Words, class Visit>
inline void marked(const unsigned (&words)[Words],Visit visit){
    static_assert(Words*32==Count);
    for(unsigned i=0;i<Words;++i)
        for(unsigned bits=words[i];bits;bits&=bits-1u)
            visit(i*32u+std::countr_zero(bits));
}
template<std::size_t Count, std::size_t Words, class Visit>
inline void materials(const float (&priority)[Count],const unsigned (&prevent)[Words],Visit visit){
    static_assert(Words*32==Count);
    for(unsigned i=0;i<Words;++i){
        const unsigned base=i*32u;
        unsigned bits=0;
#if defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1) || defined(__SSE__)
        // The pool is not necessarily aligned. Ordered lanes and the unordered
        // not-equal predicate preserve the original scalar != 0 test.
        const auto zero=_mm_setzero_ps();
        for(unsigned k=0;k<32;k+=4){
            const auto values=_mm_loadu_ps(priority+base+k);
            bits|=unsigned(_mm_movemask_ps(_mm_cmpneq_ps(values,zero)))<<k;
        }
#else
        for(unsigned k=0;k<32;++k)if(priority[base+k]!=0.f)bits|=1u<<k;
#endif
        for(bits&=~prevent[i];bits;bits&=bits-1u)
            visit(base+std::countr_zero(bits));
    }
}
}

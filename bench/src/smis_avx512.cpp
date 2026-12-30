// The pairwise kernels of RapidsAtHKUST/SubgraphMatching, compiled for AVX-512. See
// smis_avx2.cpp.
//
// The AVX-512 galloping path of the repository calls Utility::GallopingSearchAVX512, which
// is not defined anywhere in the repository, so that path does not build as it is and the
// repository itself ships with AVX2 switched on. The definition further down is ours: the
// 16-lane counterpart of the 8-lane ComputeSetIntersection::GallopingSearchAVX2 of the same
// file, with the same contract. The path also uses two intrinsic names that GCC does not
// know; they are mapped onto GCC's names below, in this translation unit only.
#define SI 1
#define ComputeSetIntersection CsiAvx512
#include "smis/configuration/types.h"

#include <immintrin.h>

// GCC's name for Intel's _mm512_permutevar_epi32 (idx, a): a[idx[k] & 15] for lane k.
#define _mm512_permutevar_epi32 _mm512_permutexvar_epi32
// The repository only uses Intel's _mm512_permute4f128_epi32 (a, 0) to copy the low
// 128 bits of a into all four lanes, which is this shuffle.
#define _mm512_permute4f128_epi32(a, imm) _mm512_shuffle_i32x4((a), (a), (imm))

namespace Utility {

// First position in [beg, end) whose value is at least val, the upper half by binary
// search and the rest by scanning 16 lanes at a time.
inline unsigned BinarySearchForGallopingSearchAVX512(const VertexID* array, unsigned beg, unsigned end,
                                                     VertexID val) {
    while (end - beg >= 32) {
        const unsigned mid = beg + (end - beg) / 2;
        if (array[mid] == val)
            return mid;
        if (array[mid] < val)
            beg = mid + 1;
        else
            end = mid;
    }
    const __m512i pivot = _mm512_set1_epi32(static_cast<int>(val));
    while (beg + 16 <= end) {
        const __m512i elements = _mm512_loadu_si512(reinterpret_cast<const void*>(array + beg));
        const __mmask16 less = _mm512_cmpgt_epi32_mask(pivot, elements);
        if (less != 0xffff) return beg + static_cast<unsigned>(__builtin_popcount(static_cast<unsigned>(less)));
        beg += 16;
    }
    if (beg < end) {  // fewer than 16 left: the lanes beyond the end are cleared and ignored
        const __mmask16 valid = static_cast<__mmask16>((1u << (end - beg)) - 1u);
        const __m512i elements = _mm512_maskz_loadu_epi32(valid, reinterpret_cast<const void*>(array + beg));
        const __mmask16 less = _mm512_cmpgt_epi32_mask(pivot, elements) & valid;
        if (less != valid) return beg + static_cast<unsigned>(__builtin_popcount(static_cast<unsigned>(less)));
    }
    return end;
}

// First position in [beg, end) whose value is at least val, by galloping. Requires
// beg < end.
inline unsigned GallopingSearchAVX512(const VertexID* array, unsigned beg, unsigned end, VertexID val) {
    if (array[end - 1] < val) return end;
    const __m512i pivot = _mm512_set1_epi32(static_cast<int>(val));
    if (end - beg >= 16) {
        const __m512i elements = _mm512_loadu_si512(reinterpret_cast<const void*>(array + beg));
        const __mmask16 less = _mm512_cmpgt_epi32_mask(pivot, elements);
        if (less != 0xffff) return beg + static_cast<unsigned>(__builtin_popcount(static_cast<unsigned>(less)));
    } else {
        const __mmask16 valid = static_cast<__mmask16>((1u << (end - beg)) - 1u);
        const __m512i elements = _mm512_maskz_loadu_epi32(valid, reinterpret_cast<const void*>(array + beg));
        const __mmask16 less = _mm512_cmpgt_epi32_mask(pivot, elements) & valid;
        if (less != valid) return beg + static_cast<unsigned>(__builtin_popcount(static_cast<unsigned>(less)));
        return end;
    }
    unsigned jump = 16;
    while (true) {
        const unsigned peek = beg + jump;
        if (peek >= end)
            return BinarySearchForGallopingSearchAVX512(array, (jump >> 1) + beg + 1, end, val);
        if (array[peek] < val)
            jump <<= 1;
        else
            return array[peek] == val ? peek
                                      : BinarySearchForGallopingSearchAVX512(array, (jump >> 1) + beg + 1, peek + 1, val);
    }
}

}  // namespace Utility

#include "smis/utility/computesetintersection.h"
#include "smis/utility/computesetintersection.cpp"

extern "C" void csi_avx512_intersect(const std::uint32_t* a, std::uint32_t na, const std::uint32_t* b,
                                     std::uint32_t nb, std::uint32_t* out, std::uint32_t* count) {
    CsiAvx512::ComputeCandidates(a, na, b, nb, out, *count);
}

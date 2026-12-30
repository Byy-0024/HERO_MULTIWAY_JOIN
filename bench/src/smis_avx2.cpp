// The pairwise kernels of RapidsAtHKUST/SubgraphMatching, compiled for AVX2. The same
// source is compiled once more for AVX-512 and for the scalar fallback; the class is
// renamed per variant so that the three can coexist in one program.
#define SI 0
#define ComputeSetIntersection CsiAvx2
#include "smis/utility/computesetintersection.h"
#include "smis/utility/computesetintersection.cpp"

extern "C" void csi_avx2_intersect(const std::uint32_t* a, std::uint32_t na, const std::uint32_t* b,
                                   std::uint32_t nb, std::uint32_t* out, std::uint32_t* count) {
    CsiAvx2::ComputeCandidates(a, na, b, nb, out, *count);
}

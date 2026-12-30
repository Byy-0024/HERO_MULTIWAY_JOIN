// The pairwise kernels of RapidsAtHKUST/SubgraphMatching, compiled for plain scalar code.
// See smis_avx2.cpp.
#define SI 2
#define ComputeSetIntersection CsiScalar
#include "smis/utility/computesetintersection.h"
#include "smis/utility/computesetintersection.cpp"

extern "C" void csi_scalar_intersect(const std::uint32_t* a, std::uint32_t na, const std::uint32_t* b,
                                     std::uint32_t nb, std::uint32_t* out, std::uint32_t* count) {
    CsiScalar::ComputeCandidates(a, na, b, nb, out, *count);
}

#pragma once
#include <cstdint>

// Pairwise kernels from RapidsAtHKUST/SubgraphMatching (third_party/smis), which is the
// implementation Reviewer 2 named. Each variant picks galloping or merging from the ratio
// of the two lengths, as the repository's default configuration does.
enum class Simd { kAvx2, kAvx512, kScalar };

// Intersects the sorted lists a[0..na) and b[0..nb) into `out`, which must hold
// min(na, nb) elements. Returns the size of the intersection.
long long smis_intersect(Simd variant, const std::int32_t* a, long long na,
                         const std::int32_t* b, long long nb, std::int32_t* out);

#include "smis_iface.hpp"

// One entry point per variant; each lives in its own translation unit, where the kernel
// source is compiled with its own SI value and under its own class name.
extern "C" void csi_avx2_intersect(const std::uint32_t* a, std::uint32_t na, const std::uint32_t* b,
                                   std::uint32_t nb, std::uint32_t* out, std::uint32_t* count);
extern "C" void csi_avx512_intersect(const std::uint32_t* a, std::uint32_t na, const std::uint32_t* b,
                                     std::uint32_t nb, std::uint32_t* out, std::uint32_t* count);
extern "C" void csi_scalar_intersect(const std::uint32_t* a, std::uint32_t na, const std::uint32_t* b,
                                     std::uint32_t nb, std::uint32_t* out, std::uint32_t* count);

long long smis_intersect(Simd variant, const std::int32_t* a, long long na,
                         const std::int32_t* b, long long nb, std::int32_t* out) {
    const std::uint32_t* ua = reinterpret_cast<const std::uint32_t*>(a);
    const std::uint32_t* ub = reinterpret_cast<const std::uint32_t*>(b);
    std::uint32_t* uout = reinterpret_cast<std::uint32_t*>(out);
    std::uint32_t count = 0;
    switch (variant) {
        case Simd::kAvx2:
            csi_avx2_intersect(ua, static_cast<std::uint32_t>(na), ub, static_cast<std::uint32_t>(nb), uout, &count);
            break;
        case Simd::kAvx512:
            csi_avx512_intersect(ua, static_cast<std::uint32_t>(na), ub, static_cast<std::uint32_t>(nb), uout, &count);
            break;
        case Simd::kScalar:
            csi_scalar_intersect(ua, static_cast<std::uint32_t>(na), ub, static_cast<std::uint32_t>(nb), uout, &count);
            break;
    }
    return count;
}

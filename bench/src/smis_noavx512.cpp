#include <cstdint>

// A machine without AVX-512: src/smis_avx512.cpp is not compiled there, and the dispatcher of
// src/smis_iface.cpp still refers to its entry point. compare_ot leaves the methods that need the
// kernel out then (NO_AVX512), so this is never called.
extern "C" void csi_avx512_intersect(const std::uint32_t*, std::uint32_t, const std::uint32_t*, std::uint32_t,
                                     std::uint32_t*, std::uint32_t*) {}

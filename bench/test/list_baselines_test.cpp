// Correctness test of the index-free multi-way intersections against a reference that
// chains std::set_intersection. Build and run from bench/, the directory of the sources, for example:
//   g++ -std=c++17 -O2 -march=native -fopenmp -fsanitize=address,undefined
//       -I ../third_party -I ../third_party/smis -I src test/list_baselines_test.cpp
//       src/list_baselines.cpp src/smis_iface.cpp src/smis_avx2.cpp src/smis_scalar.cpp -o lb_test
//   ./lb_test            AVX-512 kernels are not exercised
//   ./lb_test avx512     add src/smis_avx512.cpp to the build, on a machine with AVX-512
#include "list_baselines.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <set>
#include <string>
#include <vector>

#ifdef NO_AVX512  // a machine without AVX-512: the dispatcher still refers to the symbol
extern "C" void csi_avx512_intersect(const std::uint32_t*, std::uint32_t, const std::uint32_t*,
                                     std::uint32_t, std::uint32_t*, std::uint32_t*) {
    std::abort();
}
#endif

namespace {

std::vector<std::int32_t> reference(const std::vector<std::vector<std::int32_t>>& lists) {
    std::vector<std::int32_t> cur = lists[0];
    for (size_t i = 1; i < lists.size(); ++i) {
        std::vector<std::int32_t> next;
        std::set_intersection(cur.begin(), cur.end(), lists[i].begin(), lists[i].end(),
                              std::back_inserter(next));
        cur.swap(next);
    }
    return cur;
}

int failures = 0, checks = 0;

void check(const char* what, const std::vector<std::int32_t>& got, const std::vector<std::int32_t>& want,
           long long n) {
    ++checks;
    if (n != static_cast<long long>(want.size()) ||
        !std::equal(want.begin(), want.end(), got.begin())) {
        ++failures;
        if (failures <= 10) std::printf("FAIL %s: got %lld, want %zu\n", what, n, want.size());
    }
}

}  // namespace

int main(int argc, char** argv) {
    const bool have_avx512 = argc > 1 && std::string(argv[1]) == "avx512";
    std::vector<Simd> kernels = {Simd::kAvx2, Simd::kScalar};
    if (have_avx512) kernels.push_back(Simd::kAvx512);
    auto kname = [](Simd k) {
        return k == Simd::kScalar ? "scalar" : k == Simd::kAvx512 ? "avx512" : "avx2";
    };

    std::mt19937 rng(12345);
    for (int iter = 0; iter < 3000; ++iter) {
        const int d = 1 + static_cast<int>(rng() % 80);  // also past the stack limit of 64
        const int universe = rng() % 4 == 0 ? 1 + static_cast<int>(rng() % 200)
                                            : 1 + static_cast<int>(rng() % 200000);
        const int base = 1 + static_cast<int>(rng() % 2500);
        std::vector<std::vector<std::int32_t>> lists(d);
        for (auto& list : lists) {
            const int len = std::max(1, base / (1 + static_cast<int>(rng() % 8)));
            std::set<std::int32_t> s;
            while (static_cast<int>(s.size()) < len && static_cast<int>(s.size()) < universe)
                s.insert(static_cast<std::int32_t>(rng() % universe));
            list.assign(s.begin(), s.end());
        }
        const std::vector<std::int32_t> want = reference(lists);
        const long long cap = std::min_element(lists.begin(), lists.end(),
                                               [](const auto& a, const auto& b) { return a.size() < b.size(); })
                                  ->size();
        std::vector<std::int32_t> out(cap + 1, -1);
        // The SIMD merge kernels of the repository load 8 or 16 integers while only
        // checking that 4 are left, so they read past the end of their input. The inputs
        // get slack here so that the sanitizer reports real mistakes only; compare_ot pads
        // the adjacency data the same way.
        std::vector<std::vector<std::int32_t>> padded(d);
        std::vector<long long> lens(d);
        std::vector<const std::int32_t*> ptrs(d);
        for (int i = 0; i < d; ++i) {
            padded[i] = lists[i];
            padded[i].resize(lists[i].size() + 64, -1);
            lens[i] = static_cast<long long>(lists[i].size());
            ptrs[i] = padded[i].data();
        }
        std::vector<std::int32_t> scratch(static_cast<size_t>(list_scratch_elems(lens.data(), d)));

        for (Simd kernel : kernels) {
            const std::string pipeline = std::string("pipeline/") + kname(kernel);
            const std::string tree = std::string("reduction tree/") + kname(kernel);
            check(pipeline.c_str(), out, want,
                  list_pipeline(ptrs.data(), lens.data(), d, out.data(), scratch.data(), kernel));
            check(tree.c_str(), out, want,
                  list_reduction_tree(ptrs.data(), lens.data(), d, out.data(), scratch.data(), kernel, 1));
            check("reduction tree, 8 threads", out, want,
                  list_reduction_tree(ptrs.data(), lens.data(), d, out.data(), scratch.data(), kernel, 8));
        }
        check("leapfrog", out, want, list_leapfrog(ptrs.data(), lens.data(), d, out.data()));
        check("probe", out, want, list_probe(ptrs.data(), lens.data(), d, out.data()));
    }
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

// count_alloc: how many heap allocations one call of SIB-Forest::get_intersection makes,
// next to the copy in src/hero_iface.cpp that keeps its buffers between the calls, and
// what a call costs in each form. Every allocation of the process goes through the
// counters below, the library's included, because they are linked statically.
//
//   bash test/build_count_alloc.sh <graphdir> <ordering>
#include "hero_iface.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>

static long long g_allocs = 0, g_bytes = 0, g_frees = 0, g_aligned = 0;

void* operator new(std::size_t n) {
    ++g_allocs;
    g_bytes += static_cast<long long>(n);
    if (void* p = std::malloc(n)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) { return ::operator new(n); }
// The overloads for over-aligned types are counted as well, separately.
void* operator new(std::size_t n, std::align_val_t a) {
    ++g_aligned;
    const size_t alignment = static_cast<size_t>(a);
    if (void* p = std::aligned_alloc(alignment, (n + alignment - 1) / alignment * alignment)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n, std::align_val_t a) { return ::operator new(n, a); }
void operator delete(void* p) noexcept {
    ++g_frees;
    std::free(p);
}
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { ::operator delete(p); }
void operator delete(void* p, std::align_val_t) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::align_val_t) noexcept { ::operator delete(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { ::operator delete(p); }

namespace {

using Clock = std::chrono::steady_clock;

void reset() { g_allocs = g_bytes = g_frees = g_aligned = 0; }

void report(const char* what, long long answer) {
    std::printf("   %-58s %2lld allocations (%lld of them for an over-aligned type), %5lld bytes, %2lld frees; answer %lld\n",
                what, g_allocs + g_aligned, g_aligned, g_bytes, g_frees, answer);
}

template <class F>
double ns_per_call(F call) {
    static long long keep = 0;  // the result is used, so the calls cannot be optimised away
    const int reps = 200000;
    const auto t0 = Clock::now();
    for (int i = 0; i < reps; ++i) keep += call();
    return std::chrono::duration<double, std::nano>(Clock::now() - t0).count() / reps;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: count_alloc <graphdir> <ordering>\n");
        return 2;
    }
    HeroIndex* h = hero_load(argv[1], argv[2]);
    if (!h) {
        std::fprintf(stderr, "cannot load graph from %s\n", argv[1]);
        return 1;
    }
    const int n = hero_vertex_num(h);
    std::vector<int> deg(static_cast<size_t>(n));
    int hub = 0;
    long long sum = 0;
    for (int u = 0; u < n; ++u) {
        deg[static_cast<size_t>(u)] = hero_degree(h, u);
        sum += deg[static_cast<size_t>(u)];
        if (deg[static_cast<size_t>(u)] > deg[static_cast<size_t>(hub)]) hub = u;
    }
    hero_build(h);
    HeroSibWalk* w = hero_sib_walk_new(h, deg.data());
    std::printf("%s: n = %d, average degree %.1f, vertex %d has the largest degree (%d)\n", argv[1], n,
                static_cast<double>(sum) / n, hub, deg[static_cast<size_t>(hub)]);

    // Two kinds of query: d neighbours of the hub (the answer contains the hub, so it is
    // not empty), and d vertices of about twice the average degree (the answer is usually
    // empty, as in the paper's global queries).
    const int twice = 2 * static_cast<int>(sum / n);
    std::vector<int> mid;
    for (int u = 0; u < n; ++u)
        if (deg[static_cast<size_t>(u)] >= twice) mid.push_back(u);
    for (int d = 2; d <= 5; ++d) {
        std::vector<int> around(static_cast<size_t>(d)), scattered(static_cast<size_t>(d));
        const int* nb = hero_neighbors(h, hub);
        for (int i = 0; i < d; ++i) around[static_cast<size_t>(i)] = nb[i];
        for (int i = 0; i < d; ++i) scattered[static_cast<size_t>(i)] = mid[static_cast<size_t>(i * mid.size() / d)];
            const std::vector<int>* const kinds[2] = {&around, &scattered};
            for (int kind = 0; kind < 2; ++kind) {
            const std::vector<int>& q = *kinds[kind];
            HeroQuery* hq = hero_make_query(q.data(), d);
            int smallest = deg[static_cast<size_t>(q[0])];
            for (int v : q) smallest = std::min(smallest, deg[static_cast<size_t>(v)]);
            std::printf("d = %d, %s: sets of size", d, kind == 0 ? "neighbours of the hub" : "scattered vertices");
            for (int v : q) std::printf(" %d", deg[static_cast<size_t>(v)]);
            std::printf("\n");
            std::vector<int> a, b, c;
            reset();
            long long answer = hero_sib_multijoin(h, hq, a);
            report("HERO's function, new result vector", answer);
            reset();
            answer = hero_sib_multijoin_scratch(w, hq, b);
            report("the copy, new result vector", answer);
            c.reserve(static_cast<size_t>(smallest));
            reset();
            answer = hero_sib_multijoin_scratch(w, hq, c);
            report("the copy, result vector with room for the smallest set", answer);
            double t1 = ns_per_call([&] {
                std::vector<int> r;
                return hero_sib_multijoin(h, hq, r);
            });
            c.clear();
            double t2 = ns_per_call([&] {
                c.clear();
                return hero_sib_multijoin(h, hq, c);
            });
            double t3 = ns_per_call([&] {
                std::vector<int> r;
                return hero_sib_multijoin_scratch(w, hq, r);
            });
            c.clear();
            double t4 = ns_per_call([&] {
                c.clear();
                return hero_sib_multijoin_scratch(w, hq, c);
            });
            std::printf("   one call, caches warm: HERO's function %.0f ns with a new result vector, %.0f ns "
                        "with one that has room; the copy %.0f ns with a new result vector, %.0f ns with one that "
                        "has room\n",
                        t1, t2, t3, t4);
            hero_free_query(hq);
            }
    }
    hero_sib_walk_free(w);
    hero_destroy(h);
    return 0;
}

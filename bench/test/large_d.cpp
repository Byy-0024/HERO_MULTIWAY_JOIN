// large_d: one call of the intersection with many sets, as the dominance graph
// construction makes them (the whole neighbour set of a vertex), timed for
// HERO's get_intersection and for the copy in src/hero_iface.cpp that keeps its
// buffers. Nothing is kept between the calls here, so this isolates the walk itself from
// what the task does with the results.
//
//   bash test/build_large_d.sh <graphdir> <ordering> [how many vertices]
#include "hero_iface.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

template <class F>
double ns_per_call(long long sets, F call) {
    static long long keep = 0;
    // About two million set reads per timing, so that it takes some milliseconds.
    const long long reps = std::max<long long>(20, 2000000 / sets);
    const auto t0 = Clock::now();
    for (long long i = 0; i < reps; ++i) keep += call();
    return std::chrono::duration<double, std::nano>(Clock::now() - t0).count() / reps;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: large_d <graphdir> <ordering> [how many vertices]\n");
        return 2;
    }
    const int how_many = argc > 3 ? std::atoi(argv[3]) : 12;
    HeroIndex* h = hero_load(argv[1], argv[2]);
    if (!h) {
        std::fprintf(stderr, "cannot load graph from %s\n", argv[1]);
        return 1;
    }
    const int n = hero_vertex_num(h);
    std::vector<int> order(static_cast<size_t>(n));
    for (int u = 0; u < n; ++u) order[static_cast<size_t>(u)] = u;
    hero_build(h);
    const auto t_build = Clock::now();
    std::sort(order.begin(), order.end(), [&](int a, int b) { return hero_degree(h, a) > hero_degree(h, b); });
    std::vector<int> deg(static_cast<size_t>(n));
    for (int u = 0; u < n; ++u) deg[static_cast<size_t>(u)] = hero_degree(h, u);
    HeroSibWalk* w = hero_sib_walk_new(h, deg.data());
    (void)t_build;

    std::printf("%s: the %d vertices of largest degree, queried with their whole neighbour sets\n", argv[1], how_many);
    std::printf("%9s %9s %11s %11s %11s %11s   %s\n", "d", "answer", "HERO ns", "copy ns", "HERO ns/d", "copy ns/d",
                "time per call, caches warm; the result vector is a new one for every call in both");
    double sum_hero = 0, sum_copy = 0;
    for (int k = 0; k < how_many; ++k) {
        const int u = order[static_cast<size_t>(k)];
        const int d = deg[static_cast<size_t>(u)];
        if (d < 3) break;
        HeroQuery* hq = hero_make_query(hero_neighbors(h, u), d);
        std::vector<int> a, b;
        long long answer = hero_sib_multijoin(h, hq, a);
        const long long answer_copy = hero_sib_multijoin_scratch(w, hq, b);
        const double t_hero = ns_per_call(d, [&] {
            std::vector<int> r;
            return hero_sib_multijoin(h, hq, r);
        });
        const double t_copy = ns_per_call(d, [&] {
            std::vector<int> r;
            return hero_sib_multijoin_scratch(w, hq, r);
        });
        std::printf("%9d %9lld %11.0f %11.0f %11.2f %11.2f   %s\n", d, answer, t_hero, t_copy, t_hero / d, t_copy / d,
                    answer == answer_copy ? "" : "THE COPY GIVES ANOTHER ANSWER");
        sum_hero += t_hero;
        sum_copy += t_copy;
        hero_free_query(hq);
    }
    std::printf("over these calls: the copy takes %.2f times the time of HERO's function\n", sum_copy / sum_hero);
    hero_sib_walk_free(w);
    hero_destroy(h);
    return 0;
}

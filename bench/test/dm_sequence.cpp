// dm_sequence: the dominance graph construction (task DM) of one graph, with
// HERO's own intersection and with the copy of its walk, run one after the other
// in one process, with the time of the calls split by the size of d and with the minor
// page faults of each. It is to see where the copy loses on graphs of a large d, where one
// call on its own (test/large_d.cpp) does not show that.
//
//   bash test/build_dm_sequence.sh <graphdir> <ordering> [rounds]
#include "bench_util.hpp"
#include "hero_iface.hpp"

#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cstdio>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

const char* const kNames[5] = {"HERO's function", "the copy, result as HERO",
                               "the copy, room for the smallest set kept", "HERO's create_dominance_graph",
                               "compare_dm's copy of that loop"};
constexpr int kNumVariants = 5;
// The calls by the size of d: bucket b has kEdges[b-1] < d <= kEdges[b], bucket 0 has d <= 16.
constexpr int kEdges[] = {16, 64, 256, 1024};
constexpr int kBuckets = 5;
const char* const kBucketNames[kBuckets] = {"d<=16", "17-64", "65-256", "257-1024", ">1024"};

int bucket_of(int d) {
    int b = 0;
    while (b + 1 < kBuckets && d > kEdges[b]) ++b;
    return b;
}

struct Totals {
    double seconds = 0;
    long long calls[kBuckets] = {0, 0, 0, 0, 0};
    long long sets[kBuckets] = {0, 0, 0, 0, 0};  // d, added over the calls of the bucket
    double per_bucket[kBuckets] = {0, 0, 0, 0, 0};
    long long entries = 0, faults = 0;
};

// variant 0: HERO's function; 1: the copy, the result vector with room for the
// first set and shrunk afterwards, as HERO does; 2: the copy, room for the
// smallest set, kept. The first three run in the loop of this file, which takes the
// neighbour list of a vertex from the adjacency array. Variants 3 and 4 run the whole
// task as compare_dm runs it: HERO's own create_dominance_graph, and the copy of
// that loop in src/hero_iface.cpp, which takes the neighbour list from the SIB iterator.
void run(int variant, HeroIndex* h, HeroSibWalk* w, const std::vector<int>& deg, const std::vector<int>& order,
         Totals& t) {
    const int n = static_cast<int>(deg.size());
    if (variant >= 3) {
        HeroDm* dm = hero_dm_new(n);
        t.seconds = variant == 3 ? hero_dm_sib_multijoin(h, dm)
                                 : hero_dm_sib_multijoin_scratch(h, dm, deg.data(), true);
        for (int u = 0; u < n; ++u) t.entries += hero_dm_size(dm, u);
        hero_dm_free(dm);
        return;
    }
    std::vector<std::vector<int>> res(static_cast<size_t>(n));
    rusage before{}, after{};
    getrusage(RUSAGE_SELF, &before);
    const auto t0 = Clock::now();
    for (int u : order) {  // the vertices in their own order, as the task does
        const int d = deg[static_cast<size_t>(u)];
        if (d == 0) continue;
        const int* nb = hero_neighbors(h, u);
        if (d == 1) {  // the neighbour list of the single neighbour, the same for all
            const int v = nb[0];
            res[static_cast<size_t>(u)].assign(hero_neighbors(h, v), hero_neighbors(h, v) + deg[static_cast<size_t>(v)]);
            continue;
        }
        HeroQuery* hq = hero_make_query(nb, d);
        std::vector<int>& r = res[static_cast<size_t>(u)];
        const auto c0 = Clock::now();
        if (variant == 2) {
            int smallest = deg[static_cast<size_t>(nb[0])];
            for (int i = 1; i < d; ++i) smallest = std::min(smallest, deg[static_cast<size_t>(nb[i])]);
            r.reserve(static_cast<size_t>(smallest));
            hero_sib_multijoin_scratch(w, hq, r);
        } else {
            r.reserve(static_cast<size_t>(deg[static_cast<size_t>(nb[0])]));
            if (variant == 0)
                hero_sib_multijoin(h, hq, r);  // reserves again and shrinks inside
            else
                hero_sib_multijoin_scratch(w, hq, r);
            r.shrink_to_fit();
        }
        const double dt = std::chrono::duration<double>(Clock::now() - c0).count();
        const int b = bucket_of(d);
        t.per_bucket[b] += dt;
        ++t.calls[b];
        t.sets[b] += d;
        t.entries += static_cast<long long>(r.size());
        hero_free_query(hq);
    }
    t.seconds = std::chrono::duration<double>(Clock::now() - t0).count();
    getrusage(RUSAGE_SELF, &after);
    t.faults = after.ru_minflt - before.ru_minflt;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: dm_sequence <graphdir> <ordering> [rounds] [children]\n");
        return 2;
    }
    const int rounds = argc > 3 ? std::atoi(argv[3]) : 2;
    const bool in_children = argc > 4;  // "children": every run in a forked child
    HeroIndex* h = hero_load(argv[1], argv[2]);
    if (!h) {
        std::fprintf(stderr, "cannot load graph from %s\n", argv[1]);
        return 1;
    }
    const int n = hero_vertex_num(h);
    std::vector<int> deg(static_cast<size_t>(n));
    for (int u = 0; u < n; ++u) deg[static_cast<size_t>(u)] = hero_degree(h, u);
    hero_build(h);
    HeroSibWalk* w = hero_sib_walk_new(h, deg.data());
    std::vector<int> order(static_cast<size_t>(n));
    for (int u = 0; u < n; ++u) order[static_cast<size_t>(u)] = u;

    Totals best[kNumVariants];
    long long entries[kNumVariants] = {0, 0, 0, 0, 0};
    for (int round = 0; round < rounds; ++round) {
        for (int k = 0; k < kNumVariants; ++k) {  // the order of the variants alternates
            const int variant = round % 2 ? kNumVariants - 1 - k : k;
            Totals t;
            if (in_children) {
                // As compare_dm does it: every run in a forked child that starts with evicted
                // caches; the child hands its totals back through a pipe.
                int fds[2];
                if (pipe(fds) != 0) {
                    std::perror("pipe");
                    return 1;
                }
                const pid_t pid = fork();
                if (pid == 0) {
                    close(fds[0]);
                    evict_caches();
                    run(variant, h, w, deg, order, t);
                    if (write(fds[1], &t, sizeof t) != sizeof t) _exit(3);
                    _exit(0);
                }
                close(fds[1]);
                Totals got{};
                ssize_t have = 0;
                while (have < static_cast<ssize_t>(sizeof got)) {
                    const ssize_t more = read(fds[0], reinterpret_cast<char*>(&got) + have, sizeof got - have);
                    if (more <= 0) break;
                    have += more;
                }
                close(fds[0]);
                int raw = 0;
                waitpid(pid, &raw, 0);
                if (have != static_cast<ssize_t>(sizeof got) || !WIFEXITED(raw) || WEXITSTATUS(raw) != 0) {
                    std::printf("round %d: %-40s failed in its child\n", round, kNames[variant]);
                    continue;
                }
                t = got;
            } else {
                evict_caches();
                run(variant, h, w, deg, order, t);
            }
            entries[variant] = t.entries;
            if (best[variant].seconds == 0 || t.seconds < best[variant].seconds) best[variant] = t;
            std::printf("round %d: %-40s %9.3f s, %10lld minor faults\n", round, kNames[variant], t.seconds,
                        t.faults);
            std::fflush(stdout);
        }
    }
    std::printf("%s: the fastest round of each; result entries %lld, %lld, %lld\n", argv[1], entries[0], entries[1],
                entries[3], entries[4]);
    std::printf("%-40s %9s %11s", "", "seconds", "min faults");
    for (int b = 0; b < kBuckets; ++b) std::printf(" | %11s: ms, ns per set", kBucketNames[b]);
    std::printf("\n");
    for (int variant = 0; variant < kNumVariants; ++variant) {
        const Totals& t = best[variant];
        std::printf("%-40s %9.3f %11lld", kNames[variant], t.seconds, t.faults);
        for (int b = 0; b < kBuckets; ++b) {
            if (t.calls[b] == 0) {
                std::printf(" | %22s", "-");
                continue;
            }
            std::printf(" | %9.1f, %7.2f", 1e3 * t.per_bucket[b], 1e9 * t.per_bucket[b] / static_cast<double>(t.sets[b]));
        }
        std::printf("\n");
    }
    std::printf("%-40s %9s %11s", "", "calls", "");
    for (int b = 0; b < kBuckets; ++b) std::printf(" | %11lld", best[0].calls[b]);
    std::printf("\n");
    hero_sib_walk_free(w);
    hero_destroy(h);
    return 0;
}

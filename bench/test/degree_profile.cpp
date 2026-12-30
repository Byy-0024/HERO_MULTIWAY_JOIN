// degree_profile: what the sizes of d are in the dominance graph construction (task DM),
// where one call of the intersection operator gets deg(u) sets, in the order in which the
// task makes its calls (u = 0, 1, ..., the vertices of degree below 2 skipped). This tells
// how large a buffer that grows with d has to become and how many times it would grow.
//
//   bash test/build_degree_profile.sh <graphdir> [<graphdir> ...]
#include "hero_iface.hpp"

#include <cstdio>
#include <cstring>
#include <vector>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: degree_profile <graphdir> [<graphdir> ...]\n");
        return 2;
    }
    std::printf("%-18s %10s %5s %9s %10s %9s %9s %9s %9s %9s\n", "graph", "vertices", "levels", "largest d",
                "buffer KB", "d>16", "d>64", "d>256", "d>1024", "grows");
    for (int a = 1; a < argc; ++a) {
        HeroIndex* h = hero_load(argv[a], "native");
        if (!h) {
            std::fprintf(stderr, "cannot load graph from %s\n", argv[a]);
            continue;
        }
        const int n = hero_vertex_num(h);
        int levels = 0;
        for (int t = n; t; t >>= 6) ++levels;
        long long calls = 0, largest = 0, over[4] = {0, 0, 0, 0}, grows = 0;
        const int limits[4] = {16, 64, 256, 1024};
        long long running = 0;
        for (int u = 0; u < n; ++u) {
            const int d = hero_degree(h, u);
            if (d < 2) continue;  // DM does not call the operator for these vertices
            ++calls;
            largest = d > largest ? d : largest;
            for (int k = 0; k < 4; ++k) over[k] += d > limits[k] ? 1 : 0;
            if (d > running) {  // a buffer that only grows has to grow here
                running = d;
                ++grows;
            }
        }
        const char* name = std::strrchr(argv[a], '/');
        name = name ? name + 1 : argv[a];
        std::printf("%-18s %10d %5d %9lld %10.1f %9lld %9lld %9lld %9lld %9lld\n", name, n, levels, largest,
                    static_cast<double>(levels) * static_cast<double>(largest) * 4 / 1024, over[0], over[1], over[2],
                    over[3], grows);
        hero_destroy(h);
    }
    return 0;
}

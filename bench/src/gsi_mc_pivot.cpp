#include "gsi_mc_pivot.hpp"

// The headers of the two copies are included with "private" out of the way: the Roaring class
// keeps the cliques it reports in a private member, which has to be dropped between two calls.
// Only the headers as seen by this file are affected; the sources are not touched.
#include "gsi_edge.hpp"
#define private public
#include "bitpack_maximal_clique_pivot.hpp"
#include "roaring_maximal_clique_pivot.hpp"
#undef private

struct GsiMcP {
    bool roaring = false;
    int rule = 0;
    BPMaximalCliquePivot* bp = nullptr;
    RoaringMaximalCliquePivot* rb = nullptr;
};

GsiMcP* gsi_mc_pivot_new(bool roaring, int rule, int n, const int* const* adj, const int* deg, double& build_s) {
    if (rule < 1 || rule > 3) {
        std::fprintf(stderr, "gsi_mc_pivot_new: rule must be 1, 2 or 3\n");
        return nullptr;
    }
    const auto t0 = GsiClock::now();
    GsiMcP* g = new GsiMcP();
    g->roaring = roaring;
    g->rule = rule;
    EdgeVector ev = gsi_edge_vector(n, adj, deg);
    if (roaring) {
        g->rb = new RoaringMaximalCliquePivot();
        g->rb->pivot_rule = rule;
        g->rb->build(ev);
    } else {
        g->bp = new BPMaximalCliquePivot();
        g->bp->pivot_rule = rule;
        g->bp->build(ev);
    }
    build_s = std::chrono::duration<double>(GsiClock::now() - t0).count();
    return g;
}

double gsi_mc_pivot_run(GsiMcP* g, int& count) {
    if (g->roaring) g->rb->maximal_cliques.clear();
    const auto t0 = GsiClock::now();
    count = g->roaring ? g->rb->maximal_clique_degen() : g->bp->maximal_clique_degen();
    return std::chrono::duration<double>(GsiClock::now() - t0).count();
}

void gsi_mc_pivot_free(GsiMcP* g) {
    if (!g) return;
    delete g->bp;
    delete g->rb;
    delete g;
}

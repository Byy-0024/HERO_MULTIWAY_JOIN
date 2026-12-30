#include "gsi_tc_mc.hpp"

// Both class headers are included with "private" out of the way: RoaringMaximalClique keeps
// the cliques it reports in a private member, which has to be dropped between two calls.
// Only the headers as seen by this file are affected; the sources are not touched.
#include "gsi_edge.hpp"
#define private public
#include "bitpack_maximal_clique.hpp"
#include "roaring_maximal_clique.hpp"
#undef private

struct GsiMc {
    bool roaring = false;
    BPMaximalClique* bp = nullptr;
    RoaringMaximalClique* rb = nullptr;
};

GsiMc* gsi_mc_new(bool roaring, int n, const int* const* adj, const int* deg, double& build_s) {
    const auto t0 = GsiClock::now();
    GsiMc* g = new GsiMc();
    g->roaring = roaring;
    EdgeVector ev = gsi_edge_vector(n, adj, deg);
    if (roaring) {
        g->rb = new RoaringMaximalClique();
        g->rb->build(ev);
    } else {
        g->bp = new BPMaximalClique();
        g->bp->build(ev);
    }
    build_s = std::chrono::duration<double>(GsiClock::now() - t0).count();
    return g;
}

double gsi_mc_run(GsiMc* g, int& count) {
    if (g->roaring) g->rb->maximal_cliques.clear();
    const auto t0 = GsiClock::now();
    count = g->roaring ? g->rb->maximal_clique_degen() : g->bp->maximal_clique_degen();
    return std::chrono::duration<double>(GsiClock::now() - t0).count();
}

void gsi_mc_free(GsiMc* g) {
    if (!g) return;
    delete g->bp;
    delete g->rb;
    delete g;
}

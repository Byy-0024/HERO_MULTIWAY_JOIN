#include "gsi_sm.hpp"

// The two class headers are included with "private" out of the way: both classes keep the
// match counter in a private member, and they add to it at every call. Only the headers as
// seen by this file are affected; the sources are not touched.
#include "gsi_edge.hpp"
#include "org_subgraph_match.hpp"
#define private public
#include "bitpack_subgraph_match.hpp"
#include "roaring_subgraph_match.hpp"
#undef private

struct GsiSm {
    bool roaring = false;
    BPSubGraphMatch* bp = nullptr;
    RoaringSubgraphMatch* rb = nullptr;
};

GsiSm* gsi_sm_new(bool roaring, int n, const int* const* adj, const int* deg, double& build_s) {
    const auto t0 = GsiClock::now();
    GsiSm* g = new GsiSm();
    g->roaring = roaring;
    EdgeVector ev = gsi_edge_vector(n, adj, deg);
    if (roaring) {
        g->rb = new RoaringSubgraphMatch();
        g->rb->build(ev);
    } else {
        g->bp = new BPSubGraphMatch();
        g->bp->build(ev);
    }
    build_s = std::chrono::duration<double>(GsiClock::now() - t0).count();
    return g;
}

double gsi_sm_run(GsiSm* g, const std::vector<std::vector<int>>& qe, long long& matches) {
    // match() takes the query as a non-const reference and does not write to it.
    std::vector<std::vector<int>>& q = const_cast<std::vector<std::vector<int>>&>(qe);
    const auto t0 = GsiClock::now();
    if (g->roaring) {
        g->rb->match_num = 0;
        matches = g->rb->match(q);
    } else {
        g->bp->match_num = 0;
        matches = g->bp->match(q);
    }
    return std::chrono::duration<double>(GsiClock::now() - t0).count();
}

void gsi_sm_free(GsiSm* g) {
    if (!g) return;
    delete g->bp;
    delete g->rb;
    delete g;
}

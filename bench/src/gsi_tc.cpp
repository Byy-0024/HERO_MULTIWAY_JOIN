#include "gsi_tc_mc.hpp"

#include "gsi_edge.hpp"
#include "bitpack_triangle_count.hpp"
#include "roaring_triangle_count.hpp"

struct GsiTc {
    bool roaring = false;
    BPTriangleCount* bp = nullptr;
    RoaringTriangleCount* rb = nullptr;
};

GsiTc* gsi_tc_new(bool roaring, int n, const int* const* adj, const int* deg, double& build_s) {
    const auto t0 = GsiClock::now();
    GsiTc* g = new GsiTc();
    g->roaring = roaring;
    EdgeVector ev = gsi_edge_vector(n, adj, deg);
    if (roaring) {
        g->rb = new RoaringTriangleCount();
        g->rb->build(ev);
    } else {
        g->bp = new BPTriangleCount();
        g->bp->build(ev);
    }
    build_s = std::chrono::duration<double>(GsiClock::now() - t0).count();
    return g;
}

double gsi_tc_run(GsiTc* g, unsigned long long& count) {
    const auto t0 = GsiClock::now();
    count = g->roaring ? g->rb->triangle_count() : g->bp->triangle_count();
    return std::chrono::duration<double>(GsiClock::now() - t0).count();
}

void gsi_tc_free(GsiTc* g) {
    if (!g) return;
    delete g->bp;
    delete g->rb;
    delete g;
}

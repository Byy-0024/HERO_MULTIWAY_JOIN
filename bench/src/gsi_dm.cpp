#include "gsi_dm.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

// Everything the two class headers pull in is included before the word "private" is redefined:
// RoaringDominanceGraph keeps its result in a private member, and the comparison needs it vertex
// by vertex. Only the two classes of the authors are affected; their sources are not touched.
#include <bits/stdc++.h>
extern "C" {
#include "roaring/roaring.h"
}
#include "roaring/roaring.hh"
#include "util.hpp"
#include "set_operation.hpp"
#define private public
#include "bitpack_dominance_graph.hpp"
#include "roaring_dominance_graph.hpp"
#undef private

using Clock = std::chrono::steady_clock;

struct GsiDm {
    bool roaring = false;
    int n = 0;
    BPDominanceGraph* bp = nullptr;
    RoaringDominanceGraph* rb = nullptr;
};

GsiDm* gsi_dm_new(bool roaring, int n, const int* const* adj, const int* deg, double& build_s) {
    const auto t0 = Clock::now();
    GsiDm* g = new GsiDm();
    g->roaring = roaring;
    g->n = n;
    EdgeVector ev;
    long long total = 0;
    for (int u = 0; u < n; ++u) total += deg[u];
    ev.reserve(static_cast<size_t>(total));
    for (int u = 0; u < n; ++u)
        for (int i = 0; i < deg[u]; ++i) ev.emplace_back(u, adj[u][i]);
    if (roaring) {
        g->rb = new RoaringDominanceGraph();
        g->rb->build(ev);
    } else {
        g->bp = new BPDominanceGraph();
        g->bp->build(ev);
    }
    build_s = std::chrono::duration<double>(Clock::now() - t0).count();
    return g;
}

double gsi_dm_run(GsiDm* g) {
    const auto t0 = Clock::now();
    if (g->roaring)
        g->rb->create_dominance_graph();
    else
        g->bp->create_dominance_graph();
    return std::chrono::duration<double>(Clock::now() - t0).count();
}

long long gsi_dm_edges(const GsiDm* g) { return g->roaring ? g->rb->stat() : g->bp->stat(); }

static int held(const GsiDm* g) { return g->roaring ? g->rb->v_num : g->bp->v_num; }

int gsi_dm_size(const GsiDm* g, int u) {
    if (u < 0 || u >= held(g)) return 0;
    if (g->roaring) return static_cast<int>(g->rb->dominance_adjlist[static_cast<size_t>(u)].cardinality());
    return static_cast<int>(g->bp->dominance_graph[static_cast<size_t>(u)].size());
}

void gsi_dm_copy(const GsiDm* g, int u, std::vector<int>& out) {
    out.clear();
    if (u < 0 || u >= held(g)) return;
    if (g->roaring) {
        for (auto v : g->rb->dominance_adjlist[static_cast<size_t>(u)]) out.push_back(static_cast<int>(v));
    } else {
        out = g->bp->dominance_graph[static_cast<size_t>(u)];
    }
}

void gsi_dm_free(GsiDm* g) {
    if (!g) return;
    delete g->bp;
    delete g->rb;
    delete g;
}

// Stand-ins for the two interfaces, for a machine that has neither HERO nor
// PRISM: they let compare_ot be compiled and exercised here (see test/build_stub.sh).
// Every "indexed" method computes the intersection by chaining std::set_intersection,
// exactly like the merge pipeline, so all rows must agree.
#include "hero_iface.hpp"
#include "prism_iface.hpp"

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

HeroIndex* g_graph = nullptr;  // set by hero_load, which compare_ot calls first

std::vector<int> chained(const std::vector<std::vector<int>>& adj, const std::vector<int>& nodes) {
    std::vector<int> cur = adj[nodes[0]];
    for (size_t i = 1; i < nodes.size(); ++i) {
        std::vector<int> next;
        std::set_intersection(cur.begin(), cur.end(), adj[nodes[i]].begin(), adj[nodes[i]].end(),
                              std::back_inserter(next));
        cur.swap(next);
    }
    return cur;
}

}  // namespace

struct HeroIndex {
    int n = 0;
    std::vector<std::vector<int>> adj;
    std::vector<int> flat, offset;
};
struct HeroQuery {
    std::vector<int> nodes;
};

// The graph comes from the directory name: "stub-<vertices>-<average degree>".
HeroIndex* hero_load(const char* graphdir, const char*) {
    const std::string spec(graphdir);
    const size_t p1 = spec.find('-'), p2 = spec.find('-', p1 + 1);
    HeroIndex* h = new HeroIndex();
    h->n = std::atoi(spec.substr(p1 + 1, p2 - p1 - 1).c_str());
    const int average = std::atoi(spec.substr(p2 + 1).c_str());
    std::mt19937 rng(7);
    h->adj.resize(h->n);
    for (int u = 0; u < h->n; ++u) {  // blocks of 64 vertices, so that results are non-empty
        std::set<int> s;
        // A few hubs, so that there are centers with at least 20 neighbours.
        int want = 1 + static_cast<int>(rng() % static_cast<unsigned>(2 * average));
        if (rng() % 40 == 0) want += static_cast<int>(rng() % static_cast<unsigned>(h->n / 2));
        while (static_cast<int>(s.size()) < want) {
            const int block = u / 64;
            const int v = rng() % 5 < 3 ? block * 64 + static_cast<int>(rng() % 64)
                                        : static_cast<int>(rng() % static_cast<unsigned>(h->n));
            if (v != u && v < h->n) s.insert(v);  // the last block may run past n
        }
        h->adj[u].assign(s.begin(), s.end());
        h->offset.push_back(static_cast<int>(h->flat.size()));
        h->flat.insert(h->flat.end(), s.begin(), s.end());
    }
    h->offset.push_back(static_cast<int>(h->flat.size()));
    g_graph = h;
    return h;
}
void hero_destroy(HeroIndex* h) { delete h; }
int hero_vertex_num(const HeroIndex* h) { return h->n; }
int hero_degree(const HeroIndex* h, int u) { return static_cast<int>(h->adj[u].size()); }
const int* hero_neighbors(const HeroIndex* h, int u) { return h->flat.data() + h->offset[u]; }
const int* hero_adjacency_data(const HeroIndex* h) { return h->flat.data(); }
long long hero_adjacency_entries(const HeroIndex* h) { return static_cast<long long>(h->flat.size()); }
double hero_build(HeroIndex*) { return 0; }
long long hero_node_count(const HeroIndex*) { return 0; }

HeroQuery* hero_make_query(const int* q, int d) {
    HeroQuery* h = new HeroQuery();
    h->nodes.assign(q, q + d);
    return h;
}
void hero_free_query(HeroQuery* q) { delete q; }

long long hero_merge_pipeline(HeroIndex* h, const HeroQuery* q, std::vector<int>& out) {
    out = chained(h->adj, q->nodes);
    return static_cast<long long>(out.size());
}
long long hero_sib_pipeline(HeroIndex* h, const HeroQuery* q, std::vector<int>& out) {
    return hero_merge_pipeline(h, q, out);
}
long long hero_sib_multijoin(HeroIndex* h, const HeroQuery* q, std::vector<int>& out) {
    return hero_merge_pipeline(h, q, out);
}

// The --breakdown forms: stand-ins that intersect sorted lists like the others, and
// report fixed shares of their steps.
struct HeroSibWalk {
    const HeroIndex* h;
};
HeroSibWalk* hero_sib_walk_new(HeroIndex* h, const int*) { return new HeroSibWalk{h}; }
void hero_sib_walk_free(HeroSibWalk* w) { delete w; }
long long hero_sib_walk_take_visited(HeroSibWalk*) { return 0; }
long long hero_sib_pipeline_flat(HeroSibWalk* w, const HeroQuery* q, std::vector<int>& out, SibPhases* ph) {
    out = chained(w->h->adj, q->nodes);
    if (ph) {
        *ph = SibPhases();
        ph->first_pair_s = 0.5;
        ph->merge_s = 0.25;
        ph->decode_s = 0.25;
    }
    return static_cast<long long>(out.size());
}
long long hero_sib_pipeline_keep(HeroSibWalk* w, const HeroQuery* q, std::vector<int>& out, SibPhases* ph,
                                 bool) {
    out = chained(w->h->adj, q->nodes);
    if (ph) {
        *ph = SibPhases();
        ph->first_pair_s = 0.4;
        ph->rebuild_s = 0.2;
        ph->tree_s = 0.2;
        ph->decode_s = 0.2;
    }
    return static_cast<long long>(out.size());
}
long long hero_sib_multijoin_scratch(HeroSibWalk* w, const HeroQuery* q, std::vector<int>& out) {
    return hero_sib_pipeline_flat(w, q, out, nullptr);
}

struct PrismIndex {};
struct PrismQuery {
    HeroQuery* q;
};
struct PrismSlots {
    std::vector<std::vector<std::uint64_t>> lists;
};

bool prism_available() { return true; }
PrismIndex* prism_create() { return new PrismIndex(); }
void prism_destroy(PrismIndex* p) { delete p; }
bool prism_set_mode(const char*) { return true; }
int prism_mode_code() { return 0; }
double prism_build(PrismIndex*, int, const int* const*, const int*) { return 0; }
long long prism_memory_bytes(const PrismIndex*) { return 0; }
PrismQuery* prism_make_query(PrismIndex*, const int* q, int d) {
    PrismQuery* p = new PrismQuery();
    p->q = hero_make_query(q, d);
    return p;
}
void prism_free_query(PrismQuery* p) { hero_free_query(p->q); delete p; }
PrismSlots* prism_make_slots(int num) {
    PrismSlots* s = new PrismSlots();
    s->lists.resize(num);
    return s;
}
void prism_free_slots(PrismSlots* s) { delete s; }
void prism_slots_clear(PrismSlots* s) {
    for (auto& l : s->lists) l = std::vector<std::uint64_t>();
}
const std::uint64_t* prism_list_data(const PrismSlots* s, int i) { return s->lists[i].data(); }
long long prism_list_size(const PrismSlots* s, int i) { return static_cast<long long>(s->lists[i].size()); }
long long prism_kway_tree(PrismIndex*, const PrismQuery* p) {
    std::vector<int> out;
    return hero_merge_pipeline(g_graph, p->q, out) > 0 ? 1 : 0;
}
long long prism_kway_list(PrismIndex*, const PrismQuery* p, PrismSlots* s, int i) {
    std::vector<int> out;
    hero_merge_pipeline(g_graph, p->q, out);
    s->lists[i].assign(out.begin(), out.end());
    return static_cast<long long>(out.size());
}
long long prism_cascade_list(PrismIndex* p, const PrismQuery* q, PrismSlots* s, int i) {
    return prism_kway_list(p, q, s, i);
}
long long prism_kway_pairlist(PrismIndex* p, const PrismQuery* q, PrismSlots* s, int i) {
    return prism_kway_list(p, q, s, i);
}

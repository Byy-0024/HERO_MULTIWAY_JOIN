// Stand-ins for the two interfaces, for a machine that has neither HERO nor
// PRISM: they let compare_sm be compiled and exercised here (test/build_sm_stub.sh). The
// graph comes from the directory name, the query graphs from the files that the script
// writes (int32, the format of the paper's query files). Every operator keeps sorted lists
// and intersects them with std::set_intersection, so all methods have to agree with each
// other and with the stand-ins for HERO's own functions.
#include "hero_iface.hpp"
#include "prism_iface.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <numeric>
#include <set>
#include <string>
#include <vector>

namespace {

using Lists = std::vector<std::vector<int>>;

// The integers of a binary file of int, as the query files of the paper are.
void read_ints(const std::string& file, std::vector<int>& out) {
    std::ifstream in(file, std::ios::binary);
    in.seekg(0, std::ios::end);
    const size_t bytes = static_cast<size_t>(in.tellg());
    in.seekg(0, std::ios::beg);
    out.resize(bytes / sizeof(int));
    in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size() * sizeof(int)));
}

// The intersection of sorted lists, pairwise.
void chained(const Lists& adj, const std::vector<int>& sets, std::vector<int>& out) {
    out = adj[static_cast<size_t>(sets[0])];
    for (size_t i = 1; i < sets.size(); ++i) {
        std::vector<int> next;
        const auto& b = adj[static_cast<size_t>(sets[i])];
        std::set_intersection(out.begin(), out.end(), b.begin(), b.end(), std::back_inserter(next));
        out.swap(next);
    }
}

// The plan, as HERO derives it: start at a vertex of minimum degree, go
// depth-first, and list the earlier neighbours of every later position.
SmPlan plan_of(const Lists& adj) {
    const int k = static_cast<int>(adj.size());
    SmPlan plan;
    plan.k = k;
    plan.min_degree = static_cast<int>(adj[0].size());
    int first = 0;
    for (int i = 1; i < k; ++i)
        if (adj[static_cast<size_t>(i)].size() < static_cast<size_t>(plan.min_degree)) {
            plan.min_degree = static_cast<int>(adj[static_cast<size_t>(i)].size());
            first = i;
        }
    std::vector<char> seen(static_cast<size_t>(k), 0);
    std::function<void(int)> dfs = [&](int u) {
        seen[static_cast<size_t>(u)] = 1;
        plan.join_order.push_back(u);
        for (int v : adj[static_cast<size_t>(u)])
            if (!seen[static_cast<size_t>(v)]) dfs(v);
    };
    dfs(first);
    plan.connected = static_cast<int>(plan.join_order.size()) == k;
    std::vector<int> inverted(static_cast<size_t>(k), -1);
    for (size_t i = 0; i < plan.join_order.size(); ++i)
        inverted[static_cast<size_t>(plan.join_order[i])] = static_cast<int>(i);
    plan.join_idx_sequences.assign(static_cast<size_t>(k), {});
    for (size_t i = 1; i < plan.join_order.size(); ++i) {  // fewer positions if not connected
        const int curr = plan.join_order[i];
        for (int v : adj[static_cast<size_t>(curr)])
            if (inverted[static_cast<size_t>(v)] >= 0 && inverted[static_cast<size_t>(v)] < inverted[static_cast<size_t>(curr)])
                plan.join_idx_sequences[i].push_back(inverted[static_cast<size_t>(v)]);
    }
    return plan;
}

// A stand-in for HERO's own functions: its own search, duplicates looked up by a
// scan of the partial matching as in subgraph_matching_pipeline_helper, the limit fixed.
struct Original {
    const Lists& g;
    const SmPlan plan;
    long long res = 0, limit = 10;
    std::vector<int> partial;

    explicit Original(const Lists& graph, const Lists& query) : g(graph), plan(plan_of(query)) {}

    void enter() {
        if (partial.size() >= plan.join_idx_sequences.size()) return;  // out of range in HERO
        const std::vector<int>& sequence = plan.join_idx_sequences[partial.size()];
        if (sequence.empty()) return;
        std::vector<int> neis;
        for (int j : sequence) neis.push_back(partial[static_cast<size_t>(j)]);
        std::vector<int> candidates;
        if (sequence.size() == 1) {
            candidates = g[static_cast<size_t>(neis[0])];
        } else {
            chained(g, neis, candidates);
            if (partial.size() == static_cast<size_t>(plan.k - 1)) {
                res += static_cast<long long>(candidates.size());
                for (int u : partial)
                    if (std::find(candidates.begin(), candidates.end(), u) != candidates.end()) --res;
                return;
            }
        }
        for (int v : candidates) {
            if (res > limit) return;
            if (std::find(partial.begin(), partial.end(), v) != partial.end()) continue;
            partial.push_back(v);
            enter();
            partial.pop_back();
        }
    }

    long long run() {
        std::printf("Join length: ");
        for (size_t i = 1; i < plan.join_idx_sequences.size(); ++i)
            std::printf("%zu ", plan.join_idx_sequences[i].size());
        std::printf("\n");
        if (!plan.connected) {
            std::printf("query graph is not connected!\n");
            return 0;
        }
        for (int u = 0; u < static_cast<int>(g.size()); ++u) {
            if (res > limit) break;
            if (g[static_cast<size_t>(u)].size() < static_cast<size_t>(plan.min_degree)) continue;
            partial.push_back(u);
            enter();
            partial.pop_back();
        }
        return res;
    }
};

struct ListOperator : SmOperator {
    const Lists& g;
    bool cascade = true;  // false: every element of the smallest list looked up in the others
    explicit ListOperator(const Lists& adj) : g(adj) {}
    void neighbours(int u, std::vector<int>& out) override { out = g[static_cast<size_t>(u)]; }
    void intersect(const std::vector<int>& sets, std::vector<int>& out) override {
        if (cascade) {
            chained(g, sets, out);
            return;
        }
        size_t smallest = 0;
        for (size_t i = 1; i < sets.size(); ++i)
            if (g[static_cast<size_t>(sets[i])].size() < g[static_cast<size_t>(sets[smallest])].size()) smallest = i;
        for (int v : g[static_cast<size_t>(sets[smallest])]) {
            bool in_all = true;
            for (size_t i = 0; i < sets.size() && in_all; ++i) {
                const auto& b = g[static_cast<size_t>(sets[i])];
                in_all = std::binary_search(b.begin(), b.end(), v);
            }
            if (in_all) out.push_back(v);
        }
    }
};

}  // namespace

struct HeroIndex {
    int n = 0;
    Lists adj;
    std::vector<int> flat, offset;
};
struct HeroQueryGraph {
    Lists adj;
};

// The graph comes from the directory name: "stub-<vertices>-<width>". A ring lattice in
// which everyone is adjacent to the next `width` vertices in both directions, and a
// clique on the first eight vertices, so that the clique queries have matches.
HeroIndex* hero_load(const char* graphdir, const char*) {
    const std::string spec(graphdir);
    const size_t p1 = spec.find('-'), p2 = spec.find('-', p1 + 1);
    HeroIndex* h = new HeroIndex();
    h->n = std::atoi(spec.substr(p1 + 1, p2 - p1 - 1).c_str());
    const int width = std::atoi(spec.substr(p2 + 1).c_str());
    h->adj.resize(static_cast<size_t>(h->n));
    std::set<int> clique;
    for (int u = 0; u < h->n; ++u) {
        std::set<int> s;
        for (int d = 1; d <= width; ++d) {
            s.insert((u + d) % h->n);
            s.insert((u - d + h->n) % h->n);
        }
        if (u < 8) {
            clique.insert(u);
            s.insert(clique.begin(), clique.end());
        }
        h->adj[static_cast<size_t>(u)].assign(s.begin(), s.end());
        h->offset.push_back(static_cast<int>(h->flat.size()));
        h->flat.insert(h->flat.end(), s.begin(), s.end());
    }
    h->offset.push_back(static_cast<int>(h->flat.size()));
    return h;
}
void hero_destroy(HeroIndex* h) { delete h; }
int hero_vertex_num(const HeroIndex* h) { return h->n; }
int hero_degree(const HeroIndex* h, int u) { return static_cast<int>(h->adj[static_cast<size_t>(u)].size()); }
const int* hero_neighbors(const HeroIndex* h, int u) { return h->flat.data() + h->offset[static_cast<size_t>(u)]; }
double hero_build(HeroIndex*) { return 0; }
long long hero_node_count(const HeroIndex*) { return 0; }

// The query graphs are files of int: the offsets, then the adjacency.
HeroQueryGraph* hero_load_query(const char* querydir) {
    const std::string dir(querydir);
    std::vector<int> vlist, elist;
    read_ints(dir + "csr_vlist.bin", vlist);
    read_ints(dir + "csr_elist.bin", elist);
    HeroQueryGraph* q = new HeroQueryGraph();
    q->adj.resize(vlist.size() - 1);
    for (size_t u = 0; u + 1 < vlist.size(); ++u) {
        q->adj[u].assign(elist.begin() + vlist[u], elist.begin() + vlist[u + 1]);
        std::sort(q->adj[u].begin(), q->adj[u].end());
    }
    return q;
}
void hero_free_query_graph(HeroQueryGraph* q) { delete q; }
int hero_query_vertex_num(const HeroQueryGraph* q) { return static_cast<int>(q->adj.size()); }

double hero_sm_merge(HeroIndex* h, HeroQueryGraph* q, long long* matches) {
    *matches = Original(h->adj, q->adj).run();
    return 0;
}
double hero_sm_sib_pipeline(HeroIndex* h, HeroQueryGraph* q, long long* matches) {
    return hero_sm_merge(h, q, matches);
}
double hero_sm_sib_multijoin(HeroIndex* h, HeroQueryGraph* q, long long* matches) {
    return hero_sm_merge(h, q, matches);
}
long long hero_sm_limit() { return 10; }

SmPlan hero_sm_plan(const HeroQueryGraph* q) { return plan_of(q->adj); }
std::unique_ptr<SmOperator> hero_sm_operator(HeroIndex* h, HeroSmKind) {
    return std::make_unique<ListOperator>(ListOperator(h->adj));
}

std::unique_ptr<SmOperator> hero_sm_operator_scratch(HeroIndex* h, const int*) {
    return hero_sm_operator(h, kHeroSmMerge);
}

struct PrismIndex {
    Lists adj;
};
bool prism_available() { return true; }
PrismIndex* prism_create() { return new PrismIndex(); }
void prism_destroy(PrismIndex* p) { delete p; }
bool prism_set_mode(const char*) { return true; }
int prism_mode_code() { return 0; }
double prism_build(PrismIndex* p, int n, const int* const* adj, const int* deg) {
    p->adj.resize(static_cast<size_t>(n));
    for (int u = 0; u < n; ++u) p->adj[static_cast<size_t>(u)].assign(adj[u], adj[u] + deg[u]);
    return 0;
}
long long prism_memory_bytes(const PrismIndex*) { return 0; }
std::unique_ptr<SmOperator> prism_sm_operator(const PrismIndex* p, const int*, bool cascade,
                                              bool lists_for_two, bool, bool) {
    auto op = std::make_unique<ListOperator>(ListOperator(p->adj));
    op->cascade = cascade && !lists_for_two;
    return op;
}

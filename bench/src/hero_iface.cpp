#include "hero_iface.hpp"
#include "graph.hpp"
#include "SIBTree.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <string>

struct HeroQuery {
    std::vector<node> nodes;
    HeroQuery(const int* q, int d) : nodes(q, q + d) {}
};

struct HeroIndex {
    std::string graphdir;
    Graph* g = nullptr;
    SIB_Forest* sib = nullptr;     // SIB_Forest(g): the index of the paper
    SIB_Forest* sib_tc = nullptr;  // SIB_Forest(g, true): what main.cpp builds for TC
    ~HeroIndex() {
        delete sib_tc;
        delete sib;
        delete g;
    }
};

// Same loader as HERO/src/main.cpp.
static void load_vector(const std::string& file, std::vector<int>& vec) {
    std::ifstream fin(file);
    std::string line;
    while (std::getline(fin, line)) vec.push_back(std::stoi(line));
}

HeroIndex* hero_load(const char* graphdir, const char* ordering) {
    const std::string dir(graphdir), ord(ordering);
    std::ifstream probe(dir + "/origin/csr_elist.bin");
    if (!probe) return nullptr;

    HeroIndex* h = new HeroIndex();
    h->graphdir = dir;
    h->g = new Graph(dir + "/origin/csr_vlist.bin", dir + "/origin/csr_elist.bin");
    if (ord != "native") {
        std::vector<node> origin2new;
        load_vector(dir + "/" + ord + "/origin2new.txt", origin2new);
        h->g->reorder(origin2new);
    }
    return h;
}

void hero_destroy(HeroIndex* h) { delete h; }

int hero_vertex_num(const HeroIndex* h) { return static_cast<int>(h->g->get_vertex_num()); }
int hero_degree(const HeroIndex* h, int u) { return h->g->get_degree(u); }

const int* hero_neighbors(const HeroIndex* h, int u) {
    int cnt = 0;
    const node* p = h->g->get_neighbors(u, cnt);
    return p;
}

const int* hero_adjacency_data(const HeroIndex* h) { return h->g->get_csr_elist(); }

long long hero_adjacency_entries(const HeroIndex* h) {
    return static_cast<long long>(h->g->get_edge_num());
}

double hero_build(HeroIndex* h) {
    auto t0 = std::chrono::steady_clock::now();
    h->sib = new SIB_Forest(*h->g);
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

long long hero_node_count(const HeroIndex* h) {
    // SIB_Forest stores one node array for the whole graph; inds[n] is its length.
    return h->sib->get_inds()[h->g->get_vertex_num()];
}

HeroQuery* hero_make_query(const int* q, int d) { return new HeroQuery(q, d); }
void hero_free_query(HeroQuery* q) { delete q; }

static const std::vector<node>& nodes_of(const HeroQuery* q) { return q->nodes; }

long long hero_merge_pipeline(HeroIndex* h, const HeroQuery* q, std::vector<int>& out) {
    std::vector<node>& res = out;
    h->g->get_common_neighbors(nodes_of(q), res);
    return static_cast<long long>(res.size());
}

long long hero_sib_pipeline(HeroIndex* h, const HeroQuery* q, std::vector<int>& out) {
    return static_cast<long long>(h->sib->get_intersection_pipeline(nodes_of(q), out));
}

long long hero_sib_multijoin(HeroIndex* h, const HeroQuery* q, std::vector<int>& out) {
    return static_cast<long long>(h->sib->get_intersection(nodes_of(q), out));
}

struct HeroDm {
    std::vector<std::vector<node>> res;
};

HeroDm* hero_dm_new(int n) {
    HeroDm* d = new HeroDm();
    d->res.resize(n);
    return d;
}
void hero_dm_free(HeroDm* d) { delete d; }
int hero_dm_size(const HeroDm* d, int u) { return static_cast<int>(d->res[u].size()); }
const int* hero_dm_data(const HeroDm* d, int u) { return d->res[u].data(); }

using DmResult = std::vector<std::vector<node>>;

static double timed_dm(HeroIndex* h, HeroDm* d, ull (Graph::*merge)(DmResult&) const,
                      ull (SIB_Forest::*sib)(DmResult&)) {
    auto t0 = std::chrono::steady_clock::now();
    if (merge)
        (h->g->*merge)(d->res);
    else
        (h->sib->*sib)(d->res);
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

double hero_dm_merge(HeroIndex* h, HeroDm* d) { return timed_dm(h, d, &Graph::create_dominance_graph, nullptr); }
double hero_dm_sib_pipeline(HeroIndex* h, HeroDm* d) {
    return timed_dm(h, d, nullptr, &SIB_Forest::create_dominance_graph_pipeline);
}
double hero_dm_sib_multijoin(HeroIndex* h, HeroDm* d) {
    return timed_dm(h, d, nullptr, &SIB_Forest::create_dominance_graph);
}

struct HeroQueryGraph {
    Graph* g = nullptr;
    ~HeroQueryGraph() { delete g; }
};

HeroQueryGraph* hero_load_query(const char* querydir) {
    const std::string dir(querydir);
    HeroQueryGraph* q = new HeroQueryGraph();
    q->g = new Graph(dir + "csr_vlist.bin", dir + "csr_elist.bin");
    return q;
}
void hero_free_query_graph(HeroQueryGraph* q) { delete q; }
int hero_query_vertex_num(const HeroQueryGraph* q) {
    return static_cast<int>(q->g->get_vertex_num());
}

template <class Fn>
static double timed_sm(Fn run, long long* matches) {
    const auto t0 = std::chrono::steady_clock::now();
    const ull count = run();
    *matches = static_cast<long long>(count);
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

double hero_sm_merge(HeroIndex* h, HeroQueryGraph* q, long long* matches) {
    return timed_sm([&] { return h->g->subgraph_matching(*q->g); }, matches);
}
double hero_sm_sib_pipeline(HeroIndex* h, HeroQueryGraph* q, long long* matches) {
    return timed_sm([&] { return h->sib->subgraph_matching_pipeline(*q->g); }, matches);
}
double hero_sm_sib_multijoin(HeroIndex* h, HeroQueryGraph* q, long long* matches) {
    return timed_sm([&] { return h->sib->subgraph_matching(*q->g); }, matches);
}

long long hero_sm_limit() { return static_cast<long long>(SM_RES_SIZE); }

SmPlan hero_sm_plan(const HeroQueryGraph* q) {
    const Graph& query = *q->g;
    SmPlan plan;
    plan.k = static_cast<int>(query.get_vertex_num());
    if (plan.k == 0) {
        plan.connected = false;
        return plan;
    }
    // Start at a vertex of minimum degree, and go depth-first from there.
    plan.min_degree = query.get_degree(0);
    int first = 0;
    for (int i = 1; i < plan.k; ++i) {
        if (query.get_degree(i) < plan.min_degree) {
            plan.min_degree = query.get_degree(i);
            first = i;
        }
    }
    query.get_dfs_order(first, plan.join_order);
    plan.connected = static_cast<int>(plan.join_order.size()) == plan.k;
    std::vector<int> inverted(static_cast<size_t>(plan.k), -1);
    for (size_t i = 0; i < plan.join_order.size(); ++i)
        inverted[static_cast<size_t>(plan.join_order[i])] = static_cast<int>(i);
    plan.join_idx_sequences.assign(static_cast<size_t>(plan.k), {});
    std::vector<node> neis;
    // A query that is not connected reaches fewer positions; the search does not run then.
    for (size_t i = 1; i < plan.join_order.size(); ++i) {
        const node curr = plan.join_order[i];
        query.get_neighbors(curr, neis);
        for (node v : neis)
            if (inverted[static_cast<size_t>(v)] >= 0 && inverted[static_cast<size_t>(v)] < inverted[static_cast<size_t>(curr)])
                plan.join_idx_sequences[i].push_back(inverted[static_cast<size_t>(v)]);
    }
    return plan;
}

namespace {

struct HeroSmOperator : SmOperator {
    HeroIndex* h;
    HeroSmKind kind;
    HeroSmOperator(HeroIndex* index, HeroSmKind k) : h(index), kind(k) {}
    void neighbours(int u, std::vector<int>& out) override {
        if (kind == kHeroSmMerge) {
            h->g->get_neighbors(u, out);
            return;
        }
        for (SIB_Forest_Iterator it(*h->sib, u); it.is_valid; ++it) out.push_back(it.get_node());
    }
    void intersect(const std::vector<int>& sets, std::vector<int>& out) override {
        const std::vector<node>& s = sets;
        std::vector<node>& res = out;
        if (kind == kHeroSmMerge)
            h->g->get_common_neighbors(s, res);
        else if (kind == kHeroSmSibPipeline)
            h->sib->get_intersection_pipeline(s, res);
        else
            h->sib->get_intersection(s, res);
    }
};

}  // namespace

std::unique_ptr<SmOperator> hero_sm_operator(HeroIndex* h, HeroSmKind kind) {
    return std::make_unique<HeroSmOperator>(HeroSmOperator(h, kind));
}

namespace {

using Clock = std::chrono::steady_clock;

double since(Clock::time_point& t0) {
    const auto now = Clock::now();
    const double dt = std::chrono::duration<double>(now - t0).count();
    t0 = now;
    return dt;
}

// A run of nodes written into storage that has room for it.
struct NodeSink {
    SIB_Forest_Node* out;
    int count = 0;
    void push_back(SIB_Forest_Node nd) { out[count++] = nd; }
};

// What HERO's helpers do on the SIB forest, written down once more with counters
// and clocks: for the breakdown of SIB-Pipeline that two of the reviewers asked for, and
// for the fixed cost of a call of SIB-MultiJoin. The forest is read through its public
// accessors. The layout is that of SIB_Forest's constructor: the leaf level of a vertex
// comes first, then one level after the other up to the root, which is the last node; the
// children of a node follow from next_ptr in the order of the bits of val.
}  // namespace

struct HeroSibWalk {
    SIB_Forest* sib;
    const SIB_Forest_Node* vals;
    const int* inds;
    const int* deg;
    int height = 0;  // levels: as many as n has groups of six bits
    long long visited = 0;  // nodes read by the walks below since the last look
    std::vector<std::vector<int>> ptrs_stack;  // the multi-way walk: per level, the node of every set
    std::vector<SIB_Forest_Node> a, b;         // the tree form: an intermediate, and the next one

    HeroSibWalk(SIB_Forest& forest, int n, const int* degrees)
        : sib(&forest), vals(forest.get_vals()), inds(forest.get_inds()), deg(degrees) {
        for (int tmp = n; tmp; tmp >>= 6) ++height;
        ptrs_stack.resize(static_cast<size_t>(height));
    }

    // SIB_Forest::helper(node, node, ..., vector<node>&): two trees, the vertices written out
    void pair(int u_ptr, int v_ptr, int level, std::vector<int>& res) {
        const ull u_int = vals[u_ptr].val, v_int = vals[v_ptr].val;
        visited += 2;
        ull ans_int = u_int & v_int;
        if (ans_int == 0) return;
        if (level > 0) {
            if (ans_int == 1) {
                pair(vals[u_ptr].next_ptr, vals[v_ptr].next_ptr, level - 1, res);
            } else
                while (ans_int) {
                    const int tmp = __builtin_ctzll(ans_int);
                    ans_int &= ans_int - 1;
                    if (tmp == 0)
                        pair(vals[u_ptr].next_ptr, vals[v_ptr].next_ptr, level - 1, res);
                    else
                        pair(vals[u_ptr].next_ptr + __builtin_popcountll(u_int << (64 - tmp)),
                             vals[v_ptr].next_ptr + __builtin_popcountll(v_int << (64 - tmp)), level - 1, res);
                }
        } else {
            const int k = vals[u_ptr].base << 6;
            while (ans_int) {
                res.push_back(k + __builtin_ctzll(ans_int));
                ans_int &= (ans_int - 1);
            }
        }
    }

    // SIB_Forest::helper(node, node, ..., vector<SIB_Forest_Node>&): two trees, the leaf
    // nodes written out, which is the first step of a pipeline
    template <class Out>
    ull pair_leaves(int u_ptr, int v_ptr, int level, Out& out) {
        const ull u_int = vals[u_ptr].val, v_int = vals[v_ptr].val;
        visited += 2;
        ull ans_int = u_int & v_int;
        if (ans_int == 0) return 0;
        ull ans = 0;
        if (level > 0) {
            if (ans_int == 1) {
                ans += pair_leaves(vals[u_ptr].next_ptr, vals[v_ptr].next_ptr, level - 1, out);
            } else
                while (ans_int) {
                    const int tmp = 64 - __builtin_ctzll(ans_int);
                    const ull rest = ans_int & (ans_int - 1);
                    if (tmp == 64)
                        ans += pair_leaves(vals[u_ptr].next_ptr, vals[v_ptr].next_ptr, level - 1, out);
                    else
                        ans += pair_leaves(
                            vals[u_ptr].next_ptr + __builtin_popcountll(u_int << tmp),
                            vals[v_ptr].next_ptr + __builtin_popcountll(v_int << tmp), level - 1, out);
                    ans_int = rest;
                }
        } else {
            out.push_back(SIB_Forest_Node(vals[u_ptr].base, -1, ans_int));
            ans += __builtin_popcountll(ans_int);
        }
        return ans;
    }

    // SIB_Forest::get_intersection(node, const vector<SIB_Forest_Node>&, ...): a run of
    // leaf nodes against the leaf level of u, two pointers. The levels above u are not
    // looked at: every leaf node of u is read until one side runs out.
    ull flat(int u, const std::vector<SIB_Forest_Node>& tmp, std::vector<SIB_Forest_Node>& res) {
        int u_ind = inds[u], v_ind = 0;
        ull cnt = 0;
        while (u_ind < inds[u + 1] && v_ind < static_cast<int>(tmp.size())) {
            if (vals[u_ind].next_ptr >= 0) break;
            ++visited;
            const SIB_Forest_Node& t = tmp[static_cast<size_t>(v_ind)];
            if (vals[u_ind].base == t.base) {
                const ull v = vals[u_ind].val & t.val;
                if (v) {
                    cnt += __builtin_popcountll(v);
                    res.push_back(SIB_Forest_Node(vals[u_ind].base, -1, v));
                }
                ++u_ind;
                ++v_ind;
            } else if (vals[u_ind].base < t.base) {
                ++u_ind;
            } else {
                ++v_ind;
            }
        }
        return cnt;
    }

    // SIB_Forest::helper(node, const vector<SIB_Forest_Node>&, ..., vector<SIB_Forest_Node>&),
    // the one that is commented out in HERO: a tree of the graph against an
    // intermediate that has its levels above it.
    template <class Out>
    void tree_vs_temp(int u_ptr, int t_ptr, int level, const SIB_Forest_Node* tmp, Out& out) {
        const ull u_int = vals[u_ptr].val, v_int = tmp[t_ptr].val;
        visited += 2;
        ull ans_int = u_int & v_int;
        if (ans_int == 0) return;
        if (level > 0) {
            if (ans_int == 1) {
                tree_vs_temp(vals[u_ptr].next_ptr, tmp[t_ptr].next_ptr, level - 1, tmp, out);
            } else
                while (ans_int) {
                    const int tmp2 = 64 - __builtin_ctzll(ans_int);
                    const ull rest = ans_int & (ans_int - 1);
                    if (tmp2 == 64)
                        tree_vs_temp(vals[u_ptr].next_ptr, tmp[t_ptr].next_ptr, level - 1, tmp, out);
                    else
                        tree_vs_temp(vals[u_ptr].next_ptr + __builtin_popcountll(u_int << tmp2),
                                     tmp[t_ptr].next_ptr + __builtin_popcountll(v_int << tmp2), level - 1,
                                     tmp, out);
                    ans_int = rest;
                }
        } else {
            out.push_back(SIB_Forest_Node(vals[u_ptr].base, -1, ans_int));
        }
    }

    // The buffers keep whatever room they were given.
    static void make_room(std::vector<SIB_Forest_Node>& buf, size_t nodes) {
        while (buf.size() < nodes) buf.emplace_back(0, -1, 0);
    }

    static void decode(const SIB_Forest_Node* leaves, int count, std::vector<int>& res) {
        for (int i = 0; i < count; ++i) {
            const int k = leaves[i].base << 6;
            ull v = leaves[i].val;
            while (v) {
                res.push_back(k | __builtin_ctzll(v));
                v &= (v - 1);
            }
        }
    }

    // SIB_Forest::get_intersection_pipeline: a first pairwise intersection that gives leaf
    // nodes, then those against the leaf level of every further set, then the vertices.
    // Allocates as that function does: two vectors per call, and the exact size at the end
    // of every step (shrink_to_fit).
    template <bool kTime>
    long long pipeline_flat(const std::vector<int>& nodes, std::vector<int>& res, SibPhases& ph) {
        res.clear();
        const size_t d = nodes.size();
        if (d == 0) return 0;
        if (d == 2) {
            const int u = nodes[0], v = nodes[1];
            if (inds[u] == inds[u + 1] || inds[v] == inds[v + 1]) return 0;
            res.reserve(static_cast<size_t>(deg[u]));
            pair(inds[u + 1] - 1, inds[v + 1] - 1, height - 1, res);
            res.shrink_to_fit();
            return static_cast<long long>(res.size());
        }
        [[maybe_unused]] Clock::time_point t0{};
        if constexpr (kTime) t0 = Clock::now();
        std::vector<SIB_Forest_Node> last, next;
        ull ans = 0;
        const int u = nodes[0], v = nodes[1];
        if (inds[u] != inds[u + 1] && inds[v] != inds[v + 1]) {
            last.reserve(static_cast<size_t>(inds[u + 1] - inds[u]));
            ans = pair_leaves(inds[u + 1] - 1, inds[v + 1] - 1, height - 1, last);
            last.shrink_to_fit();
        }
        ph.intermediate_nodes += static_cast<long long>(last.size());
        if constexpr (kTime) ph.first_pair_s += since(t0);
        for (size_t i = 2; i < d; ++i) {
            next.reserve(last.size());
            flat(nodes[i], last, next);
            next.shrink_to_fit();
            last.swap(next);
            next.clear();
            ph.intermediate_nodes += static_cast<long long>(last.size());
        }
        if constexpr (kTime) ph.merge_s += since(t0);
        if (last.empty()) return 0;
        res.reserve(static_cast<size_t>(ans));
        decode(last.data(), static_cast<int>(last.size()), res);
        res.shrink_to_fit();
        if constexpr (kTime) ph.decode_s += since(t0);
        return static_cast<long long>(res.size());
    }

    // The form the paper describes: after every step the intermediate is an SIB-tree again,
    // through HERO's create_tmp_index, and the next set meets it tree against tree.
    // Nothing is allocated per call except the result. With smallest_first the sets are
    // taken in the order of their size, the smallest first.
    template <bool kTime>
    long long pipeline_keep(const std::vector<int>& nodes, std::vector<int>& res, SibPhases& ph,
                            bool smallest_first) {
        res.clear();
        const size_t d = nodes.size();
        if (d < 3) return pipeline_flat<kTime>(nodes, res, ph);
        int largest = 0;
        for (int u : nodes) {
            if (inds[u] == inds[u + 1]) return 0;
            largest = std::max(largest, inds[u + 1] - inds[u]);
        }
        std::vector<int> order(d);
        for (size_t i = 0; i < d; ++i) order[i] = static_cast<int>(i);
        if (smallest_first)
            std::stable_sort(order.begin(), order.end(), [&](int x, int y) {
                return deg[nodes[static_cast<size_t>(x)]] < deg[nodes[static_cast<size_t>(y)]];
            });
        // Room for an intermediate with its levels: every leaf node of the largest set on
        // a level of its own, which is the most the levels above can take.
        const size_t room = static_cast<size_t>(largest) * static_cast<size_t>(height) + 8;
        make_room(a, room);
        make_room(b, room);

        [[maybe_unused]] Clock::time_point t0{};
        if constexpr (kTime) t0 = Clock::now();
        const int u = nodes[static_cast<size_t>(order[0])], v = nodes[static_cast<size_t>(order[1])];
        NodeSink first{a.data()};
        const ull ans = pair_leaves(inds[u + 1] - 1, inds[v + 1] - 1, height - 1, first);
        ph.intermediate_nodes += first.count;
        if constexpr (kTime) ph.first_pair_s += since(t0);
        int total = first.count;  // the leaves of the intermediate, and with the levels above them
        for (size_t i = 2; i < d && total > 0; ++i) {
            const int w = nodes[static_cast<size_t>(order[i])];
            const int leaves = total;
            sib->create_tmp_index(total, a.data());
            ph.intermediate_nodes += total - leaves;
            if constexpr (kTime) ph.rebuild_s += since(t0);
            NodeSink nxt{b.data()};
            tree_vs_temp(inds[w + 1] - 1, total - 1, height - 1, a.data(), nxt);
            if constexpr (kTime) ph.tree_s += since(t0);
            ph.intermediate_nodes += nxt.count;
            a.swap(b);
            total = nxt.count;
        }
        if (total == 0) return 0;
        res.reserve(static_cast<size_t>(ans));
        decode(a.data(), total, res);
        res.shrink_to_fit();
        if constexpr (kTime) ph.decode_s += since(t0);
        return static_cast<long long>(res.size());
    }

    // SIB_Forest::get_intersection(const vector<node>&, vector<node>&): the same walk, with
    // the pointer stack and the output kept between the calls, and no exact-size copy.
    void multijoin(const std::vector<int>& sets, std::vector<int>& out) {
        const int d = static_cast<int>(sets.size());
        if (d == 2) {
            const int u = sets[0], v = sets[1];
            if (inds[u] == inds[u + 1] || inds[v] == inds[v + 1]) return;
            pair(inds[u + 1] - 1, inds[v + 1] - 1, height - 1, out);
            return;
        }
        for (int i = 0; i < d; ++i)
            if (deg[sets[static_cast<size_t>(i)]] == 0) return;
        for (auto& level : ptrs_stack)
            if (static_cast<int>(level.size()) < d) level.resize(static_cast<size_t>(d));
        int* ptrs = ptrs_stack[static_cast<size_t>(height - 1)].data();
        for (int i = 0; i < d; ++i) ptrs[i] = inds[sets[static_cast<size_t>(i)] + 1] - 1;
        multi(d, height - 1, out);
    }

    // SIB_Forest::helper(const vector<node>&, ptrs_stack, level, vector<node>&)
    ull multi(int d, int level, std::vector<int>& res) {
        const int* ptrs = ptrs_stack[static_cast<size_t>(level)].data();
        visited += d;
        ull ans_int = vals[ptrs[0]].val;
        for (int i = 0; i < d; ++i) ans_int &= vals[ptrs[i]].val;
        if (ans_int == 0) return 0;
        ull ans = 0;
        if (level > 0) {
            int* next = ptrs_stack[static_cast<size_t>(level - 1)].data();
            if (ans_int == 1) {
                for (int i = 0; i < d; ++i) next[i] = vals[ptrs[i]].next_ptr;
                ans += multi(d, level - 1, res);
            } else
                while (ans_int) {
                    const int tmp = 64 - __builtin_ctzll(ans_int);
                    ans_int &= ans_int - 1;
                    if (tmp == 64)
                        for (int i = 0; i < d; ++i) next[i] = vals[ptrs[i]].next_ptr;
                    else
                        for (int i = 0; i < d; ++i)
                            next[i] = vals[ptrs[i]].next_ptr + __builtin_popcountll(vals[ptrs[i]].val << tmp);
                    ans += multi(d, level - 1, res);
                }
        } else {
            ans += __builtin_popcountll(ans_int);
            const int k = vals[ptrs[0]].base << 6;
            while (ans_int) {
                res.push_back(k | __builtin_ctzll(ans_int));
                ans_int &= (ans_int - 1);
            }
        }
        return ans;
    }
};

namespace {

// The search of SM over HeroSibWalk.
struct HeroSibWalkOperator : SmOperator {
    HeroSibWalk w;
    HeroSibWalkOperator(HeroIndex* h, const int* deg)
        : w(*h->sib, static_cast<int>(h->g->get_vertex_num()), deg) {}
    void neighbours(int u, std::vector<int>& out) override {
        for (SIB_Forest_Iterator it(*w.sib, u); it.is_valid; ++it) out.push_back(it.get_node());
    }
    void intersect(const std::vector<int>& sets, std::vector<int>& out) override { w.multijoin(sets, out); }
};

}  // namespace

std::unique_ptr<SmOperator> hero_sm_operator_scratch(HeroIndex* h, const int* deg) {
    return std::make_unique<HeroSibWalkOperator>(HeroSibWalkOperator(h, deg));
}

HeroSibWalk* hero_sib_walk_new(HeroIndex* h, const int* deg) {
    return new HeroSibWalk(*h->sib, static_cast<int>(h->g->get_vertex_num()), deg);
}
void hero_sib_walk_free(HeroSibWalk* w) { delete w; }

long long hero_sib_walk_take_visited(HeroSibWalk* w) {
    const long long v = w->visited;
    w->visited = 0;
    return v;
}

long long hero_sib_pipeline_flat(HeroSibWalk* w, const HeroQuery* q, std::vector<int>& out, SibPhases* phases) {
    SibPhases none;
    return phases ? w->pipeline_flat<true>(nodes_of(q), out, *phases)
                  : w->pipeline_flat<false>(nodes_of(q), out, none);
}

long long hero_sib_pipeline_keep(HeroSibWalk* w, const HeroQuery* q, std::vector<int>& out,
                                 SibPhases* phases, bool smallest_first) {
    SibPhases none;
    return phases ? w->pipeline_keep<true>(nodes_of(q), out, *phases, smallest_first)
                  : w->pipeline_keep<false>(nodes_of(q), out, none, smallest_first);
}

long long hero_sib_multijoin_scratch(HeroSibWalk* w, const HeroQuery* q, std::vector<int>& out) {
    w->multijoin(nodes_of(q), out);
    return static_cast<long long>(out.size());
}

double hero_dm_sib_multijoin_scratch(HeroIndex* h, HeroDm* d, const int* deg,
                                      bool result_as_in_heromultijoin) {
    HeroSibWalk w(*h->sib, static_cast<int>(h->g->get_vertex_num()), deg);
    const int n = static_cast<int>(h->g->get_vertex_num());
    const auto t0 = std::chrono::steady_clock::now();
    // SIB_Forest::create_dominance_graph
    for (int u = 0; u < n; ++u) {
        if (deg[u] == 0) continue;
        if (deg[u] == 1) {  // the neighbour list of the single neighbour
            int v = -1;
            for (SIB_Forest_Iterator it(*h->sib, u); it.is_valid; ++it) v = it.get_node();
            d->res[u].reserve(static_cast<size_t>(deg[v]));
            for (SIB_Forest_Iterator it(*h->sib, v); it.is_valid; ++it) d->res[u].push_back(it.get_node());
            continue;
        }
        std::vector<node> nodes;  // new for every call, as in HERO
        nodes.reserve(static_cast<size_t>(deg[u]));
        for (SIB_Forest_Iterator it(*h->sib, u); it.is_valid; ++it) nodes.push_back(it.get_node());
        // Room for the smallest of the sets, an upper bound of the answer; HERO
        // reserves the first set's degree and then shrinks the vector to the answer's size.
        if (result_as_in_heromultijoin) {
            d->res[u].reserve(static_cast<size_t>(deg[nodes[0]]));
            w.multijoin(nodes, d->res[u]);
            d->res[u].shrink_to_fit();
        } else {
            int smallest = deg[nodes[0]];
            for (node v : nodes) smallest = std::min(smallest, deg[v]);
            d->res[u].reserve(static_cast<size_t>(smallest));
            w.multijoin(nodes, d->res[u]);
        }
    }
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

double hero_dm_sib_multijoin_arrays(HeroIndex* h, HeroDm* d) {
    const int n = static_cast<int>(h->g->get_vertex_num());
    const auto t0 = std::chrono::steady_clock::now();
    for (int u = 0; u < n; ++u) {  // SIB_Forest::create_dominance_graph
        const int du = hero_degree(h, u);
        if (du == 0) continue;
        const int* nb = hero_neighbors(h, u);
        if (du == 1) {
            const int v = nb[0];
            d->res[u].assign(hero_neighbors(h, v), hero_neighbors(h, v) + hero_degree(h, v));
            continue;
        }
        HeroQuery* hq = hero_make_query(nb, du);
        hero_sib_multijoin(h, hq, d->res[u]);
        hero_free_query(hq);
    }
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

// ---- triangle counting (task TC) and maximal clique enumeration (task MC) ------------------

long long hero_tc_merge(HeroIndex* h) { return static_cast<long long>(h->g->cnt_tri_merge()); }

double hero_build_tc(HeroIndex* h) {
    const auto t0 = std::chrono::steady_clock::now();
    delete h->sib_tc;
    h->sib_tc = new SIB_Forest(*h->g, true);
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

long long hero_tc_sib(HeroIndex* h) { return static_cast<long long>(h->sib_tc->cnt_tri()); }

// SIB_Forest::cnt_tri as it reads once a fault of the iterator is removed. The forest lays
// out the nodes of a vertex from its first neighbour, which can be one of degree 1 and then
// left out: when the first neighbour that stays lies in a later block of 64 ids, the first
// node holds no bit. SIB_Forest_Iterator starts on that node all the same and hands out one
// vertex that is not a neighbour (base * 64 + 64), which is counted. Here the leaf nodes are
// walked directly and a node without a bit is skipped.
long long hero_tc_sib_fixed(HeroIndex* h) {
    SIB_Forest& f = *h->sib_tc;
    const int n = static_cast<int>(h->g->get_vertex_num());
    const int* inds = f.get_inds();
    const SIB_Forest_Node* vals = f.get_vals();
    ull res = 0;
    for (int u = 0; u < n; ++u) {
        for (int i = inds[u]; i < inds[u + 1] && vals[i].next_ptr < 0; ++i) {
            ull bits = vals[i].val;
            while (bits) {
                const int v = (vals[i].base << 6) | __builtin_ctzll(bits);
                bits &= bits - 1;
                res += f.count_intersection(u, v);
            }
        }
    }
    return static_cast<long long>(res);
}

double hero_mc_merge(HeroIndex* h, long long* cliques) {
    const auto t0 = std::chrono::steady_clock::now();
    *cliques = static_cast<long long>(h->g->maximal_cliques());
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

double hero_mc_sib(HeroIndex* h, long long* cliques) {
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<int> order;
    h->g->degenracy_order(order);
    *cliques = static_cast<long long>(h->sib->maximal_clique(order));
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

namespace {

// Graph::Tomita of HERO (src/graph.cpp), line for line; the choice of the pivot (the
// lines behind the commented "node u = SelectPivot(g, P);" there) is the parameter `rule`.
void tomita_copy(Graph* g, std::vector<node>& P, std::vector<node>& X, ull& res, McPivot rule) {
    if (P.empty()) {
        if (X.empty()) res++;
        return;
    }
    node u = P[0];
    if (rule == kMcPivotQf2) {
        // As choose_pivot_qf of mc_engine.cpp, the rule of the four other columns: P first, then
        // X; the vertex with the largest degree in the graph; the first one wins a tie.
        long long best = -1;
        for (auto v : P) {
            const long long d = g->get_degree(v);
            if (d > best) {
                best = d;
                u = v;
            }
        }
        for (auto v : X) {
            const long long d = g->get_degree(v);
            if (d > best) {
                best = d;
                u = v;
            }
        }
    } else {
        // Their rule: the vertex of P with the most neighbours in P; the first one wins a tie.
        int max_intersect = 0;
        for (auto v : P) {
            const int intersect = static_cast<int>(g->cnt_common_neighbors(v, P));
            if (intersect > max_intersect) {
                max_intersect = intersect;
                u = v;
            }
        }
    }
    int iter_p = 0;
    int nbr = 0;
    const node* nu = g->get_neighbors(u, nbr);  // csr_elist + csr_vlist[u], as their loop reads it
    int iter_u = 0;
    int ps = static_cast<int>(P.size());
    int xs = static_cast<int>(X.size());
    while (iter_p != ps) {
        if (iter_u == nbr || P[iter_p] < nu[iter_u]) {
            const node v = P[iter_p];
            const int gvs = g->get_degree(v);
            std::vector<node> NP;
            NP.reserve(std::min(ps, gvs));
            std::vector<node> NX;
            NX.reserve(std::min(xs, gvs));
            g->get_common_neighbors(v, X, NX);
            g->get_common_neighbors(v, P, NP);
            tomita_copy(g, NP, NX, res, rule);
            P.erase(P.begin() + iter_p);
            X.insert(std::lower_bound(X.begin(), X.end(), v), v);
            xs++;
            ps--;
        } else if (P[iter_p] == nu[iter_u]) {
            iter_p++;
            iter_u++;
        } else
            iter_u++;
    }
}

}  // namespace

// Graph::maximal_cliques of HERO as it is (without its printf), timed as hero_mc_merge is.
double hero_mc_native_copy(HeroIndex* h, long long* cliques, McPivot rule) {
    const auto t0 = std::chrono::steady_clock::now();
    Graph* g = h->g;
    ull result = 0;
    std::vector<int> DegenOrder;
    g->degenracy_order(DegenOrder);
    std::vector<bool> visited(g->get_vertex_num(), false);
    for (auto u : DegenOrder) {
        std::vector<node> neis;
        g->get_neighbors(u, neis);
        std::vector<node> P;
        P.reserve(neis.size());
        std::vector<node> X;
        X.reserve(neis.size());
        for (auto j : neis) {
            if (visited[j])
                X.push_back(j);
            else
                P.push_back(j);
        }
        P.shrink_to_fit();
        X.shrink_to_fit();
        tomita_copy(g, P, X, result, rule);
        visited[u] = true;
    }
    *cliques = static_cast<long long>(result);
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

void hero_mc_degeneracy_order(HeroIndex* h, std::vector<int>& order) { h->g->degenracy_order(order); }

namespace {

long long count_common(const int* a, int na, const int* b, int nb) {
    long long cnt = 0;
    for (int i = 0, j = 0; i < na && j < nb;) {
        if (a[i] == b[j]) {
            ++cnt;
            ++i;
            ++j;
        } else if (a[i] < b[j]) {
            ++i;
        } else {
            ++j;
        }
    }
    return cnt;
}

// The sets of one depth, handed out again by restrict(): the search is depth-first.
template <class Sets>
Sets* pooled(std::vector<std::unique_ptr<Sets>>& pool, int depth) {
    if (pool.size() <= static_cast<size_t>(depth)) pool.resize(static_cast<size_t>(depth) + 1);
    if (!pool[static_cast<size_t>(depth)]) pool[static_cast<size_t>(depth)].reset(new Sets());
    return pool[static_cast<size_t>(depth)].get();
}

// Merge over the adjacency array: P and X as sorted lists, as Graph::Tomita keeps them.
struct MergeSets : McSets {
    std::vector<int> p, x;
};

struct MergeMcOperator : McOperator {
    std::vector<const int*> adj;
    std::vector<int> deg;
    std::vector<std::unique_ptr<MergeSets>> pool;

    MergeMcOperator(const HeroIndex* h, int n) : deg(static_cast<size_t>(n)) {
        adj.reserve(static_cast<size_t>(n));
        for (int u = 0; u < n; ++u) {
            adj.push_back(hero_neighbors(h, u));
            deg[static_cast<size_t>(u)] = hero_degree(h, u);
        }
    }
    static MergeSets* s(McSets* v) { return static_cast<MergeSets*>(v); }
    static const MergeSets* s(const McSets* v) { return static_cast<const MergeSets*>(v); }

    McSets* root(int u, const std::vector<char>& visited) override {
        MergeSets* t = new MergeSets();
        for (int k = 0; k < deg[static_cast<size_t>(u)]; ++k) {
            const int v = adj[static_cast<size_t>(u)][k];
            if (visited[static_cast<size_t>(v)])
                t->x.push_back(v);
            else
                t->p.push_back(v);
        }
        return t;
    }
    void destroy(McSets* v) override { delete s(v); }
    long long size_p(const McSets* v) override { return static_cast<long long>(s(v)->p.size()); }
    bool empty_s(const McSets* v) override { return s(v)->p.empty() && s(v)->x.empty(); }
    bool choose_pivot(const McSets* v, int* pivot) override {
        // As Graph::Tomita: every vertex of P against P, the first one wins a tie.
        const std::vector<int>& p = s(v)->p;
        if (p.empty()) return false;
        *pivot = p[0];
        long long best = 0;
        for (int c : p) {
            const long long cnt = count_common(adj[static_cast<size_t>(c)], deg[static_cast<size_t>(c)],
                                                p.data(), static_cast<int>(p.size()));
            if (cnt > best) {
                best = cnt;
                *pivot = c;
            }
        }
        return true;
    }
    bool next_branch(const McSets* v, int pivot, McCursor* cur, int* out) override {
        // P \ N(pivot) by one walk over both lists. The caller erases *out from P before the
        // next call, so the next vertex of P is at the same place.
        if (cur->a < 0) {
            cur->a = 0;
            cur->b = 0;
        }
        const std::vector<int>& p = s(v)->p;
        const int* np = adj[static_cast<size_t>(pivot)];
        const int nn = deg[static_cast<size_t>(pivot)];
        while (cur->a < static_cast<long long>(p.size())) {
            const int w = p[static_cast<size_t>(cur->a)];
            if (cur->b >= nn || w < np[cur->b]) {
                *out = w;
                return true;
            }
            if (np[cur->b] < w) {
                ++cur->b;
                continue;
            }
            ++cur->a;
            ++cur->b;
        }
        return false;
    }
    void list_p(const McSets* v, std::vector<int>& out) override {
        out.insert(out.end(), s(v)->p.begin(), s(v)->p.end());
    }
    void list_x(const McSets* v, std::vector<int>& out) override {
        out.insert(out.end(), s(v)->x.begin(), s(v)->x.end());
    }
    long long count_p(const McSets* v, int u) override {
        return count_common(adj[static_cast<size_t>(u)], deg[static_cast<size_t>(u)], s(v)->p.data(),
                            static_cast<int>(s(v)->p.size()));
    }
    McSets* restrict(int v, const McSets* old, int depth) override {
        // As Graph::Tomita: NX = X ∩ N(v), NP = P ∩ N(v).
        MergeSets* t = pooled(pool, depth);
        t->x.clear();
        t->p.clear();
        const int* nv = adj[static_cast<size_t>(v)];
        const int nd = deg[static_cast<size_t>(v)];
        for (const std::vector<int>* from : {&s(old)->x, &s(old)->p}) {
            std::vector<int>& to = from == &s(old)->x ? t->x : t->p;
            int j = 0;
            for (int w : *from) {
                while (j < nd && nv[j] < w) ++j;
                if (j < nd && nv[j] == w) to.push_back(w);
            }
        }
        return t;
    }
    void move_to_x(int v, McSets* old) override {
        MergeSets* t = s(old);
        t->p.erase(std::lower_bound(t->p.begin(), t->p.end(), v));
        t->x.insert(std::lower_bound(t->x.begin(), t->x.end(), v), v);
    }
};

// SIB over the forest: S = P ∪ X as nodes (base, val_s, val_p), as SIB_Forest::Tomita keeps
// it; an intersection with the neighbours of a vertex goes through the *_mix functions.
struct SibSets : McSets {
    std::vector<Temp_Tree_Node> s;
    long long p_cnt = 0;
};

struct SibMcOperator : McOperator {
    SIB_Forest* sib;
    std::vector<std::unique_ptr<SibSets>> pool;
    explicit SibMcOperator(const HeroIndex* h) : sib(h->sib) {}
    static SibSets* s(McSets* v) { return static_cast<SibSets*>(v); }
    static const SibSets* s(const McSets* v) { return static_cast<const SibSets*>(v); }

    McSets* root(int u, const std::vector<char>& visited) override {
        // The neighbours of u, ascending, one node per block of 64 ids.
        SibSets* t = new SibSets();
        SIB_Forest_Iterator it(*sib, u);
        int base = -1;
        ull s_state = 0, p_state = 0;
        auto flush = [&]() {
            if (base >= 0) {
                t->s.emplace_back(base, s_state, p_state);
                t->p_cnt += __builtin_popcountll(p_state);
            }
        };
        for (; it.is_valid; ++it) {
            const int v = it.get_node();
            if ((v >> 6) != base) {
                flush();
                base = v >> 6;
                s_state = p_state = 0;
            }
            const ull bit = static_cast<ull>(1) << (v & 63);
            s_state |= bit;
            if (!visited[static_cast<size_t>(v)]) p_state |= bit;
        }
        flush();
        return t;
    }
    void destroy(McSets* v) override { delete s(v); }
    long long size_p(const McSets* v) override { return s(v)->p_cnt; }
    bool empty_s(const McSets* v) override { return s(v)->s.empty(); }
    bool choose_pivot(const McSets* v, int* pivot) override {
        // As SIB_Forest::Tomita: every vertex of P against the set, the first one wins a tie.
        const std::vector<Temp_Tree_Node>& set = s(v)->s;
        size_t first = 0;
        while (first < set.size() && set[first].val_p == 0) ++first;
        if (first == set.size()) return false;
        *pivot = static_cast<int>((set[first].base << 6) | __builtin_ctzll(set[first].val_p));
        long long best = 0;
        for (const Temp_Tree_Node& blk : set) {
            ull p = blk.val_p;
            while (p) {
                const int c = static_cast<int>((blk.base << 6) | __builtin_ctzll(p));
                p &= p - 1;
                const long long cnt = static_cast<long long>(sib->count_intersection_mix(c, set));
                if (cnt > best) {
                    best = cnt;
                    *pivot = c;
                }
            }
        }
        return true;
    }
    bool next_branch(const McSets* v, int pivot, McCursor* cur, int* out) override {
        // As SIB_Forest::Tomita: the nodes of P against the leaf nodes of the pivot, base by
        // base; the bits of a node are taken from a copy, as the node itself loses the bits
        // that were handed out.
        const SibSets* t = s(v);
        const int* inds = sib->get_inds();
        const SIB_Forest_Node* vals = sib->get_vals();
        if (cur->a < 0) {  // the first node with a vertex of P
            size_t i = 0;
            while (i < t->s.size() && t->s[i].val_p == 0) ++i;
            cur->a = static_cast<long long>(i);
            cur->b = 0;
            cur->c = inds[pivot];
        }
        const int end = inds[pivot + 1];
        while (cur->a < static_cast<long long>(t->s.size())) {
            const Temp_Tree_Node& blk = t->s[static_cast<size_t>(cur->a)];
            if (cur->b == 0) {  // entering the node: its vertices of P \ N(pivot)
                ull left = blk.val_p;
                int u_ind = static_cast<int>(cur->c);
                while (u_ind < end && vals[u_ind].next_ptr < 0 && vals[u_ind].base < blk.base) ++u_ind;
                if (u_ind < end && vals[u_ind].next_ptr < 0 && vals[u_ind].base == blk.base)
                    left &= ~vals[u_ind].val;
                cur->c = u_ind;
                cur->b = static_cast<long long>(left);
            }
            ull left = static_cast<ull>(cur->b);
            if (left == 0) {
                ++cur->a;
                cur->b = 0;
                continue;
            }
            *out = static_cast<int>((blk.base << 6) | __builtin_ctzll(left));
            cur->b = static_cast<long long>(left & (left - 1));
            return true;
        }
        return false;
    }
    void list_p(const McSets* v, std::vector<int>& out) override {
        for (const Temp_Tree_Node& blk : s(v)->s) {
            ull p = blk.val_p;
            while (p) {
                out.push_back(static_cast<int>((blk.base << 6) | __builtin_ctzll(p)));
                p &= p - 1;
            }
        }
    }
    void list_x(const McSets* v, std::vector<int>& out) override {
        for (const Temp_Tree_Node& blk : s(v)->s) {
            ull x = blk.val_s & ~blk.val_p;
            while (x) {
                out.push_back(static_cast<int>((blk.base << 6) | __builtin_ctzll(x)));
                x &= x - 1;
            }
        }
    }
    long long count_p(const McSets* v, int u) override {
        // count_intersection_mix counts the neighbours of u that lie in P (val_p).
        return static_cast<long long>(sib->count_intersection_mix(u, s(v)->s));
    }
    McSets* restrict(int v, const McSets* old, int depth) override {
        SibSets* t = pooled(pool, depth);
        t->s.clear();
        t->p_cnt = static_cast<long long>(sib->get_intersection_mix(v, s(old)->s, t->s));
        return t;
    }
    void move_to_x(int v, McSets* old) override {
        SibSets* t = s(old);
        const int base = v >> 6;
        int lo = 0, hi = static_cast<int>(t->s.size());
        while (lo < hi) {
            const int mid = (lo + hi) / 2;
            if (t->s[static_cast<size_t>(mid)].base < base)
                lo = mid + 1;
            else
                hi = mid;
        }
        t->s[static_cast<size_t>(lo)].val_p &= ~(static_cast<ull>(1) << (v & 63));
        --t->p_cnt;
    }
};

}  // namespace

std::unique_ptr<McOperator> hero_mc_operator(const HeroIndex* h, int n, HeroMcKind kind) {
    if (kind == kHeroMcMerge) return std::unique_ptr<McOperator>(new MergeMcOperator(h, n));
    return std::unique_ptr<McOperator>(new SibMcOperator(h));
}

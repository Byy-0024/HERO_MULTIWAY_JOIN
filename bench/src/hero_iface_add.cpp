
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

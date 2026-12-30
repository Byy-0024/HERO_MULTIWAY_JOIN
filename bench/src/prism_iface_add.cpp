
// ---- triangle counting (task TC) and maximal clique enumeration (task MC) ------------------

long long prism_tc(PrismIndex* p, int n, const int* const* adj, const int* deg) {
    long long res = 0;
    std::vector<std::uint64_t> out;
    for (int u = 0; u < n; ++u) {
        for (int k = 0; k < deg[u]; ++k) {
            const int v = adj[u][k];
            out.clear();  // PRISM appends to the list
            PRISM::intersect(*p->sets[static_cast<size_t>(u)], *p->sets[static_cast<size_t>(v)], out);
            res += static_cast<long long>(out.size());
        }
    }
    return res;
}

namespace {

long long size_of(const PRISM& set) { return set.root ? static_cast<long long>(set.getSize()) : 0; }

template <class Fn>
void for_each(const PRISM& set, Fn fn) {
    for (PRISM::Iterator it = set.begin(); it != set.end(); ++it) fn(*it);
}

// PRISM sets take sorted arrays; an empty array makes an empty set.
void build(PRISM& set, const std::vector<std::uint64_t>& values) {
    set = PRISM();
    if (!values.empty()) set.buildSet(values.size(), values.data());
}

// The sets of one depth, handed out again by restrict(): the search is depth-first.
struct PrismMcSets : McSets {
    PRISM p, x;
    std::vector<std::uint64_t> moved;  // the vertices moved from P to X at this level, ascending
    std::vector<int> branch;           // the list P \ N(pivot) of the level's branch loop
};

struct PrismMcOperator : McOperator {
    const PrismIndex* idx;
    int n;
    std::vector<std::unique_ptr<PrismMcSets>> pool;
    std::vector<std::uint64_t> scratch;  // the vertices of P while the pivot is chosen
    std::vector<std::uint64_t> common;   // the list a count is read from

    PrismMcOperator(const PrismIndex* index, int vertices) : idx(index), n(vertices) {}
    static PrismMcSets* s(McSets* v) { return static_cast<PrismMcSets*>(v); }
    static const PrismMcSets* s(const McSets* v) { return static_cast<const PrismMcSets*>(v); }

    McSets* root(int u, const std::vector<char>& visited) override {
        PrismMcSets* t = new PrismMcSets();
        std::vector<std::uint64_t> lp, lx;
        for_each(*idx->sets[static_cast<size_t>(u)], [&](std::uint64_t w) {
            (visited[static_cast<size_t>(w)] ? lx : lp).push_back(w);
        });
        build(t->p, lp);
        build(t->x, lx);
        return t;
    }
    void destroy(McSets* v) override { delete s(v); }
    long long size_p(const McSets* v) override { return size_of(s(v)->p); }
    bool empty_s(const McSets* v) override { return !s(v)->p.root && !s(v)->x.root; }
    bool choose_pivot(const McSets* v, int* pivot) override {
        const PrismMcSets* t = s(v);
        if (!t->p.root) return false;
        scratch.clear();
        for_each(t->p, [&](std::uint64_t w) { scratch.push_back(w); });
        *pivot = static_cast<int>(scratch[0]);
        long long best = 0;
        for (std::uint64_t w : scratch) {  // ascending
            common.clear();  // PRISM appends to the list
            PRISM::intersect(t->p, *idx->sets[static_cast<size_t>(w)], common);
            const long long cnt = static_cast<long long>(common.size());
            if (cnt > best) {
                best = cnt;
                *pivot = static_cast<int>(w);
            }
        }
        return true;
    }
    bool next_branch(const McSets* v, int pivot, McCursor* cur, int* out) override {
        // The list is scratch of this level and nothing else is written: the set is borrowed.
        PrismMcSets* t = const_cast<PrismMcSets*>(s(v));
        if (cur->a < 0) {
            t->branch.clear();
            const PRISM& np = *idx->sets[static_cast<size_t>(pivot)];
            for_each(t->p, [&](std::uint64_t w) {
                if (!np.containsRec(w)) t->branch.push_back(static_cast<int>(w));
            });
            cur->a = 0;
        }
        if (cur->a >= static_cast<long long>(t->branch.size())) return false;
        *out = t->branch[static_cast<size_t>(cur->a)];
        ++cur->a;
        return true;
    }
    McSets* restrict(int v, const McSets* old, int depth) override {
        const PrismMcSets* t = s(old);
        const PRISM& nv = *idx->sets[static_cast<size_t>(v)];
        if (pool.size() <= static_cast<size_t>(depth)) pool.resize(static_cast<size_t>(depth) + 1);
        if (!pool[static_cast<size_t>(depth)]) pool[static_cast<size_t>(depth)].reset(new PrismMcSets());
        PrismMcSets* r = pool[static_cast<size_t>(depth)].get();
        std::vector<std::uint64_t> lp, lx;
        PRISM::intersect(t->p, nv, lp);
        PRISM::intersect(t->x, nv, lx);
        if (!t->moved.empty()) {
            // Both lists are ascending: one walk takes the moved vertices out of the new P.
            std::vector<std::uint64_t> kept;
            kept.reserve(lp.size());
            size_t i = 0;
            for (std::uint64_t w : lp) {
                while (i < t->moved.size() && t->moved[i] < w) ++i;
                if (i < t->moved.size() && t->moved[i] == w) continue;
                kept.push_back(w);
            }
            lp.swap(kept);
            // A moved vertex that is adjacent to v belongs to the new X.
            size_t added = 0;
            for (std::uint64_t w : t->moved)
                if (nv.containsRec(w)) {
                    lx.push_back(w);
                    ++added;
                }
            if (added) std::sort(lx.begin(), lx.end());
        }
        r->moved.clear();
        build(r->p, lp);
        build(r->x, lx);
        return r;
    }
    void move_to_x(int v, McSets* old) override {
        s(old)->moved.push_back(static_cast<std::uint64_t>(v));  // the branches run in ascending order
    }
};

}  // namespace

std::unique_ptr<McOperator> prism_mc_operator(const PrismIndex* p, int n) {
    return std::unique_ptr<McOperator>(new PrismMcOperator(p, n));
}

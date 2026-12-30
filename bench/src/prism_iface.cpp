#include "prism_iface.hpp"
#include "prism/PRISM.h"
#include "prism/infra/AVXMode.h"
#include "prism/infra/Setting.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>

using Clock = std::chrono::steady_clock;
using sets::PRISM;

struct PrismIndex {
    std::vector<std::unique_ptr<PRISM>> sets;
};

struct PrismQuery {
    std::vector<const PRISM*> ptrs;
};

struct PrismSlots {
    std::vector<PRISM> trees;
    std::vector<std::vector<std::uint64_t>> lists;
};

// The guard restores the previously active mode when it is destroyed.
static sets::SettingBase::SetCurrent* g_mode_guard = nullptr;

bool prism_set_mode(const char* mode) {
    try {
        delete g_mode_guard;
        g_mode_guard = new sets::SettingBase::SetCurrent("avxmode", mode);
        return true;
    } catch (...) {
        g_mode_guard = nullptr;
        return false;
    }
}

int prism_mode_code() { return static_cast<int>(sets::AVXMode::getDefaultAVXMode()); }

PrismIndex* prism_create() { return new PrismIndex(); }
void prism_destroy(PrismIndex* p) { delete p; }

double prism_build(PrismIndex* p, int n, const int* const* adj, const int* deg) {
    auto t0 = Clock::now();
    p->sets.reserve(n);
    for (int u = 0; u < n; ++u) {
        if (deg[u] > 0)
            p->sets.emplace_back(std::make_unique<PRISM>(
                static_cast<size_t>(deg[u]), reinterpret_cast<const std::uint32_t*>(adj[u])));
        else
            p->sets.emplace_back(std::make_unique<PRISM>());
    }
    return std::chrono::duration<double>(Clock::now() - t0).count();
}

bool prism_available() { return true; }

long long prism_memory_bytes(const PrismIndex* p) {
    long long bytes = 0;
    for (const auto& s : p->sets)
        // getMemoryUsage() dereferences the root, so empty sets have to be skipped.
        if (s->root) bytes += static_cast<long long>(s->getMemoryUsage());
    return bytes;
}

PrismQuery* prism_make_query(PrismIndex* p, const int* q, int d) {
    PrismQuery* pq = new PrismQuery();
    pq->ptrs.reserve(d);
    for (int i = 0; i < d; ++i) pq->ptrs.push_back(p->sets[q[i]].get());
    return pq;
}
void prism_free_query(PrismQuery* q) { delete q; }

PrismSlots* prism_make_slots(int num) {
    PrismSlots* s = new PrismSlots();
    s->trees.resize(num);
    s->lists.resize(num);
    return s;
}
void prism_free_slots(PrismSlots* s) { delete s; }

void prism_slots_clear(PrismSlots* s) {
    for (auto& t : s->trees) t = PRISM();
    for (auto& l : s->lists) l = std::vector<std::uint64_t>();
}

const std::uint64_t* prism_list_data(const PrismSlots* s, int i) { return s->lists[i].data(); }
long long prism_list_size(const PrismSlots* s, int i) { return static_cast<long long>(s->lists[i].size()); }

static void tree_to_list(const PRISM& tree, std::vector<std::uint64_t>& out) {
    if (tree.root)
        out = tree.getValues();
    else
        out.clear();
}

long long prism_kway_tree(PrismIndex*, const PrismQuery* q) {
    PRISM r = PRISM::intersect(q->ptrs);
    return r.root != nullptr ? 1 : 0;
}  // r is destroyed here, i.e. inside the caller's timed region

long long prism_kway_list(PrismIndex*, const PrismQuery* q, PrismSlots* s, int i) {
    s->trees[i] = PRISM::intersect(q->ptrs);
    tree_to_list(s->trees[i], s->lists[i]);
    return static_cast<long long>(s->lists[i].size());
}

long long prism_kway_pairlist(PrismIndex*, const PrismQuery* q, PrismSlots* s, int i) {
    if (q->ptrs.size() != 2) return prism_kway_list(nullptr, q, s, i);
    s->lists[i].clear();  // PRISM appends to the list
    PRISM::intersect(*q->ptrs[0], *q->ptrs[1], s->lists[i]);
    return static_cast<long long>(s->lists[i].size());
}

long long prism_cascade_list(PrismIndex*, const PrismQuery* q, PrismSlots* s, int i) {
    PRISM r = PRISM::intersect(*q->ptrs[0], *q->ptrs[1]);
    for (size_t k = 2; k < q->ptrs.size(); ++k) r = PRISM::intersect(r, *q->ptrs[k]);
    s->trees[i] = std::move(r);
    tree_to_list(s->trees[i], s->lists[i]);
    return static_cast<long long>(s->lists[i].size());
}

struct PrismDm {
    std::vector<std::vector<int>> res;
};

PrismDm* prism_dm_new(int n) {
    PrismDm* d = new PrismDm();
    d->res.resize(n);
    return d;
}
void prism_dm_free(PrismDm* d) { delete d; }
int prism_dm_size(const PrismDm* d, int u) { return static_cast<int>(d->res[u].size()); }
const int* prism_dm_data(const PrismDm* d, int u) { return d->res[u].data(); }

// Appends the elements of a finished intersection to the result list of one vertex.
static void append_values(const PRISM& tree, std::vector<int>& out) {
    if (!tree.root) return;
    const std::vector<std::uint64_t> values = tree.getValues();
    out.resize(values.size());
    for (size_t i = 0; i < values.size(); ++i) out[i] = static_cast<int>(values[i]);
}

// The whole set of one vertex, read from PRISM's index in one of the two ways: what a
// method that keeps no adjacency array has to do to get a neighbour list.
static void read_set(const PRISM& set, int lists_from, std::vector<int>& out) {
    if (lists_from == kListsByValues) {
        append_values(set, out);
        return;
    }
    out.clear();
    for (PRISM::Iterator it = set.begin(); it != set.end(); ++it) out.push_back(static_cast<int>(*it));
}

// For vertex u: `neighbours_u` is the list of its neighbours, and false if the result is
// already written (the degree is 1: the whole neighbour set of the one neighbour, read
// the same way, into a vector with room for its size, as HERO does).
static bool neighbours_of(const PrismIndex* p, const int* const* adj, const int* deg, int lists_from, int u,
                          std::vector<int>& own, const int*& neighbours_u, std::vector<int>& res) {
    if (lists_from == kListsFromArray) {
        if (deg[u] == 1) {
            const int v = adj[u][0];
            res.assign(adj[v], adj[v] + deg[v]);
            return false;
        }
        neighbours_u = adj[u];
        return true;
    }
    read_set(*p->sets[static_cast<size_t>(u)], lists_from, own);
    if (deg[u] == 1) {
        const int v = own[0];
        res.reserve(static_cast<size_t>(deg[v]));
        read_set(*p->sets[static_cast<size_t>(v)], lists_from, res);
        return false;
    }
    neighbours_u = own.data();
    return true;
}

double prism_dm_kway(PrismIndex* p, int n, const int* const* adj, const int* deg, int chunk, PrismDm* d,
                     int lists_from) {
    const auto t0 = Clock::now();
    std::vector<const PRISM*> ptrs;
    std::vector<int> own;  // with lists_from != kListsFromArray: the neighbours of u
    for (int u = 0; u < n; ++u) {
        if (deg[u] == 0) continue;
        const int* neighbours_u = nullptr;
        if (!neighbours_of(p, adj, deg, lists_from, u, own, neighbours_u, d->res[static_cast<size_t>(u)]))
            continue;
        PRISM run;  // the running result; still empty before the first block
        for (int i = 0; i < deg[u];) {
            ptrs.clear();
            if (run.root) ptrs.push_back(&run);
            const int end = std::min(deg[u], i + static_cast<int>(chunk - ptrs.size()));
            for (; i < end; ++i) ptrs.push_back(p->sets[static_cast<size_t>(neighbours_u[i])].get());
            PRISM next = PRISM::intersect(ptrs);
            run = std::move(next);
            if (!run.root) break;  // empty now, so it stays empty whatever comes next
        }
        append_values(run, d->res[static_cast<size_t>(u)]);
    }
    return std::chrono::duration<double>(Clock::now() - t0).count();
}

double prism_dm_cascade(PrismIndex* p, int n, const int* const* adj, const int* deg, PrismDm* d,
                        int lists_from) {
    const auto t0 = Clock::now();
    std::vector<int> own;
    for (int u = 0; u < n; ++u) {
        if (deg[u] == 0) continue;
        const int* neighbours_u = nullptr;
        if (!neighbours_of(p, adj, deg, lists_from, u, own, neighbours_u, d->res[static_cast<size_t>(u)]))
            continue;
        PRISM run = PRISM::intersect(*p->sets[static_cast<size_t>(neighbours_u[0])],
                                     *p->sets[static_cast<size_t>(neighbours_u[1])]);
        for (int i = 2; i < deg[u] && run.root; ++i) {
            PRISM next = PRISM::intersect(run, *p->sets[static_cast<size_t>(neighbours_u[i])]);
            run = std::move(next);
        }
        append_values(run, d->res[static_cast<size_t>(u)]);
    }
    return std::chrono::duration<double>(Clock::now() - t0).count();
}

namespace {

// The elements of a set, straight into the list the search reads. The vector of a search
// call has room for the smallest of its sets, which bounds the size of an intersection, so
// nothing is allocated here.
void append_elements(const PRISM& tree, std::vector<int>& out) {
    for (PRISM::Iterator it = tree.begin(); it != tree.end(); ++it)
        out.push_back(static_cast<int>(*it));
}

struct PrismSmOperator : SmOperator {
    const PrismIndex* p;
    const int* deg;
    bool cascade;
    bool lists_for_two;   // two sets through PRISM's two-way intersection that writes a list
    bool fresh_lists;     // ... into a new vector per call, with room for the smaller set
    bool read_values;     // a result tree read through getValues() instead of the Iterator
    std::vector<const PRISM*> ptrs;    // the sets of the current call, reused between calls
    std::vector<std::uint64_t> values;  // with lists_for_two and not fresh_lists, reused as well

    PrismSmOperator(const PrismIndex* index, const int* degrees, bool pair_by_pair, bool two_as_lists,
                    bool new_vector, bool through_values)
        : p(index), deg(degrees), cascade(pair_by_pair), lists_for_two(two_as_lists), fresh_lists(new_vector),
          read_values(through_values) {}

    static void copy_out(const std::vector<std::uint64_t>& v, std::vector<int>& out) {
        out.resize(v.size());
        for (size_t i = 0; i < v.size(); ++i) out[i] = static_cast<int>(v[i]);
    }

    void neighbours(int u, std::vector<int>& out) override { append_elements(*p->sets[static_cast<size_t>(u)], out); }

    void intersect(const std::vector<int>& sets, std::vector<int>& out) override {
        ptrs.clear();
        for (int v : sets) ptrs.push_back(p->sets[static_cast<size_t>(v)].get());
        if (lists_for_two && ptrs.size() == 2) {  // PRISM appends to the list, which starts empty
            if (fresh_lists) {
                std::vector<std::uint64_t> fresh;
                fresh.reserve(static_cast<size_t>(std::min(deg[sets[0]], deg[sets[1]])));
                PRISM::intersect(*ptrs[0], *ptrs[1], fresh);
                copy_out(fresh, out);
                return;
            }
            values.clear();
            PRISM::intersect(*ptrs[0], *ptrs[1], values);
            copy_out(values, out);
            return;
        }
        PRISM run;
        if (!cascade) {
            run = PRISM::intersect(ptrs);
        } else {
            run = PRISM::intersect(*ptrs[0], *ptrs[1]);
            for (size_t k = 2; k < ptrs.size(); ++k) run = PRISM::intersect(run, *ptrs[k]);
        }
        if (read_values)
            copy_out(run.getValues(), out);
        else
            append_elements(run, out);  // the result tree is freed here, inside the search
    }
};

}  // namespace

std::unique_ptr<SmOperator> prism_sm_operator(const PrismIndex* p, const int* deg, bool cascade,
                                              bool lists_for_two, bool fresh_lists, bool read_values) {
    return std::make_unique<PrismSmOperator>(
        PrismSmOperator(p, deg, cascade, lists_for_two, fresh_lists, read_values));
}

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
    // The vertices moved from P to X at this level are left in the set p of PRISM: they are
    // not handed out by list_p(), and list_x() has them.
    void list_p(const McSets* v, std::vector<int>& out) override {
        const PrismMcSets* t = s(v);
        size_t i = 0;
        for_each(t->p, [&](std::uint64_t w) {
            while (i < t->moved.size() && t->moved[i] < w) ++i;
            if (i < t->moved.size() && t->moved[i] == w) return;
            out.push_back(static_cast<int>(w));
        });
    }
    void list_x(const McSets* v, std::vector<int>& out) override {
        const PrismMcSets* t = s(v);
        const size_t start = out.size();
        for_each(t->x, [&](std::uint64_t w) { out.push_back(static_cast<int>(w)); });
        const size_t split = out.size();
        for (const std::uint64_t w : t->moved) out.push_back(static_cast<int>(w));
        std::inplace_merge(out.begin() + static_cast<std::ptrdiff_t>(start),
                           out.begin() + static_cast<std::ptrdiff_t>(split), out.end());
    }
    long long count_p(const McSets* v, int u) override {
        const PrismMcSets* t = s(v);
        const PRISM& nu = *idx->sets[static_cast<size_t>(u)];
        common.clear();  // PRISM appends to the list
        PRISM::intersect(t->p, nu, common);
        long long cnt = static_cast<long long>(common.size());
        for (const std::uint64_t w : t->moved) cnt -= nu.containsRec(w) ? 1 : 0;
        return cnt;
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

#include "bitmap_iface.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>

// CRoaring's C++ class in front of its C API, as GraphSetIntersection's headers include it.
extern "C" {
#include "roaring/roaring.h"
}
#include "roaring/roaring.hh"
#include "intersection_algos.hpp"
#include "set_operation.hpp"

using Clock = std::chrono::steady_clock;
// CRoaring 0.2.37 declares its class Roaring in the global namespace.

namespace {
constexpr int kSlack = 16;  // ints behind the end of every buffer: the kernels of QFilter
                            // write their result 16 bytes at a time

int pair_popcount(const std::vector<int>& states, int n) {
    int cnt = 0;
    for (int i = 0; i < n; ++i) cnt += __builtin_popcount(static_cast<unsigned>(states[static_cast<size_t>(i)]));
    return cnt;
}

// The sets of one depth, handed out again by restrict(): the search is depth-first.
template <class Sets>
Sets* pooled(std::vector<std::unique_ptr<Sets>>& pool, int depth) {
    if (pool.size() <= static_cast<size_t>(depth)) pool.resize(static_cast<size_t>(depth) + 1);
    if (!pool[static_cast<size_t>(depth)]) pool[static_cast<size_t>(depth)].reset(new Sets());
    return pool[static_cast<size_t>(depth)].get();
}
}  // namespace

struct RoaringIndex {
    int n = 0;
    std::vector<Roaring> sets;
};

RoaringIndex* roaring_create() { return new RoaringIndex(); }
void roaring_destroy(RoaringIndex* r) { delete r; }

double roaring_build(RoaringIndex* r, int n, const int* const* adj, const int* deg) {
    const auto t0 = Clock::now();
    r->n = n;
    r->sets.clear();
    r->sets.reserve(static_cast<size_t>(n));
    // One add per neighbour and nothing else: how the programs of the authors' baseline build
    // their bitmaps (RoaringTriangleCount, RoaringMaximalClique, RoaringSubgraphMatch,
    // RoaringDominanceGraph in GraphSetIntersection). Neither addMany nor runOptimize, so
    // that these rows meet the paper's baselines on the same index.
    for (int u = 0; u < n; ++u) {
        Roaring x;
        for (int i = 0; i < deg[u]; ++i) x.add(static_cast<std::uint32_t>(adj[u][i]));
        r->sets.push_back(std::move(x));
    }
    return std::chrono::duration<double>(Clock::now() - t0).count();
}

long long roaring_memory_bytes(const RoaringIndex* r) {
    long long bytes = 0;
    for (const auto& s : r->sets) bytes += static_cast<long long>(s.getSizeInBytes());
    return bytes;
}

long long roaring_pipeline(RoaringIndex* r, const int* q, int d, std::vector<int>& out) {
    if (d == 1) {
        out.clear();
        for (auto v : r->sets[static_cast<size_t>(q[0])]) out.push_back(static_cast<int>(v));
        return static_cast<long long>(out.size());
    }
    // Every step but the first makes a new bitmap, x = x & y, as the authors' classes write it.
    Roaring run = r->sets[static_cast<size_t>(q[0])] & r->sets[static_cast<size_t>(q[1])];
    for (int k = 2; k < d; ++k) run = run & r->sets[static_cast<size_t>(q[k])];
    out.clear();
    out.reserve(static_cast<size_t>(run.cardinality()));
    for (auto v : run) out.push_back(static_cast<int>(v));
    return static_cast<long long>(out.size());
}

long long roaring_tc(RoaringIndex* r) {
    unsigned long long res = 0;
    for (int u = 0; u < r->n; ++u) {
        const Roaring& nu = r->sets[static_cast<size_t>(u)];
        for (auto v : nu) res += nu.and_cardinality(r->sets[static_cast<size_t>(v)]);
    }
    return static_cast<long long>(res);
}

namespace {

// P and X as Roaring bitmaps; `branch` is the list P \ N(pivot) of the level's branch loop.
struct RoaringSets : McSets {
    Roaring p, x;
    std::vector<int> branch;
};

struct RoaringMcOperator : McOperator {
    const RoaringIndex* r;
    std::vector<std::unique_ptr<RoaringSets>> pool;
    explicit RoaringMcOperator(const RoaringIndex* index) : r(index) {}

    static RoaringSets* s(McSets* v) { return static_cast<RoaringSets*>(v); }
    static const RoaringSets* s(const McSets* v) { return static_cast<const RoaringSets*>(v); }

    McSets* root(int u, const std::vector<char>& visited) override {
        RoaringSets* t = new RoaringSets();
        for (auto v : r->sets[static_cast<size_t>(u)]) {
            if (visited[static_cast<size_t>(v)])
                t->x.add(v);
            else
                t->p.add(v);
        }
        return t;
    }
    void destroy(McSets* v) override { delete s(v); }
    long long size_p(const McSets* v) override { return static_cast<long long>(s(v)->p.cardinality()); }
    bool empty_s(const McSets* v) override { return s(v)->p.isEmpty() && s(v)->x.isEmpty(); }
    bool choose_pivot(const McSets* v, int* pivot) override {
        const Roaring& p = s(v)->p;
        if (p.isEmpty()) return false;
        *pivot = static_cast<int>(p.minimum());
        long long best = 0;
        for (auto w : p) {  // ascending
            const long long cnt = static_cast<long long>(p.and_cardinality(r->sets[static_cast<size_t>(w)]));
            if (cnt > best) {
                best = cnt;
                *pivot = static_cast<int>(w);
            }
        }
        return true;
    }
    bool next_branch(const McSets* v, int pivot, McCursor* cur, int* out) override {
        // The list is scratch of this level and nothing else is written: the set is borrowed.
        RoaringSets* t = const_cast<RoaringSets*>(s(v));
        if (cur->a < 0) {
            t->branch.clear();
            const Roaring& np = r->sets[static_cast<size_t>(pivot)];
            for (auto w : t->p)
                if (!np.contains(w)) t->branch.push_back(static_cast<int>(w));
            cur->a = 0;
        }
        if (cur->a >= static_cast<long long>(t->branch.size())) return false;
        *out = t->branch[static_cast<size_t>(cur->a)];
        ++cur->a;
        return true;
    }
    void list_p(const McSets* v, std::vector<int>& out) override {
        for (auto w : s(v)->p) out.push_back(static_cast<int>(w));
    }
    void list_x(const McSets* v, std::vector<int>& out) override {
        for (auto w : s(v)->x) out.push_back(static_cast<int>(w));
    }
    long long count_p(const McSets* v, int u) override {
        return static_cast<long long>(s(v)->p.and_cardinality(r->sets[static_cast<size_t>(u)]));
    }
    McSets* restrict(int v, const McSets* old, int depth) override {
        RoaringSets* t = pooled(pool, depth);
        t->p = s(old)->p & r->sets[static_cast<size_t>(v)];
        t->x = s(old)->x & r->sets[static_cast<size_t>(v)];
        return t;
    }
    void move_to_x(int v, McSets* old) override {
        s(old)->p.remove(static_cast<std::uint32_t>(v));
        s(old)->x.add(static_cast<std::uint32_t>(v));
    }
};

}  // namespace

std::unique_ptr<McOperator> roaring_mc_operator(RoaringIndex* r) {
    return std::unique_ptr<McOperator>(new RoaringMcOperator(r));
}

struct QFilterIndex {
    int n = 0;
    long long max_degree = 0;
    std::vector<int> lists;          // the adjacency lists one behind the other
    std::vector<long long> off;      // off[u] .. off[u + 1]: the list of u
    std::vector<int> bases, states;  // the same lists as (base, state) pairs, packed alike
    std::vector<long long> boff;
    // The two intermediates a pipeline alternates between, in both forms. Their pages exist
    // before anything is timed, so no intermediate is allocated inside a measurement.
    std::vector<int> buf[2], bbuf[2], sbuf[2];

    int* list(int u) { return lists.data() + off[static_cast<size_t>(u)]; }
    int len(int u) const {
        return static_cast<int>(off[static_cast<size_t>(u) + 1] - off[static_cast<size_t>(u)]);
    }
    int* base(int u) { return bases.data() + boff[static_cast<size_t>(u)]; }
    int* state(int u) { return states.data() + boff[static_cast<size_t>(u)]; }
    int blen(int u) const {
        return static_cast<int>(boff[static_cast<size_t>(u) + 1] - boff[static_cast<size_t>(u)]);
    }
};

QFilterIndex* qfilter_create() { return new QFilterIndex(); }
void qfilter_destroy(QFilterIndex* x) { delete x; }

// adj[u] is sorted, as CSR keeps it. The bit-packed form is the one of
// offline_uint_trans_bsr: a run of ids with one base value (id >> 5) becomes one pair whose
// state has the bit (id & 31) of every id of the run.
double qfilter_build(QFilterIndex* x, int n, const int* const* adj, const int* deg) {
    const auto t0 = Clock::now();
    x->n = n;
    x->max_degree = 0;
    x->off.assign(static_cast<size_t>(n) + 1, 0);
    x->boff.assign(static_cast<size_t>(n) + 1, 0);
    for (int u = 0; u < n; ++u) {
        x->off[static_cast<size_t>(u) + 1] = x->off[static_cast<size_t>(u)] + deg[u];
        x->max_degree = std::max(x->max_degree, static_cast<long long>(deg[u]));
        long long pairs = 0;
        for (int i = 0; i < deg[u]; ++i)
            if (i == 0 || (adj[u][i] >> 5) != (adj[u][i - 1] >> 5)) ++pairs;
        x->boff[static_cast<size_t>(u) + 1] = x->boff[static_cast<size_t>(u)] + pairs;
    }
    const long long entries = x->off[static_cast<size_t>(n)];
    const long long pairs = x->boff[static_cast<size_t>(n)];
    x->lists.assign(static_cast<size_t>(entries) + kSlack, 0);
    x->bases.assign(static_cast<size_t>(pairs) + kSlack, 0);
    x->states.assign(static_cast<size_t>(pairs) + kSlack, 0);
    for (int u = 0; u < n; ++u) {
        if (deg[u] > 0) std::memcpy(x->list(u), adj[u], static_cast<size_t>(deg[u]) * sizeof(int));
        long long at = x->boff[static_cast<size_t>(u)];
        for (int i = 0; i < deg[u]; ++i) {
            const int id = adj[u][i];
            if (i == 0 || (id >> 5) != (adj[u][i - 1] >> 5)) {
                x->bases[static_cast<size_t>(at)] = id >> 5;
                x->states[static_cast<size_t>(at)] = 1 << (id & 31);
                ++at;
            } else {
                x->states[static_cast<size_t>(at - 1)] |= 1 << (id & 31);
            }
        }
    }
    for (int k = 0; k < 2; ++k) {
        x->buf[k].assign(static_cast<size_t>(x->max_degree) + kSlack, 0);
        x->bbuf[k].assign(static_cast<size_t>(x->max_degree) + kSlack, 0);
        x->sbuf[k].assign(static_cast<size_t>(x->max_degree) + kSlack, 0);
    }
    return std::chrono::duration<double>(Clock::now() - t0).count();
}

long long qfilter_memory_bytes(const QFilterIndex* x, bool bsr) {
    if (bsr)
        return (x->boff[static_cast<size_t>(x->n)] + kSlack) * 2LL * static_cast<long long>(sizeof(int));
    return (x->off[static_cast<size_t>(x->n)] + kSlack) * static_cast<long long>(sizeof(int));
}

long long qfilter_pipeline(QFilterIndex* x, const int* q, int d, std::vector<int>& out) {
    int* cur = x->list(q[0]);
    int cur_len = x->len(q[0]);
    for (int k = 1; k < d; ++k) {
        // The output of step k is never the buffer that is its input.
        int* next = x->buf[(k - 1) & 1].data();
        cur_len = intersect_qfilter_uint_b4(cur, cur_len, x->list(q[k]), x->len(q[k]), next);
        cur = next;
    }
    out.assign(cur, cur + cur_len);
    return cur_len;
}

long long qfilter_bsr_pipeline(QFilterIndex* x, const int* q, int d, std::vector<int>& out) {
    int* cur_b = x->base(q[0]);
    int* cur_s = x->state(q[0]);
    int cur_len = x->blen(q[0]);
    for (int k = 1; k < d; ++k) {
        int* next_b = x->bbuf[(k - 1) & 1].data();
        int* next_s = x->sbuf[(k - 1) & 1].data();
        cur_len = intersect_qfilter_bsr_b4(cur_b, cur_s, cur_len, x->base(q[k]), x->state(q[k]),
                                           x->blen(q[k]), next_b, next_s);
        cur_b = next_b;
        cur_s = next_s;
    }
    out.clear();
    for (int i = 0; i < cur_len; ++i) {
        const int high = cur_b[i] << 5;
        int s = cur_s[i];
        while (s) {
            out.push_back(high | __builtin_ctz(static_cast<unsigned>(s)));
            s &= s - 1;
        }
    }
    return static_cast<long long>(out.size());
}

long long qfilter_tc(QFilterIndex* x) {
    long long res = 0;
    for (int u = 0; u < x->n; ++u) {
        int* a = x->list(u);
        const int na = x->len(u);
        for (int k = 0; k < na; ++k) {
            const int v = a[k];
            res += intersect_filter_simd4x_count(a, na, x->list(v), x->len(v));
        }
    }
    return res;
}

long long qfilter_bsr_tc(QFilterIndex* x) {
    long long res = 0;
    for (int u = 0; u < x->n; ++u) {
        const int nb = x->blen(u);
        for (int k = 0; k < nb; ++k) {
            const int high = x->base(u)[k] << 5;
            int st = x->state(u)[k];
            while (st) {
                const int v = high | __builtin_ctz(static_cast<unsigned>(st));
                st &= st - 1;
                res += bp_intersect_filter_simd4x_count(x->base(u), x->state(u), nb, x->base(v),
                                                        x->state(v), x->blen(v));
            }
        }
    }
    return res;
}

namespace {

// The kernels of QFilter take their inputs as int* although they only read them.
int* writable(const int* p) { return const_cast<int*>(p); }

int intersect_pairs(const int* ab, const int* as, int na, const int* bb, const int* bs, int nb,
                    std::vector<int>& ob, std::vector<int>& os, int room) {
    ob.resize(static_cast<size_t>(room) + kSlack);
    os.resize(static_cast<size_t>(room) + kSlack);
    return bp_intersect_filter_simd4x(writable(ab), writable(as), na, writable(bb), writable(bs), nb,
                                      ob.data(), os.data());
}

// P and X as (base, state) pairs, as the authors' BPMaximalClique keeps them. The vectors are
// kSlack ints longer than the set, and X has room for every vertex that can still move into
// it at this level.
struct QfSets : McSets {
    std::vector<int> pb, ps, xb, xs;
    int np = 0, nx = 0;
    long long p_cnt = 0;
};

struct QfMcOperator : McOperator {
    QFilterIndex* x;
    std::vector<std::unique_ptr<QfSets>> pool;
    explicit QfMcOperator(QFilterIndex* index) : x(index) {}

    static QfSets* s(McSets* v) { return static_cast<QfSets*>(v); }
    static const QfSets* s(const McSets* v) { return static_cast<const QfSets*>(v); }

    McSets* root(int u, const std::vector<char>& visited) override {
        QfSets* t = new QfSets();
        const int len = x->blen(u);
        t->pb.resize(static_cast<size_t>(len) + kSlack);
        t->ps.resize(static_cast<size_t>(len) + kSlack);
        t->xb.resize(2 * static_cast<size_t>(len) + kSlack);  // X can take every vertex of P
        t->xs.resize(2 * static_cast<size_t>(len) + kSlack);
        for (int i = 0; i < len; ++i) {
            const int base = x->base(u)[i];
            const int st = x->state(u)[i];
            int vmask = 0;
            const int high = base << 5;
            for (int k = 0; k < 32 && high + k < x->n; ++k)
                if (visited[static_cast<size_t>(high + k)]) vmask |= 1 << k;
            const int pv = st & ~vmask, xv = st & vmask;
            if (pv) {
                t->pb[static_cast<size_t>(t->np)] = base;
                t->ps[static_cast<size_t>(t->np)] = pv;
                ++t->np;
                t->p_cnt += __builtin_popcount(static_cast<unsigned>(pv));
            }
            if (xv) {
                t->xb[static_cast<size_t>(t->nx)] = base;
                t->xs[static_cast<size_t>(t->nx)] = xv;
                ++t->nx;
            }
        }
        return t;
    }
    void destroy(McSets* v) override { delete s(v); }
    long long size_p(const McSets* v) override { return s(v)->p_cnt; }
    bool empty_s(const McSets* v) override { return s(v)->np == 0 && s(v)->nx == 0; }
    bool choose_pivot(const McSets* v, int* pivot) override {
        const QfSets* t = s(v);
        if (t->np == 0) return false;
        *pivot = (t->pb[0] << 5) | __builtin_ctz(static_cast<unsigned>(t->ps[0]));
        long long best = 0;
        for (int i = 0; i < t->np; ++i) {
            const int high = t->pb[static_cast<size_t>(i)] << 5;
            int st = t->ps[static_cast<size_t>(i)];
            while (st) {  // ascending
                const int c = high | __builtin_ctz(static_cast<unsigned>(st));
                st &= st - 1;
                const long long cnt = bp_intersect_filter_simd4x_count(x->base(c), x->state(c), x->blen(c),
                                                                       writable(t->pb.data()),
                                                                       writable(t->ps.data()), t->np);
                if (cnt > best) {
                    best = cnt;
                    *pivot = c;
                }
            }
        }
        return true;
    }
    bool next_branch(const McSets* v, int pivot, McCursor* cur, int* out) override {
        // P \ N(pivot), ascending: the pairs of P against those of N(pivot), base by base;
        // the bits of a pair are taken from a copy, as the pair itself loses the bits that
        // were handed out. Cursor: a = pair of P, b = the bits still to hand out, c = pair of
        // N(pivot).
        const QfSets* t = s(v);
        const int nb = x->blen(pivot);
        const int* npb = x->base(pivot);
        const int* nps = x->state(pivot);
        if (cur->a < 0) {
            cur->a = 0;
            cur->b = 0;
            cur->c = 0;
        }
        while (cur->a < t->np) {
            const int i = static_cast<int>(cur->a);
            const int base = t->pb[static_cast<size_t>(i)];
            if (cur->b == 0) {
                int left = t->ps[static_cast<size_t>(i)];
                int j = static_cast<int>(cur->c);
                while (j < nb && npb[j] < base) ++j;
                if (j < nb && npb[j] == base) left &= ~nps[j];
                cur->c = j;
                cur->b = static_cast<long long>(static_cast<unsigned>(left));
            }
            int left = static_cast<int>(static_cast<unsigned>(cur->b));
            if (left == 0) {
                ++cur->a;
                cur->b = 0;
                continue;
            }
            *out = (base << 5) | __builtin_ctz(static_cast<unsigned>(left));
            cur->b = static_cast<long long>(static_cast<unsigned>(left & (left - 1)));
            return true;
        }
        return false;
    }
    void list_p(const McSets* v, std::vector<int>& out) override {
        const QfSets* t = s(v);
        for (int i = 0; i < t->np; ++i) {
            const int high = t->pb[static_cast<size_t>(i)] << 5;
            int st = t->ps[static_cast<size_t>(i)];
            while (st) {
                out.push_back(high | __builtin_ctz(static_cast<unsigned>(st)));
                st &= st - 1;
            }
        }
    }
    void list_x(const McSets* v, std::vector<int>& out) override {
        const QfSets* t = s(v);
        for (int i = 0; i < t->nx; ++i) {
            const int high = t->xb[static_cast<size_t>(i)] << 5;
            int st = t->xs[static_cast<size_t>(i)];
            while (st) {
                out.push_back(high | __builtin_ctz(static_cast<unsigned>(st)));
                st &= st - 1;
            }
        }
    }
    long long count_p(const McSets* v, int u) override {
        const QfSets* t = s(v);
        return bp_intersect_filter_simd4x_count(x->base(u), x->state(u), x->blen(u),
                                               writable(t->pb.data()), writable(t->ps.data()), t->np);
    }
    McSets* restrict(int v, const McSets* old, int depth) override {
        const QfSets* t = s(old);
        QfSets* n = pooled(pool, depth);
        n->np = intersect_pairs(x->base(v), x->state(v), x->blen(v), t->pb.data(), t->ps.data(), t->np,
                                n->pb, n->ps, t->np);
        n->p_cnt = pair_popcount(n->ps, n->np);
        n->nx = intersect_pairs(x->base(v), x->state(v), x->blen(v), t->xb.data(), t->xs.data(), t->nx,
                                n->xb, n->xs, t->nx + n->np);
        return n;
    }
    void move_to_x(int v, McSets* old) override {
        QfSets* t = s(old);
        const int base = v >> 5, bit = 1 << (v & 31);
        int i = static_cast<int>(std::lower_bound(t->pb.begin(), t->pb.begin() + t->np, base) -
                                 t->pb.begin());
        t->ps[static_cast<size_t>(i)] &= ~bit;
        --t->p_cnt;
        t->nx = bp_merge_one(t->xb.data(), t->xs.data(), t->nx, base, bit);
    }
};

}  // namespace

std::unique_ptr<McOperator> qfilter_mc_operator(QFilterIndex* x) {
    return std::unique_ptr<McOperator>(new QfMcOperator(x));
}

// ---- dominance relation mining (the paper's task DM) and subgraph matching (task SM) ------
// Both with the pipeline above behind them. As in the DM and SM runs of 12-03, an index takes
// the place of the adjacency array: the neighbour list of a vertex is read from the index.

namespace {

void roaring_ids(const RoaringIndex* r, int u, std::vector<int>& out) {
    out.clear();
    for (auto v : r->sets[static_cast<size_t>(u)]) out.push_back(static_cast<int>(v));
}

void qfilter_ids(QFilterIndex* x, int u, std::vector<int>& out) {
    out.clear();
    const int len = x->blen(u);
    for (int i = 0; i < len; ++i) {
        const int high = x->base(u)[i] << 5;
        int s = x->state(u)[i];
        while (s) {
            out.push_back(high | __builtin_ctz(static_cast<unsigned>(s)));
            s &= s - 1;
        }
    }
}

struct RoaringSmOperator : SmOperator {
    RoaringIndex* r;
    explicit RoaringSmOperator(RoaringIndex* index) : r(index) {}
    void neighbours(int u, std::vector<int>& out) override { roaring_ids(r, u, out); }
    void intersect(const std::vector<int>& sets, std::vector<int>& out) override {
        roaring_pipeline(r, sets.data(), static_cast<int>(sets.size()), out);
    }
};

struct QfSmOperator : SmOperator {
    QFilterIndex* x;
    explicit QfSmOperator(QFilterIndex* index) : x(index) {}
    void neighbours(int u, std::vector<int>& out) override { qfilter_ids(x, u, out); }
    void intersect(const std::vector<int>& sets, std::vector<int>& out) override {
        qfilter_bsr_pipeline(x, sets.data(), static_cast<int>(sets.size()), out);
    }
};

}  // namespace

double roaring_dm(RoaringIndex* r, int n, std::vector<std::vector<int>>& res) {
    const auto t0 = Clock::now();
    res.clear();
    res.resize(static_cast<size_t>(n));
    std::vector<int> q;
    for (int u = 0; u < n; ++u) {
        roaring_ids(r, u, q);
        if (q.empty()) continue;
        roaring_pipeline(r, q.data(), static_cast<int>(q.size()), res[static_cast<size_t>(u)]);
    }
    return std::chrono::duration<double>(Clock::now() - t0).count();
}

double qfilter_dm(QFilterIndex* x, int n, std::vector<std::vector<int>>& res) {
    const auto t0 = Clock::now();
    res.clear();
    res.resize(static_cast<size_t>(n));
    std::vector<int> q;
    for (int u = 0; u < n; ++u) {
        qfilter_ids(x, u, q);
        if (q.empty()) continue;
        qfilter_bsr_pipeline(x, q.data(), static_cast<int>(q.size()), res[static_cast<size_t>(u)]);
    }
    return std::chrono::duration<double>(Clock::now() - t0).count();
}

std::unique_ptr<SmOperator> roaring_sm_operator(RoaringIndex* r) {
    return std::unique_ptr<SmOperator>(new RoaringSmOperator(r));
}

std::unique_ptr<SmOperator> qfilter_sm_operator(QFilterIndex* x) {
    return std::unique_ptr<SmOperator>(new QfSmOperator(x));
}

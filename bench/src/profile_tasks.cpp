// profile_tasks: what the set intersections that the tasks of the paper issue look like on one
// graph. Reviewers asked for the workload rather than synthetic queries (R3-D1, R4-M3): how
// many sets one call intersects, how large the inputs are, how large the result is, how much
// of the first pairwise result a pipeline carries through the later steps and throws away.
//
//   profile_tasks <graphdir> <ordering> <queryroot> <out prefix> [--graph NAME]
//                 [--queries 3,4,5,6] [--sample K] [--tasks dm,sm,tc,mc]
//
// The calls are the ones a pipeline sees, in cascade order, because with the same search every
// operator gets the same calls and the same results:
//   dm   for every vertex u of degree 2 or more: the neighbour sets of the neighbours of u, in
//        the order of N(u); a vertex of degree 1 copies the neighbour set of its one neighbour
//   sm   subgraph matching with the search of sm_engine.hpp (HERO's), the limit as in
//        the paper; the join sets of every query vertex in the order of the join sequence
//   tc   for every directed edge (u, v): N(u) and N(v), the count of common neighbours
//   mc   maximal clique enumeration with the search of mc_engine.hpp over sorted lists: the
//        pivot counts (N(w) against P) and the two intersections of every branch
// --sample K takes every K-th vertex for dm and tc (unbiased; for the large graphs).
//
// Two files are written. <prefix>.calls.tsv has a line per task with the counts and the sums;
// <prefix>.hist.tsv has, per task and metric, the number of calls in every size class (0, 1,
// [2,4), [4,8), ... up to 2^38). The times are single runs, for the share of the operator only.
#include "hero_iface.hpp"
#include "mc_engine.hpp"
#include "sm_engine.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
constexpr int kBuckets = 40;

int bucket_of(long long x) {  // 0: size 0, 1: size 1, i: 2^(i-1) <= size < 2^i
    return x <= 1 ? static_cast<int>(x) : 64 - __builtin_clzll(static_cast<unsigned long long>(x - 1));
}

struct Hist {
    long long c[kBuckets] = {};
    void add(long long x) {
        const int b = bucket_of(x);
        if (b < kBuckets) ++c[b];
    }
};

struct Profile {
    long long calls = 0, sets_sum = 0, d_hist[6] = {};  // d = 2, 3, 4, 5, 6, 7 or more
    long long first_empty = 0, final_empty = 0;
    long long smallest_sum = 0, largest_sum = 0, first_sum = 0, final_sum = 0;
    long long carried_sum = 0;  // over the calls: the sizes of all steps but the last one
    long long one_set_calls = 0, one_set_elements = 0;  // d = 1: a list is only copied
    Hist smallest, largest, first, final, input_total;
    double seconds = 0;  // time inside the calls that were recorded

    // sizes: the d input sizes; inter: the d - 1 results of the steps, the last one being final.
    void record(const long long* sizes, int d, const long long* inter) {
        ++calls;
        sets_sum += d;
        ++d_hist[std::min(d, 7) - 2];
        long long lo = sizes[0], hi = sizes[0], total = 0;
        for (int k = 0; k < d; ++k) {
            lo = std::min(lo, sizes[k]);
            hi = std::max(hi, sizes[k]);
            total += sizes[k];
        }
        smallest.add(lo);
        largest.add(hi);
        input_total.add(total);
        smallest_sum += lo;
        largest_sum += hi;
        first.add(inter[0]);
        first_sum += inter[0];
        first_empty += inter[0] == 0;
        final.add(inter[d - 2]);
        final_sum += inter[d - 2];
        final_empty += inter[d - 2] == 0;
        for (int k = 0; k + 1 < d - 1; ++k) carried_sum += inter[k];
    }
};

// out gets the common elements of two sorted lists; returns how many. out has room for min(na, nb).
long long merge_into(const int* a, long long na, const int* b, long long nb, int* out) {
    long long i = 0, j = 0, k = 0;
    while (i < na && j < nb) {
        if (a[i] == b[j]) {
            out[k++] = a[i++];
            ++j;
        } else if (a[i] < b[j]) {
            ++i;
        } else {
            ++j;
        }
    }
    return k;
}

long long count_common(const int* a, long long na, const int* b, long long nb) {
    long long i = 0, j = 0, k = 0;
    while (i < na && j < nb) {
        if (a[i] == b[j]) {
            ++k;
            ++i;
            ++j;
        } else if (a[i] < b[j]) {
            ++i;
        } else {
            ++j;
        }
    }
    return k;
}

struct Graph {
    HeroIndex* h = nullptr;
    int n = 0;
    std::vector<int> deg;
    std::vector<const int*> nbr;
    long long max_degree = 0;
};

void load(Graph& g, const char* dir, const char* ordering) {
    g.h = hero_load(dir, ordering);
    if (!g.h) {
        std::fprintf(stderr, "cannot load graph from %s\n", dir);
        std::exit(1);
    }
    g.n = hero_vertex_num(g.h);
    g.deg.resize(static_cast<size_t>(g.n));
    g.nbr.resize(static_cast<size_t>(g.n));
    for (int u = 0; u < g.n; ++u) {
        g.deg[static_cast<size_t>(u)] = hero_degree(g.h, u);
        g.nbr[static_cast<size_t>(u)] = hero_neighbors(g.h, u);
        g.max_degree = std::max(g.max_degree, static_cast<long long>(g.deg[static_cast<size_t>(u)]));
    }
}

// The cascade ((S1 ∩ S2) ∩ S3) ∩ ... over sorted lists, the sizes of every step recorded.
struct Cascade {
    std::vector<int> buf[2];
    std::vector<long long> sizes, inter;
    void reserve(long long max_degree) {
        buf[0].resize(static_cast<size_t>(max_degree) + 1);
        buf[1].resize(static_cast<size_t>(max_degree) + 1);
    }
    // lists[k] has lens[k] elements; the final result is in *final_out (not the lists).
    long long run(const int* const* lists, const long long* lens, int d, const int** final_out, Profile& prof) {
        sizes.resize(static_cast<size_t>(d));
        inter.resize(static_cast<size_t>(d));
        for (int k = 0; k < d; ++k) sizes[static_cast<size_t>(k)] = lens[k];
        const int* cur = lists[0];
        long long cur_len = lens[0];
        for (int k = 1; k < d; ++k) {
            int* next = buf[static_cast<size_t>(k - 1) & 1].data();
            cur_len = merge_into(cur, cur_len, lists[k], lens[k], next);
            cur = next;
            inter[static_cast<size_t>(k - 1)] = cur_len;
        }
        *final_out = cur;
        prof.record(sizes.data(), d, inter.data());
        return cur_len;
    }
};

void write_profile(FILE* calls, FILE* hist, const char* graph, const char* task, const Profile& p) {
    std::fprintf(calls, "%s\t%s\t%lld\t%lld\t%lld\t%lld\t%lld\t%lld\t%lld\t%lld\t%lld\t%lld\t%lld\t%lld\t%lld\t"
                        "%lld\t%lld\t%lld\t%lld\t%.3f\n",
                 graph, task, p.calls, p.sets_sum, p.d_hist[0], p.d_hist[1], p.d_hist[2], p.d_hist[3], p.d_hist[4],
                 p.d_hist[5], p.first_empty, p.final_empty, p.smallest_sum, p.largest_sum, p.first_sum, p.final_sum,
                 p.carried_sum, p.one_set_calls, p.one_set_elements, p.seconds);
    const Hist* hs[] = {&p.smallest, &p.largest, &p.input_total, &p.first, &p.final};
    const char* names[] = {"smallest_input", "largest_input", "inputs_total", "first_pair", "final"};
    for (int m = 0; m < 5; ++m)
        for (int b = 0; b < kBuckets; ++b)
            if (hs[m]->c[b]) std::fprintf(hist, "%s\t%s\t%s\t%d\t%lld\n", graph, task, names[m], b, hs[m]->c[b]);
}

// ---- tasks ----------------------------------------------------------------------------------

void profile_dm(const Graph& g, int sample, Profile& prof, Cascade& cas) {
    const auto t0 = Clock::now();
    std::vector<const int*> lists;
    std::vector<long long> lens;
    for (int u = 0; u < g.n; u += sample) {
        const int d = g.deg[static_cast<size_t>(u)];
        if (d == 0) continue;
        if (d == 1) {
            ++prof.one_set_calls;
            prof.one_set_elements += g.deg[static_cast<size_t>(g.nbr[static_cast<size_t>(u)][0])];
            continue;
        }
        lists.resize(static_cast<size_t>(d));
        lens.resize(static_cast<size_t>(d));
        for (int k = 0; k < d; ++k) {
            const int v = g.nbr[static_cast<size_t>(u)][k];
            lists[static_cast<size_t>(k)] = g.nbr[static_cast<size_t>(v)];
            lens[static_cast<size_t>(k)] = g.deg[static_cast<size_t>(v)];
        }
        const int* fin = nullptr;
        cas.run(lists.data(), lens.data(), d, &fin, prof);
    }
    prof.seconds = std::chrono::duration<double>(Clock::now() - t0).count();
}

void profile_tc(const Graph& g, int sample, Profile& prof) {
    const auto t0 = Clock::now();
    for (int u = 0; u < g.n; u += sample) {
        const int du = g.deg[static_cast<size_t>(u)];
        const int* nu = g.nbr[static_cast<size_t>(u)];
        for (int k = 0; k < du; ++k) {
            const int v = nu[k];
            const long long sizes[2] = {du, g.deg[static_cast<size_t>(v)]};
            const long long inter[1] = {count_common(nu, du, g.nbr[static_cast<size_t>(v)], sizes[1])};
            prof.record(sizes, 2, inter);
        }
    }
    prof.seconds = std::chrono::duration<double>(Clock::now() - t0).count();
}

// The search of sm_engine.hpp over sorted lists, every call recorded.
struct ProfSmOperator : SmOperator {
    const Graph& g;
    Profile& prof;
    Cascade& cas;
    std::vector<const int*> lists;
    std::vector<long long> lens;
    ProfSmOperator(const Graph& graph, Profile& p, Cascade& c) : g(graph), prof(p), cas(c) {}
    void neighbours(int u, std::vector<int>& out) override {
        out.assign(g.nbr[static_cast<size_t>(u)], g.nbr[static_cast<size_t>(u)] + g.deg[static_cast<size_t>(u)]);
        ++prof.one_set_calls;
        prof.one_set_elements += g.deg[static_cast<size_t>(u)];
    }
    void intersect(const std::vector<int>& sets, std::vector<int>& out) override {
        const int d = static_cast<int>(sets.size());
        lists.resize(static_cast<size_t>(d));
        lens.resize(static_cast<size_t>(d));
        for (int k = 0; k < d; ++k) {
            lists[static_cast<size_t>(k)] = g.nbr[static_cast<size_t>(sets[static_cast<size_t>(k)])];
            lens[static_cast<size_t>(k)] = g.deg[static_cast<size_t>(sets[static_cast<size_t>(k)])];
        }
        const int* fin = nullptr;
        const long long size = cas.run(lists.data(), lens.data(), d, &fin, prof);
        out.assign(fin, fin + size);
    }
};

// The search of mc_engine.hpp over sorted lists for P and X, as Graph::Tomita keeps them; the
// pivot counts and the two intersections of a branch are recorded in two profiles.
struct ProfMcSets : McSets {
    std::vector<int> p, x;
};

struct ProfMcOperator : McOperator {
    const Graph& g;
    Profile &pivot_prof, &branch_prof;
    std::vector<std::unique_ptr<ProfMcSets>> pool;
    std::vector<int> scratch;
    ProfMcOperator(const Graph& graph, Profile& piv, Profile& bra) : g(graph), pivot_prof(piv), branch_prof(bra) {}

    static ProfMcSets* s(McSets* v) { return static_cast<ProfMcSets*>(v); }
    static const ProfMcSets* s(const McSets* v) { return static_cast<const ProfMcSets*>(v); }

    McSets* root(int u, const std::vector<char>& visited) override {
        ProfMcSets* t = new ProfMcSets();
        const int d = g.deg[static_cast<size_t>(u)];
        const int* nb = g.nbr[static_cast<size_t>(u)];
        for (int k = 0; k < d; ++k) (visited[static_cast<size_t>(nb[k])] ? t->x : t->p).push_back(nb[k]);
        return t;
    }
    void destroy(McSets* v) override { delete s(v); }
    long long size_p(const McSets* v) override { return static_cast<long long>(s(v)->p.size()); }
    bool empty_s(const McSets* v) override { return s(v)->p.empty() && s(v)->x.empty(); }
    bool choose_pivot(const McSets* v, int* pivot) override {
        const ProfMcSets* t = s(v);
        if (t->p.empty()) return false;
        *pivot = t->p[0];
        long long best = 0;
        for (int w : t->p) {  // every candidate is counted against P: one pairwise intersection
            const long long sizes[2] = {g.deg[static_cast<size_t>(w)], static_cast<long long>(t->p.size())};
            const long long inter[1] = {count_common(g.nbr[static_cast<size_t>(w)], sizes[0], t->p.data(), sizes[1])};
            pivot_prof.record(sizes, 2, inter);
            if (inter[0] > best) {
                best = inter[0];
                *pivot = w;
            }
        }
        return true;
    }
    // The three rules of QFilter's implementation, which the profile never asks for (it follows the
    // rule of HERO); so that the operator is complete they are written plainly.
    void list_p(const McSets* v, std::vector<int>& out) override { out.insert(out.end(), s(v)->p.begin(), s(v)->p.end()); }
    void list_x(const McSets* v, std::vector<int>& out) override { out.insert(out.end(), s(v)->x.begin(), s(v)->x.end()); }
    long long count_p(const McSets* v, int u) override {
        return count_common(g.nbr[static_cast<size_t>(u)], g.deg[static_cast<size_t>(u)], s(v)->p.data(),
                            static_cast<long long>(s(v)->p.size()));
    }
    bool next_branch(const McSets* v, int pivot, McCursor* cur, int* out) override {
        const ProfMcSets* t = s(v);
        if (cur->a < 0) {
            cur->a = 0;
            cur->b = 0;
        }
        const long long np = g.deg[static_cast<size_t>(pivot)];
        const int* nbp = g.nbr[static_cast<size_t>(pivot)];
        while (cur->a < static_cast<long long>(t->p.size())) {
            const int w = t->p[static_cast<size_t>(cur->a)];
            while (cur->b < np && nbp[static_cast<size_t>(cur->b)] < w) ++cur->b;
            if (cur->b < np && nbp[static_cast<size_t>(cur->b)] == w) {
                ++cur->a;
                ++cur->b;
                continue;
            }
            // A branch vertex. The search moves it to X right after the branch, which erases it
            // from P, so the next candidate takes its index: a stays where it is.
            *out = w;
            return true;
        }
        return false;
    }
    McSets* restrict(int v, const McSets* old, int depth) override {
        const ProfMcSets* t = s(old);
        if (pool.size() <= static_cast<size_t>(depth)) pool.resize(static_cast<size_t>(depth) + 1);
        if (!pool[static_cast<size_t>(depth)]) pool[static_cast<size_t>(depth)].reset(new ProfMcSets());
        ProfMcSets* n = pool[static_cast<size_t>(depth)].get();
        const int dv = g.deg[static_cast<size_t>(v)];
        const int* nv = g.nbr[static_cast<size_t>(v)];
        if (scratch.size() < t->p.size() + t->x.size() + 1) scratch.resize(t->p.size() + t->x.size() + 1);
        long long sizes[2], inter[1];
        sizes[0] = dv;
        sizes[1] = static_cast<long long>(t->p.size());
        inter[0] = merge_into(nv, dv, t->p.data(), sizes[1], scratch.data());
        n->p.assign(scratch.begin(), scratch.begin() + inter[0]);
        branch_prof.record(sizes, 2, inter);
        sizes[1] = static_cast<long long>(t->x.size());
        inter[0] = merge_into(nv, dv, t->x.data(), sizes[1], scratch.data());
        n->x.assign(scratch.begin(), scratch.begin() + inter[0]);
        branch_prof.record(sizes, 2, inter);
        return n;
    }
    void move_to_x(int v, McSets* old) override {
        ProfMcSets* t = s(old);
        t->p.erase(std::lower_bound(t->p.begin(), t->p.end(), v));
        t->x.insert(std::lower_bound(t->x.begin(), t->x.end(), v), v);
    }
};

}  // namespace

int main(int argc, char** argv) {
    if (argc < 5) {
        std::fprintf(stderr,
                     "usage: profile_tasks <graphdir> <ordering> <queryroot> <out prefix> [--graph NAME]\n"
                     "                 [--queries 3,4,5,6] [--sample K] [--tasks dm,sm,tc,mc]\n");
        return 2;
    }
    const std::string graphdir = argv[1], ordering = argv[2], queryroot = argv[3], prefix = argv[4];
    std::string graph = graphdir.substr(graphdir.find_last_of('/') + 1), tasks = "dm,sm,tc,mc";
    std::vector<int> queries = {3, 4, 5, 6};
    int sample = 1;
    for (int i = 5; i < argc; ++i) {
        const std::string k = argv[i];
        if (i + 1 >= argc) {
            std::fprintf(stderr, "missing value for %s\n", k.c_str());
            return 2;
        }
        if (k == "--graph") graph = argv[++i];
        else if (k == "--queries") {
            queries.clear();
            std::string s = argv[++i];
            size_t at = 0;
            while (at <= s.size()) {
                const size_t comma = s.find(',', at);
                queries.push_back(std::atoi(s.substr(at, comma - at).c_str()));
                at = comma == std::string::npos ? s.size() + 1 : comma + 1;
            }
        } else if (k == "--sample") sample = std::max(1, std::atoi(argv[++i]));
        else if (k == "--tasks") tasks = argv[++i];
        else {
            std::fprintf(stderr, "unknown option %s\n", k.c_str());
            return 2;
        }
    }
    const auto want = [&](const char* t) { return tasks.find(t) != std::string::npos; };

    FILE* calls = std::fopen((prefix + ".calls.tsv").c_str(), "w");
    FILE* hist = std::fopen((prefix + ".hist.tsv").c_str(), "w");
    if (!calls || !hist) {
        std::perror("output files");
        return 1;
    }
    std::fprintf(calls, "graph\ttask\tcalls\tsets_sum\td2\td3\td4\td5\td6\td7plus\tfirst_empty\tfinal_empty\t"
                        "smallest_sum\tlargest_sum\tfirst_sum\tfinal_sum\tcarried_sum\tone_set_calls\t"
                        "one_set_elements\tseconds\n");
    std::fprintf(hist, "graph\ttask\tmetric\tbucket\tcount\n");

    Graph g;
    load(g, graphdir.c_str(), ordering.c_str());
    Cascade cas;
    cas.reserve(g.max_degree);
    std::printf("%s: n = %d, largest degree %lld, sample %d\n", graph.c_str(), g.n, g.max_degree, sample);

    if (want("dm")) {
        Profile p;
        profile_dm(g, sample, p, cas);
        write_profile(calls, hist, graph.c_str(), sample == 1 ? "dm" : "dm_sampled", p);
        std::printf("dm: %lld calls, mean d %.2f, final empty %.3f, first empty %.3f, %.3f s\n", p.calls,
                    p.calls ? static_cast<double>(p.sets_sum) / p.calls : 0.0,
                    p.calls ? static_cast<double>(p.final_empty) / p.calls : 0.0,
                    p.calls ? static_cast<double>(p.first_empty) / p.calls : 0.0, p.seconds);
    }
    if (want("tc")) {
        Profile p;
        profile_tc(g, sample, p);
        write_profile(calls, hist, graph.c_str(), sample == 1 ? "tc" : "tc_sampled", p);
        std::printf("tc: %lld calls, final empty %.3f, mean final %.3f, %.3f s\n", p.calls,
                    p.calls ? static_cast<double>(p.final_empty) / p.calls : 0.0,
                    p.calls ? static_cast<double>(p.final_sum) / p.calls : 0.0, p.seconds);
    }
    if (want("sm")) {
        for (int qid : queries) {
            const std::string dir = queryroot + "/q" + std::to_string(qid) + "_";
            HeroQueryGraph* qg = hero_load_query(dir.c_str());
            if (!qg) {
                std::printf("q%d: not in %s, skipped\n", qid, queryroot.c_str());
                continue;
            }
            const SmPlan plan = hero_sm_plan(qg);
            Profile p;
            ProfSmOperator op(g, p, cas);
            std::vector<char> visited(static_cast<size_t>(g.n));
            const auto t0 = Clock::now();
            const SmStats st = sm_run<false>(plan, g.n, g.deg.data(), op, hero_sm_limit());
            p.seconds = std::chrono::duration<double>(Clock::now() - t0).count();
            write_profile(calls, hist, graph.c_str(), ("sm_q" + std::to_string(qid)).c_str(), p);
            std::printf("sm q%d: %lld matches, %lld calls, mean d %.2f, final empty %.3f, first empty %.3f, "
                        "one-set calls %lld, %.3f s\n",
                        qid, st.matches, p.calls, p.calls ? static_cast<double>(p.sets_sum) / p.calls : 0.0,
                        p.calls ? static_cast<double>(p.final_empty) / p.calls : 0.0,
                        p.calls ? static_cast<double>(p.first_empty) / p.calls : 0.0, p.one_set_calls, p.seconds);
            hero_free_query_graph(qg);
        }
    }
    if (want("mc")) {
        Profile piv, bra;
        ProfMcOperator op(g, piv, bra);
        std::vector<int> order;
        hero_mc_degeneracy_order(g.h, order);
        std::vector<char> visited(static_cast<size_t>(g.n));
        const auto t0 = Clock::now();
        const long long cliques = mc_enumerate(op, g.n, g.deg.data(), order, visited);
        const double sec = std::chrono::duration<double>(Clock::now() - t0).count();
        piv.seconds = bra.seconds = sec;
        write_profile(calls, hist, graph.c_str(), "mc_pivot", piv);
        write_profile(calls, hist, graph.c_str(), "mc_branch", bra);
        std::printf("mc: %lld cliques, pivot counts %lld (mean result %.3f), branch intersections %lld "
                    "(final empty %.3f), %.3f s\n",
                    cliques, piv.calls, piv.calls ? static_cast<double>(piv.final_sum) / piv.calls : 0.0, bra.calls,
                    bra.calls ? static_cast<double>(bra.final_empty) / bra.calls : 0.0, sec);
    }
    std::fclose(calls);
    std::fclose(hist);
    hero_destroy(g.h);
    return 0;
}

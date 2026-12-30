#pragma once
// What compare_tc and compare_mc both need: the graph as HERO's own driver loads it,
// the adjacency as sorted arrays (what PRISM, Roaring and QFilter are built from), and the
// loop that runs the methods, each in a process of its own, and writes the rows.
#include <string>

#include "bench_util.hpp"
#include "bitmap_iface.hpp"
#include "forked_run.hpp"
#include "hero_iface.hpp"
#include "prism_iface.hpp"

struct TaskGraph {
    HeroIndex* h = nullptr;
    int n = 0;
    std::vector<const int*> nbr;  // nbr[u]: the sorted adjacency list of u
    std::vector<int> deg;
    std::vector<std::vector<int>> fixed;  // a sorted copy, only if a list is not sorted
    long long entries = 0;

    ~TaskGraph() { hero_destroy(h); }
};

// Same as compare_ot. Exits if the graph is not there.
inline void load_task_graph(const Args& a, TaskGraph& g) {
    g.h = hero_load(a.graphdir.c_str(), a.ordering.c_str());
    if (!g.h) {
        std::fprintf(stderr, "cannot load graph from %s\n", a.graphdir.c_str());
        std::exit(1);
    }
    g.n = hero_vertex_num(g.h);
    g.nbr.resize(static_cast<size_t>(g.n));
    g.deg.resize(static_cast<size_t>(g.n));
    for (int u = 0; u < g.n; ++u) {
        g.deg[static_cast<size_t>(u)] = hero_degree(g.h, u);
        const int* p = hero_neighbors(g.h, u);
        if (!std::is_sorted(p, p + g.deg[static_cast<size_t>(u)])) {
            if (g.fixed.empty()) g.fixed.resize(static_cast<size_t>(g.n));
            g.fixed[static_cast<size_t>(u)].assign(p, p + g.deg[static_cast<size_t>(u)]);
            std::sort(g.fixed[static_cast<size_t>(u)].begin(), g.fixed[static_cast<size_t>(u)].end());
            p = g.fixed[static_cast<size_t>(u)].data();
        }
        g.nbr[static_cast<size_t>(u)] = p;
        g.entries += g.deg[static_cast<size_t>(u)];
    }
}

struct TaskMethod {
    std::string name, mode;
    std::function<long long()> task;  // computes the task once and returns its count
};

// Whether --only names a method, by its name or by name[mode]. Without --only: every method.
// The drivers ask this before they build an index, so that a process with --only merge, say,
// does not build the indices of the other methods.
inline bool wanted(const Args& a, const std::string& name, const std::string& mode = "") {
    if (a.only.empty()) return true;
    const std::string label = mode.empty() ? name : name + "[" + mode + "]";
    for (const std::string& o : a.only)
        if (o == name || o == label) return true;
    return false;
}

// Whether --only names a method that has modes in at least one of them (as in prism[S]).
inline bool wanted_in_any_mode(const Args& a, const std::string& name) {
    if (wanted(a, name)) return true;
    for (const auto& m : a.modes)
        if (wanted(a, name, m)) return true;
    return false;
}

// Refuses a name in --only that is no method of the driver (the names are the method names
// and, for a method with modes, name[mode]): a misspelt name would otherwise run nothing and
// pass unnoticed.
inline void check_only(const Args& a, const std::vector<std::string>& names, const char* usage) {
    for (const std::string& o : a.only)
        if (std::find(names.begin(), names.end(), o) == names.end()) {
            std::fprintf(stderr, "unknown method %s\n%s", o.c_str(), usage);
            std::exit(2);
        }
}

// The methods of --only as one line of comma separated names, for the summary file.
inline std::string method_list(const Args& a) {
    if (a.only.empty()) return "all";
    std::string s;
    for (size_t i = 0; i < a.only.size(); ++i) s += (i ? "," : "") + a.only[i];
    return s;
}

// Runs every method in a process of its own, pass by pass, and writes one row:
//   graph,ordering,method,mode,count,passes,s_cold,s_min,s_med,s_mean,timed_out,failed,mismatch,load1
// The reference count is that of the first method, by name, in `reference` that is among the
// methods; it runs first. If it finishes no pass, the first method that does gives the
// reference. A method whose count differs from the reference has mismatch = 1. `what` names
// the count for stdout.
inline void run_task_methods(const std::vector<TaskMethod>& methods, const Args& a, FILE* csv, FILE* sum,
                             const char* what, const std::vector<std::string>& reference) {
    std::vector<const TaskMethod*> todo;
    for (const TaskMethod& m : methods)
        if (wanted(a, m.name, m.mode)) todo.push_back(&m);
    for (const std::string& name : reference) {
        auto it = std::find_if(todo.begin(), todo.end(), [&](const TaskMethod* m) { return m->name == name; });
        if (it != todo.end()) {
            std::rotate(todo.begin(), it, it + 1);
            break;
        }
    }
    long long ref_count = -1;
    std::string ref_name = "-";
    for (const TaskMethod* m : todo) {
        const double load1 = loadavg1();
        if (!a.cores.empty()) pin_to_cpus(a.cores.substr(0, a.cores.find('-')));  // the child inherits it
        const ForkedRun r = run_forked(m->task, [] { evict_caches(); }, a.reps, a.timeout_s);
        const PassStats st = pass_stats(r.passes);
        const long long count = r.passes.empty() ? -1 : r.passes[0].count;
        if (ref_count < 0 && count >= 0) {
            ref_count = count;
            ref_name = m->mode.empty() ? m->name : m->name + "[" + m->mode + "]";
        }
        int mismatch = 0;
        for (const PassResult& p : r.passes) mismatch |= p.count != count;
        mismatch |= ref_count >= 0 && count >= 0 && count != ref_count;
        const char* verdict = r.failed ? "FAILED" : r.timed_out ? "TIMEOUT" : "ok";
        const std::string label = m->mode.empty() ? m->name : m->name + "[" + m->mode + "]";
        std::printf("%-20s %-22s %s %14lld passes %zu/%d  cold %9.4f s  min %9.4f s  med %9.4f s  %s%s\n",
                    a.graph.c_str(), label.c_str(), what, count, r.passes.size(), a.reps, st.cold, st.min, st.med,
                    verdict, mismatch ? "  MISMATCH" : "");
        std::fflush(stdout);
        std::fprintf(csv, "%s,%s,%s,%s,%lld,%zu,%.4f,%.4f,%.4f,%.4f,%d,%d,%d,%.1f\n", a.graph.c_str(),
                     a.ordering.c_str(), m->name.c_str(), m->mode.c_str(), count, r.passes.size(), st.cold, st.min,
                     st.med, st.mean, r.timed_out ? 1 : 0, r.failed ? 1 : 0, mismatch, load1);
        std::fflush(csv);
        if (r.failed)
            emit(sum, "%s failed=%d timed_out=%d\n", label.c_str(), r.failed ? 1 : 0, r.timed_out ? 1 : 0);
    }
    emit(sum, "reference=%s count=%lld\n", ref_name.c_str(), ref_count);
}

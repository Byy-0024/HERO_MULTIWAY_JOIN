// compare_mc of mc_merge_p2 (12-09 evening): the compare_mc of mc_pivot3 with one method
// more, merge_native_copy:RULE — Graph::maximal_cliques of HERO as it is, with the
// choice of the pivot as a parameter (hero_iface.cpp).
//
// compare_mc of the scratch experiment mc_pivot3 (12-08): maximal clique enumeration (the paper's
// task MC) under the three pivot rules of QFilter's implementation, and under the rule of
// HERO for the contrast.
//
//   compare_mc <graphdir> <ordering> <outdir> [--graph NAME] [--modes C,S] [--reps R]
//               [--cores FIRST-LAST] [--timeout SECONDS] [--only METHODS] [--pivot RULE]
//
// The baseline of the paper lists three pivot rules in OrgMaximalClique::Tomita of
// GraphSetIntersection (the heuristics 1, 2 and 3 of mc_engine.hpp); its two maximal clique
// classes are fixed to one each (BPMaximalClique to 2, RoaringMaximalClique to 3), and
// HERO has a rule of its own. So that the rule is all that differs, the search of
// HERO is written down once for the candidate sets of every operator (mc_engine.hpp),
// and --pivot RULE (hero, qf1, qf2, qf3) sets the rule it follows. The rows of the engine are
// named "method:RULE":
//   merge:RULE, sib:RULE                         over the adjacency array and over the SIB forest
//   qfilter_scratch:RULE, roaring_scratch:RULE   over QFilter's kernels and over Roaring (add only)
//   prism:RULE                                   over PRISM, modes C and S (prism:RULE[S]: one of them)
//   merge_native_copy:hero|qf2                 Graph::maximal_cliques of HERO as it is,
//                                                with the pivot as a parameter (mc_merge_p2)
// All of them get the same degeneracy order. The same two classes of the baseline in copies whose
// pivot follows a rule (gsi/*_pivot.*), each with the search of its own as the original has it:
//   qfilter_p1, qfilter_p2, qfilter_p3      BPMaximalClique with heuristic 1, 2 or 3 (p2: what the
//                                            original does)
//   roaring_p1, roaring_p2, roaring_p3      RoaringMaximalClique with heuristic 1, 2 or 3 (p3: the
//                                            original)
// A method runs in a process of its own (fork) and is timed pass by pass: one pass right after
// the caches were evicted, then --reps - 1 passes without eviction; a pass that takes longer than
// --timeout seconds ends the method. With --only (method names, comma separated) just the indices
// that the named methods need are built. The count of merge:RULE is the reference the other counts
// are compared with (the number of maximal cliques does not depend on the rule).
// Rows go to <outdir>/mc.csv; the build times and the sizes of the indices to
// <outdir>/<graph>__<ordering>.mc.summary.
#include <map>

#include "gsi_mc_pivot.hpp"
#include "task_load.hpp"

namespace {
const char* kUsage =
    "usage: compare_mc <graphdir> <ordering> <outdir> [--graph NAME] [--modes C,S] [--reps R]\n"
    "                 [--cores FIRST-LAST] [--timeout SECONDS] [--only METHODS] [--pivot RULE]\n"
    "methods: merge:RULE, sib:RULE, roaring_scratch:RULE, qfilter_scratch:RULE, prism:RULE\n"
    "         (prism:RULE[C] or prism:RULE[S] for one mode), qfilter_p1, qfilter_p2, qfilter_p3,\n"
    "         roaring_p1, roaring_p2, roaring_p3,\n"
    "         merge_native_copy:hero or merge_native_copy:qf2; RULE is hero, qf1, qf2 or qf3\n";
}  // namespace

int main(int argc, char** argv) {
    Args a;
    if (!parse_args(argc, argv, a)) {
        std::fputs(kUsage, stderr);
        return 2;
    }
    McPivot rule = kMcPivotHero;
    if (!a.pivot.empty() && !mc_pivot_parse(a.pivot, rule)) {
        std::fputs("--pivot must be hero, qf1, qf2 or qf3\n", stderr);
        return 2;
    }
    const std::string tag = std::string(":") + mc_pivot_name(rule);
    const auto w = [&](const char* m) { return wanted(a, std::string(m) + tag); };  // a method of the engine
    const auto prism_tag = "prism" + tag;
    std::vector<std::string> names = {"qfilter_p1", "qfilter_p2", "qfilter_p3", "roaring_p1", "roaring_p2",
                                      "roaring_p3"};
    const char* engine_methods[5] = {"merge", "sib", "roaring_scratch", "qfilter_scratch", "prism"};
    for (const char* m : engine_methods) {
        for (const auto& x : a.modes) names.push_back(std::string(m) + tag + "[" + x + "]");
        names.push_back(std::string(m) + tag);
    }
    // The method of mc_merge_p2: their enumeration as it is, under its own rule or under rule 2.
    names.push_back("merge_native_copy" + tag);
    check_only(a, names, kUsage);
    if (wanted(a, "merge_native_copy" + tag) && rule != kMcPivotHero && rule != kMcPivotQf2) {
        std::fputs("merge_native_copy follows hero or qf2 only\n", stderr);
        return 2;
    }
    TaskGraph g;
    load_task_graph(a, g);
    const int n = g.n;

    // ----- the indices ------------------------------------------------------------------
    // What no method of --only needs is not built.
    const bool need_engine = w("merge") || w("sib") || w("roaring_scratch") || w("qfilter_scratch") ||
                             wanted_in_any_mode(a, prism_tag);
    // The two classes of the authors' baseline in copies whose pivot follows heuristic 1, 2 or 3.
    GsiMcP* gp_qf[3] = {nullptr, nullptr, nullptr};
    GsiMcP* gp_ro[3] = {nullptr, nullptr, nullptr};
    double copy_build_s[6] = {0, 0, 0, 0, 0, 0};
    for (int r = 0; r < 3; ++r) {
        const std::string k = std::to_string(r + 1);
        if (wanted(a, "qfilter_p" + k))
            gp_qf[r] = gsi_mc_pivot_new(false, r + 1, n, g.nbr.data(), g.deg.data(), copy_build_s[r]);
        if (wanted(a, "roaring_p" + k))
            gp_ro[r] = gsi_mc_pivot_new(true, r + 1, n, g.nbr.data(), g.deg.data(), copy_build_s[3 + r]);
    }
    const double rss_graph = rss_mb();  // the graph and the classes of --only are loaded
    const double sib_build_s = w("sib") ? hero_build(g.h) : 0;  // SIB_Forest(g), as main.cpp builds it for MC
    const long long sib_nodes = w("sib") ? hero_node_count(g.h) : 0;
    const double rss_sib = rss_mb();
    PrismIndex* p = wanted_in_any_mode(a, prism_tag) ? prism_create() : nullptr;
    const double prism_build_s = p ? prism_build(p, n, g.nbr.data(), g.deg.data()) : 0;
    const long long prism_bytes = p ? prism_memory_bytes(p) : 0;
    const double rss_prism = rss_mb();
    RoaringIndex* ro = w("roaring_scratch") ? roaring_create() : nullptr;
    const double roaring_build_s = ro ? roaring_build(ro, n, g.nbr.data(), g.deg.data()) : 0;
    const long long roaring_bytes = ro ? roaring_memory_bytes(ro) : 0;
    QFilterIndex* qf = w("qfilter_scratch") ? qfilter_create() : nullptr;
    const double qfilter_build_s = qf ? qfilter_build(qf, n, g.nbr.data(), g.deg.data()) : 0;
    const double rss_bitmaps = rss_mb();
    // The order every search of the engine follows; outside every timing.
    std::vector<int> order;
    if (need_engine) hero_mc_degeneracy_order(g.h, order);

    const std::string tag_file = a.graph + "__" + a.ordering;
    FILE* sum = std::fopen((a.outdir + "/" + tag_file + ".mc.summary").c_str(), "w");
    FILE* csv = std::fopen((a.outdir + "/mc.csv").c_str(), "a");
    if (!sum || !csv) {
        std::perror("output files");
        return 1;
    }
    std::fseek(csv, 0, SEEK_END);  // in append mode the position is not the end until sought
    if (std::ftell(csv) == 0)
        std::fprintf(csv,
                     "graph,ordering,method,mode,count,passes,s_cold,s_min,s_med,s_mean,timed_out,failed,"
                     "mismatch,load1\n");
    emit(sum, "graph=%s ordering=%s n=%d adjacency_entries=%lld pivot=%s\n", a.graph.c_str(), a.ordering.c_str(), n,
         g.entries, mc_pivot_name(rule));
    emit(sum, "methods=%s\n", method_list(a).c_str());
    emit(sum, "sib_build_s=%.3f sib_nodes=%lld rss_mb graph_and_classes=%.0f after_sib=%.0f\n", sib_build_s,
         sib_nodes, rss_graph, rss_sib);
    emit(sum, "prism_build_s=%.3f prism_bytes=%lld rss_mb after_prism=%.0f\n", prism_build_s, prism_bytes,
         rss_prism);
    emit(sum, "pivot_copies_build_s qfilter_p1=%.3f p2=%.3f p3=%.3f roaring_p1=%.3f p2=%.3f p3=%.3f\n",
         copy_build_s[0], copy_build_s[1], copy_build_s[2], copy_build_s[3], copy_build_s[4], copy_build_s[5]);
    emit(sum, "roaring_build_s=%.3f roaring_bytes=%lld qfilter_build_s=%.3f qfilter_bytes_uint=%lld "
              "qfilter_bytes_bsr=%lld rss_mb after_bitmaps=%.0f\n",
         roaring_build_s, roaring_bytes, qfilter_build_s, qf ? qfilter_memory_bytes(qf, false) : 0,
         qf ? qfilter_memory_bytes(qf, true) : 0, rss_bitmaps);
    for (const auto& m : a.modes) {
        const bool ok = prism_set_mode(m.c_str());
        emit(sum, "prism_mode[%s] set=%d read_back=%d\n", m.c_str(), ok ? 1 : 0, prism_mode_code());
    }
    if (a.timeout_s > 0) emit(sum, "timeout_s_per_pass=%d\n", a.timeout_s);
    std::fflush(stdout);

    // ----- the methods ------------------------------------------------------------------
    // The operators are made here, before any fork, so that their construction is not timed.
    std::unique_ptr<McOperator> op_merge = w("merge") ? hero_mc_operator(g.h, n, kHeroMcMerge) : nullptr;
    std::unique_ptr<McOperator> op_sib = w("sib") ? hero_mc_operator(g.h, n, kHeroMcSib) : nullptr;
    std::unique_ptr<McOperator> op_roaring = ro ? roaring_mc_operator(ro) : nullptr;
    std::unique_ptr<McOperator> op_qfilter = qf ? qfilter_mc_operator(qf) : nullptr;
    std::map<std::string, std::unique_ptr<McOperator>> op_prism;
    if (p)
        for (const auto& mode : a.modes) op_prism[mode] = prism_mc_operator(p, n);
    std::vector<char> visited(static_cast<size_t>(n));
    auto enumerate = [&](McOperator& op) { return mc_enumerate(op, n, g.deg.data(), order, visited, rule); };

    std::vector<TaskMethod> ms;
    if (op_merge) ms.push_back({"merge" + tag, "", [&] { return enumerate(*op_merge); }});
    if (op_sib) ms.push_back({"sib" + tag, "", [&] { return enumerate(*op_sib); }});
    if (op_roaring) ms.push_back({"roaring_scratch" + tag, "", [&] { return enumerate(*op_roaring); }});
    if (op_qfilter) ms.push_back({"qfilter_scratch" + tag, "", [&] { return enumerate(*op_qfilter); }});
    if (p) {
        for (const auto& mode : a.modes) {
            const std::string md = mode;
            McOperator* op = op_prism[md].get();
            ms.push_back({"prism" + tag, md, [&, md, op] {
                             prism_set_mode(md.c_str());
                             return enumerate(*op);
                         }});
        }
    }
    // Graph::maximal_cliques as it is (hero_iface.cpp), with the pivot as a parameter. It needs
    // no index: the graph alone, which load_task_graph has loaded.
    if (wanted(a, "merge_native_copy" + tag))
        ms.push_back({"merge_native_copy" + tag, "", [h = g.h, rule] {
                         long long count = 0;
                         hero_mc_native_copy(h, &count, rule);
                         return count;
                     }});
    // The classes of the baseline in copies. Each pass calls maximal_clique_degen() again.
    for (int r = 0; r < 3; ++r) {
        const std::string k = std::to_string(r + 1);
        if (gp_qf[r]) {
            GsiMcP* c = gp_qf[r];
            ms.push_back({"qfilter_p" + k, "", [c] {
                             int count = 0;
                             gsi_mc_pivot_run(c, count);
                             return static_cast<long long>(count);
                         }});
        }
        if (gp_ro[r]) {
            GsiMcP* c = gp_ro[r];
            ms.push_back({"roaring_p" + k, "", [c] {
                             int count = 0;
                             gsi_mc_pivot_run(c, count);
                             return static_cast<long long>(count);
                         }});
        }
    }
    // The count of the engine's Merge enumeration is the reference; it is the same under every rule.
    run_task_methods(ms, a, csv, sum, "cliques", {"merge" + tag});

    std::fclose(csv);
    std::fclose(sum);
    if (qf) qfilter_destroy(qf);
    if (ro) roaring_destroy(ro);
    for (int r = 0; r < 3; ++r) {
        if (gp_qf[r]) gsi_mc_pivot_free(gp_qf[r]);
        if (gp_ro[r]) gsi_mc_pivot_free(gp_ro[r]);
    }
    if (p) prism_destroy(p);
    return 0;
}

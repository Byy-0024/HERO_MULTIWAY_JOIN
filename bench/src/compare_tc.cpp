// compare_tc: triangle counting (the paper's task TC) with HERO's own two implementations and
// with PRISM, Roaring and QFilter as the pairwise operator, all on one graph.
//
//   compare_tc <graphdir> <ordering> <outdir> [--graph NAME] [--modes C,S] [--reps R]
//               [--cores FIRST-LAST] [--timeout SECONDS] [--only METHODS]
//
// Every method computes the same sum over the directed edges (u, v): |N(u) ∩ N(v)|, which is
// six times the number of triangles. A method runs in a process of its own (fork) and is
// timed pass by pass: one pass right after the caches were evicted, then --reps - 1 passes
// without eviction; a pass that takes longer than --timeout seconds ends the method. The
// indices are built before, outside every timing; with --only (method names, comma
// separated) just the indices that the named methods need.
// Rows go to <outdir>/tc.csv; the build times and the sizes of the indices to
// <outdir>/<graph>__<ordering>.tc.summary.
//
// The two bitmap baselines of the paper are the programs of the authors' baseline as they
// are (gsi_tc_mc.hpp): roaring is RoaringTriangleCount, qfilter is BPTriangleCount. The rows
// with the suffix _scratch are the same two operators written down in this harness for the
// operator test of the paper (bitmap_iface.hpp); they are not methods of the paper.
#include "gsi_tc_mc.hpp"
#include "task_load.hpp"

namespace {
const char* kUsage =
    "usage: compare_tc <graphdir> <ordering> <outdir> [--graph NAME] [--modes C,S]\n"
    "                 [--reps R] [--cores FIRST-LAST] [--timeout SECONDS] [--only METHODS]\n"
    "methods: merge, sib, sib_fixed, roaring, qfilter, prism[MODE],\n"
    "         roaring_scratch, qfilter_scratch, qfilter_bsr_scratch\n";
}  // namespace

int main(int argc, char** argv) {
    Args a;
    if (!parse_args(argc, argv, a)) {
        std::fputs(kUsage, stderr);
        return 2;
    }
    std::vector<std::string> names = {"merge",          "sib",              "sib_fixed", "roaring",
                                      "qfilter",        "roaring_scratch", "qfilter_scratch",
                                      "qfilter_bsr_scratch", "prism"};
    for (const auto& m : a.modes) names.push_back("prism[" + m + "]");
    check_only(a, names, kUsage);
    TaskGraph g;
    load_task_graph(a, g);
    const int n = g.n;

    // ----- the indices ------------------------------------------------------------------
    // What no method of --only needs is not built (graph500-25 runs in several processes
    // at once, each with its methods). Merge reads the adjacency array only.
    const bool need_sib = wanted(a, "sib") || wanted(a, "sib_fixed");
    const bool need_prism = wanted_in_any_mode(a, "prism");
    double authors_roaring_build_s = 0, authors_qfilter_build_s = 0;
    GsiTc* gt_ro =
        wanted(a, "roaring") ? gsi_tc_new(true, n, g.nbr.data(), g.deg.data(), authors_roaring_build_s) : nullptr;
    GsiTc* gt_qf =
        wanted(a, "qfilter") ? gsi_tc_new(false, n, g.nbr.data(), g.deg.data(), authors_qfilter_build_s) : nullptr;
    const double rss_authors = rss_mb();
    const bool need_roaring = wanted(a, "roaring_scratch");
    const bool need_qfilter = wanted(a, "qfilter_scratch") || wanted(a, "qfilter_bsr_scratch");

    const double rss_graph = rss_mb();
    const double sib_build_s = need_sib ? hero_build_tc(g.h) : 0;  // SIB_Forest(g, true), as for TC
    const double rss_sib = rss_mb();
    PrismIndex* p = need_prism ? prism_create() : nullptr;
    const double prism_build_s = p ? prism_build(p, n, g.nbr.data(), g.deg.data()) : 0;
    const long long prism_bytes = p ? prism_memory_bytes(p) : 0;
    const double rss_prism = rss_mb();
    RoaringIndex* ro = need_roaring ? roaring_create() : nullptr;
    const double roaring_build_s = ro ? roaring_build(ro, n, g.nbr.data(), g.deg.data()) : 0;
    const long long roaring_bytes = ro ? roaring_memory_bytes(ro) : 0;
    QFilterIndex* qf = need_qfilter ? qfilter_create() : nullptr;
    const double qfilter_build_s = qf ? qfilter_build(qf, n, g.nbr.data(), g.deg.data()) : 0;
    const double rss_bitmaps = rss_mb();

    const std::string tag = a.graph + "__" + a.ordering;
    FILE* sum = std::fopen((a.outdir + "/" + tag + ".tc.summary").c_str(), "w");
    FILE* csv = std::fopen((a.outdir + "/tc.csv").c_str(), "a");
    if (!sum || !csv) {
        std::perror("output files");
        return 1;
    }
    std::fseek(csv, 0, SEEK_END);  // in append mode the position is not the end until sought
    if (std::ftell(csv) == 0)
        std::fprintf(csv,
                     "graph,ordering,method,mode,count,passes,s_cold,s_min,s_med,s_mean,timed_out,failed,"
                     "mismatch,load1\n");
    emit(sum, "graph=%s ordering=%s n=%d adjacency_entries=%lld\n", a.graph.c_str(), a.ordering.c_str(), n,
         g.entries);
    emit(sum, "methods=%s\n", method_list(a).c_str());
    emit(sum, "sib_build_s=%.3f rss_mb graph=%.0f after_sib=%.0f\n", sib_build_s, rss_graph, rss_sib);
    emit(sum, "prism_build_s=%.3f prism_bytes=%lld rss_mb after_prism=%.0f\n", prism_build_s, prism_bytes,
         rss_prism);
    emit(sum, "authors_build_s roaring=%.3f qfilter=%.3f rss_mb after_authors=%.0f\n",
         authors_roaring_build_s, authors_qfilter_build_s, rss_authors);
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
    std::vector<TaskMethod> ms;
    if (wanted(a, "merge")) ms.push_back({"merge", "", [&] { return hero_tc_merge(g.h); }});
    if (wanted(a, "sib")) ms.push_back({"sib", "", [&] { return hero_tc_sib(g.h); }});
    if (wanted(a, "sib_fixed")) ms.push_back({"sib_fixed", "", [&] { return hero_tc_sib_fixed(g.h); }});
    // The classes of the authors' baseline. Each pass calls triangle_count() again.
    if (gt_ro)
        ms.push_back({"roaring", "", [&] {
                         unsigned long long count = 0;
                         gsi_tc_run(gt_ro, count);
                         return static_cast<long long>(count);
                     }});
    if (gt_qf)
        ms.push_back({"qfilter", "", [&] {
                         unsigned long long count = 0;
                         gsi_tc_run(gt_qf, count);
                         return static_cast<long long>(count);
                     }});
    if (ro) ms.push_back({"roaring_scratch", "", [&] { return roaring_tc(ro); }});
    if (qf) {
        ms.push_back({"qfilter_scratch", "", [&] { return qfilter_tc(qf); }});        // sorted arrays
        ms.push_back({"qfilter_bsr_scratch", "", [&] { return qfilter_bsr_tc(qf); }});  // (base, state) pairs
    }
    if (p) {
        for (const auto& mode : a.modes) {
            const std::string md = mode;
            ms.push_back({"prism", md, [&, md] {
                             prism_set_mode(md.c_str());
                             return prism_tc(p, n, g.nbr.data(), g.deg.data());
                         }});
        }
    }
    // The count of Merge is the reference. A process without Merge (sib and sib_fixed only)
    // takes that of sib_fixed: the loop of SIB without the vertex that the iterator hands out
    // for an empty first node.
    run_task_methods(ms, a, csv, sum, "edges", {"merge", "sib_fixed"});

    std::fclose(csv);
    std::fclose(sum);
    if (qf) qfilter_destroy(qf);
    if (ro) roaring_destroy(ro);
    if (gt_qf) gsi_tc_free(gt_qf);
    if (gt_ro) gsi_tc_free(gt_ro);
    if (p) prism_destroy(p);
    return 0;
}

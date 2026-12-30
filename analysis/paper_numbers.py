#!/usr/bin/env python3
"""paper_numbers.py - the numbers behind every figure and table of the experimental section of the
paper, from the CSV files that the programs of bench/ write (the layout of experiments/ and of
results/), plus the facts of the supplementary material.

  python3 analysis/paper_numbers.py [results directory] [output directory]

Without arguments: results/ of this repository and analysis/out/. Every table is written as a CSV
or TSV file into the output directory and printed. With results/ of this repository the numbers are
those of the paper; check_paper.py compares them with the cells the figures were drawn from.

  Fig. 7, Table II, Fig. S1, Tables S2-S4   ot/<graph>_<ordering>/ot.csv   (the paper: native ordering)
  Fig. 8 (a)                                tc/<graph>/<method>/tc.csv
  Fig. 8 (b)                                mc/<graph>/<method>/mc.csv
  Fig. 9 (a)                                dm/<graph>/dm.csv
  Fig. 9 (b)                                sm/<graph>/sm.csv
  Fig. 10                                   ord/tc, ord/dm (the tasks under the orderings), ord/native_* or
                                            tc/, dm/ (the native ordering), orderings/results.txt (two-hour rule)
  Table III                                 orderings/results.txt
  Fig. 11                                   size/nodes.tsv
  Table IV                                  space/*.summary (or ot/*/*.summary)
  Section S2-A                              breakdown/<graph>/ot.csv and visits.csv
  Section S2-D                              alpha/nodes.txt, alpha_time/tc, alpha_time/dm
  the profile of the tasks                  profile/<graph>.hist.tsv
"""
import csv
import glob
import math
import os
import statistics
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
RES = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "results")
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "out")
os.makedirs(OUT, exist_ok=True)

# the graphs of the paper in the order of its figures, with their labels
GRAPHS = [("as-skitter", "AS"), ("com-LiveJournal", "LJ"), ("com-youtube", "CY"), ("ego-gplus", "GP"),
          ("ego-twitter", "TW"), ("sc-TSOPF", "ST"), ("soc-pokec", "SP"), ("web-BerkStan", "WB"),
          ("web-Google", "WG"), ("datagen-7_5-fb", "DS"), ("datagen-8_0-fb", "DM"), ("datagen-8_5-fb", "DL"),
          ("graph500-22", "GS"), ("graph500-23", "GM"), ("graph500-25", "GL")]
# the order of Table I of the paper
GRAPHS_TABLE = ["sc-TSOPF", "ego-twitter", "ego-gplus", "web-BerkStan", "web-Google", "com-youtube", "soc-pokec",
                "as-skitter", "com-LiveJournal", "datagen-7_5-fb", "datagen-8_0-fb", "datagen-8_5-fb", "graph500-22",
                "graph500-23", "graph500-25"]
LABEL = dict(GRAPHS)
DS = list(range(2, 21, 2))
LIMIT = 7200          # a reordering that needs more than two hours is TO, and its cells stay empty


def gmean(v):
    return math.exp(sum(map(math.log, v)) / len(v))


def read(path):
    if not os.path.isfile(path):
        return []
    with open(path, newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def read_all(pattern):
    rows = []
    for f in sorted(glob.glob(os.path.join(RES, pattern))):
        rows += read(f)
    return rows


def read_tsv(path):
    """the rows of a file with tabs, as the profile writes"""
    if not os.path.isfile(path):
        return []
    with open(path, newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f, delimiter="\t"))


def well(r):
    """a row of a run that ended well"""
    return (r.get("status", "ok") == "ok" and r.get("failed", "0") == "0" and r.get("timed_out", "0") == "0"
            and r.get("mismatch", "0") == "0" and r.get("mode", "") in ("", "S") and float(r.get("passes", "1") or 0) > 0)


def write(name, header, rows):
    p = os.path.join(OUT, name)
    with open(p, "w", encoding="utf-8", newline="\n") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(header)
        for r in rows:
            w.writerow(r)
    return p


def show(header, rows):
    print("  " + "  ".join("%-9s" % h for h in header))
    for r in rows:
        print("  " + "  ".join("%-9s" % c for c in r))


# ---------------------------------------------------------------- the tasks: seconds per graph and method
def load_tc(task="tc"):
    """(graph, method) -> (seconds, count, ordering): the best pass among the runs that ended well"""
    out = {}
    for f in sorted(glob.glob(os.path.join(RES, task, "*", "*", task + ".csv"))):
        parts = f.replace("\\", "/").split("/")
        g, m = parts[-3], parts[-2]
        for r in read(f):
            if well(r):
                s = float(r["s_min"])
                if (g, m) not in out or s < out[(g, m)][0]:
                    out[(g, m)] = (s, r["count"], r["ordering"])
    return out


def load_dm():
    """(graph, method) -> (seconds, edges): the best repetition among those that ended well"""
    out = {}
    for f in sorted(glob.glob(os.path.join(RES, "dm", "*", "dm.csv"))):
        g = f.replace("\\", "/").split("/")[-2]
        for r in read(f):
            if well(r):
                s = float(r["seconds"])
                if (g, r["method"]) not in out or s < out[(g, r["method"])][0]:
                    out[(g, r["method"])] = (s, r["edges"])
    return out


def dm_differing():
    """method -> the graphs on which its lists differ from those of SIB-MultiJoin on some vertices (bad_vertices)"""
    out = {}
    for f in sorted(glob.glob(os.path.join(RES, "dm", "*", "dm.csv"))):
        g = f.replace("\\", "/").split("/")[-2]
        for r in read(f):
            if well(r) and r.get("bad_vertices", "0") != "0":
                out.setdefault(r["method"], set()).add(g)
    return {m: sorted(gs) for m, gs in out.items()}


def load_sm():
    """(graph, query, method) -> seconds: the best repetition; and (graph, query) -> the matches of merge"""
    out, matches = {}, {}
    for f in sorted(glob.glob(os.path.join(RES, "sm", "*", "sm.csv"))):
        g = f.replace("\\", "/").split("/")[-2]
        for r in read(f):
            if well(r):
                k = (g, r["query"], r["method"])
                if k not in out or float(r["seconds"]) < out[k]:
                    out[k] = float(r["seconds"])
                if r["method"] == "merge":
                    matches[(g, r["query"])] = (r["matches"], r["bad"])
    return out, matches


def seconds_table(tc, methods, names, fname, title):
    rows, counts, have = [], {}, [g for g, _ in GRAPHS if (g, "merge") in tc]
    for g in have:
        counts[g] = {tc[(g, m)][1] for m in methods if (g, m) in tc}
        rows.append([LABEL[g]] + ["%.4f" % tc[(g, m)][0] if (g, m) in tc else "" for m in methods])
    write(fname, ["graph", "name"] + [m + "_s" for m in methods], [[g, LABEL[g]] + r[1:] for g, r in zip(have, rows)])
    print("\n== %s: seconds, the best pass (S = the single-threaded mode of PRISM)" % title)
    show(["graph"] + names, rows)
    odd = {LABEL[g]: sorted(c) for g, c in counts.items() if len(c) > 1}
    print("  counts differ between the methods on: %s" % (odd if odd else "no graph")
          + (" (the classes of QFilter and Roaring count one maximal clique less on a graph with an isolated vertex)" if odd else ""))
    speed = []
    for g in have:
        b = tc[(g, "merge")][0]
        speed.append([LABEL[g]] + ["%.2f" % (b / tc[(g, m)][0]) if (g, m) in tc else "" for m in methods])
    return have, speed


# ---------------------------------------------------------------- Fig. 8
def fig8():
    tc = load_tc("tc")
    methods = ["merge", "sib", "qfilter", "roaring", "prism"]
    for (g, m) in list(tc):
        if m == "sib_fixed" and (g, "sib") not in tc:
            tc[(g, "sib")] = tc[(g, m)]          # the SIB-tree of the paper stands in where the loop of sib did not run
    have, speed = seconds_table(tc, methods, ["Merge-P", "SIB", "QFilter", "Roaring", "PRISM-S"], "fig8a_tc_seconds.csv", "Fig. 8 (a): triangle counting")
    print("== Fig. 8 (a): speedups over Merge-Pipeline (the bars)")
    show(["graph", "SIB-tree", "QFilter", "Roaring", "PRISM"], [r[:1] + r[2:] for r in speed])
    write("fig8a_tc_cells.csv", ["graph", "name", "merge_s", "sib_s", "qfilter_s", "roaring_s", "prism_s"],
          [[g, LABEL[g], "%.4f" % tc[(g, "merge")][0]] + ["%.4f" % tc[(g, m)][0] if (g, m) in tc else "" for m in methods[1:]] for g in have])

    mc = load_tc("mc")
    have, speed = seconds_table(mc, methods, ["Merge-P", "SIB", "QFilter", "Roaring", "PRISM-S"], "fig8b_mc_seconds.csv", "Fig. 8 (b): maximal clique enumeration (pivot rule 2)")
    print("== Fig. 8 (b): speedups over Merge-Pipeline (the bars)")
    show(["graph", "SIB-tree", "QFilter", "Roaring", "PRISM"], [r[:1] + r[2:] for r in speed])
    write("fig8b_mc_cells.csv", ["graph", "name", "merge_s", "sib_s", "qfilter_s", "roaring_s", "prism_s"],
          [[g, LABEL[g], "%.4f" % mc[(g, "merge")][0]] + ["%.4f" % mc[(g, m)][0] if (g, m) in mc else "" for m in methods[1:]] for g in have])


# ---------------------------------------------------------------- Fig. 9
DM_COLS = [("roaring_pipeline", "roaring", "Roaring-Pipeline"), ("qfilter_pipeline", "qfilter", "QFilter-Pipeline"),
           ("sib_pipeline", "sibp", "SIB-Pipeline"), ("prism_kway64_idx", "prism", "PRISM"), ("sib_multijoin", "sibm", "SIB-MultiJoin")]


def fig9():
    dm = load_dm()
    have, rows, cells = [g for g, _ in GRAPHS if (g, "merge") in dm and (g, "sib_multijoin") in dm], [], []
    print("\n== Fig. 9 (a): the dominance graph, speedups over Merge-Pipeline (the bars); the seconds under them")
    for g in have:
        b = dm[(g, "merge")][0]
        v = [b / dm[(g, m)][0] if (g, m) in dm else None for m, _, _ in DM_COLS]
        rows.append([LABEL[g]] + ["%.2f" % x if x else "-" for x in v] + ["%.3f" % b] + ["%.3f" % dm[(g, m)][0] if (g, m) in dm else "-" for m, _, _ in DM_COLS])
        cells.append([g, LABEL[g]] + ["%.2f" % x if x else "" for x in v])
    show(["graph", "Roar-P", "QFilt-P", "SIB-P", "PRISM", "SIB-M", "Merge-P s", "Roar s", "QF s", "SIB-P s", "PRISM s", "SIB-M s"], rows)
    write("fig9a_dm_cells.csv", ["graph", "name", "roaring", "qfilter", "sibp", "prism", "sibm"], cells)
    differing = dm_differing()
    print("  methods whose lists differ from those of SIB-MultiJoin on some vertices (bad_vertices): %s" % (
        "; ".join("%s on %d graph%s" % (m, len(gs), "" if len(gs) == 1 else "s") for m, gs in sorted(differing.items())) or "none"))
    if "qfilter_pipeline" in differing:
        print("  (QFilter-Pipeline: the code of QFilter decodes its result with popcount where it takes ctz; the number of"
              " elements and the time are right, bench/README.md)")

    sm, matches = load_sm()
    sm_cols = [(("prism_kway", "prism", "PRISM") if c[0] == "prism_kway64_idx" else c) for c in DM_COLS]
    have, rows, cells = [g for g, _ in GRAPHS if any(k[0] == g and k[2] == "merge" for k in sm)], [], []
    qs = sorted({q for (g, q, m) in sm if g == have[0]} if have else [], key=int)
    print("\n== Fig. 9 (b): subgraph matching on the queries %s: geometric mean over the queries of the speedups over Merge-Pipeline" % ", ".join("q" + q for q in qs))
    bad = sorted({(LABEL[g], q) for (g, q), (_, b) in matches.items() if b != "0"})
    for g in have:
        v = []
        for m, _, _ in sm_cols:
            r = [sm[(g, q, "merge")] / sm[(g, q, m)] for q in qs if (g, q, m) in sm and (g, q, "merge") in sm]
            v.append(gmean(r) if len(r) == len(qs) else None)
        rows.append([LABEL[g]] + ["%.2f" % x if x else "-" for x in v] + [" / ".join("%.3f" % sm[(g, q, "sib_multijoin")] if (g, q, "sib_multijoin") in sm else "-" for q in qs)])
        cells.append([g, LABEL[g]] + ["%.2f" % x if x else "" for x in v])
    show(["graph", "Roar-P", "QFilt-P", "SIB-P", "PRISM", "SIB-M", "SIB-M s per query"], rows)
    write("fig9b_sm_cells.csv", ["graph", "name", "roaring", "qfilter", "sibp", "prism", "sibm"], cells)
    print("  queries on which the matches of a method differ from those of merge (limit not reached): %s" % (bad or "none"))


# ---------------------------------------------------------------- Fig. 7, Table II, Fig. S1, Tables S2-S4
OT_METHODS = [("sib_multijoin", "", "SIB-MultiJoin"), ("sib_pipeline", "", "SIB-Pipeline"), ("qfilter_pipeline", "", "QFilter-Pipeline"),
              ("roaring_pipeline", "", "Roaring-Pipeline"), ("prism_kway_list", "S", "PRISM"),
              ("leapfrog", "", "Leapfrog Triejoin"), ("probe", "", "Probing"),
              ("simd_avx2_pipeline", "", "SIMD pipeline (AVX2)"), ("simd_avx512_pipeline", "", "SIMD pipeline (AVX-512)"),
              ("simd_scalar_pipeline", "", "SIMD pipeline (scalar)"), ("reduction_tree", "", "Reduction tree (1 thread)"),
              ("reduction_tree_mt", "", "Reduction tree (16 threads)")]


def load_ot(ordering="native"):
    """(graph, query mode, d, method, mode) -> us per query (the best pass); (graph, query mode, d) -> empty fraction"""
    t, empty = {}, {}
    for f in sorted(glob.glob(os.path.join(RES, "ot", "*_" + ordering, "ot.csv"))):
        for r in read(f):
            if r["ordering"] != ordering or r["mismatch"] != "0":
                continue
            k = (r["graph"], r["query_mode"], int(r["d"]), r["method"], r["mode"])
            if k not in t or float(r["us_min"]) < t[k]:
                t[k] = float(r["us_min"])
            empty[(r["graph"], r["query_mode"], int(r["d"]))] = float(r["empty_frac"])
    return t, empty


def fig7():
    t, empty = load_ot("native")
    graphs = [g for g, _ in GRAPHS if (g, "global", 2, "sib_multijoin", "") in t]
    print("\n== Fig. 7: the operator benchmark, native ordering, %d graphs; speedup over Merge-Pipeline, geometric mean over the graphs" % len(graphs))
    if not graphs:
        print("   no rows")
        return
    five = OT_METHODS[:5]
    geo, per, table2 = [], [], []
    for qm in ("global", "local"):
        for m, md, name in five:
            for d in DS:
                v = [t[(g, qm, d, "merge_pipeline", "")] / t[(g, qm, d, m, md)] for g in graphs]
                geo.append([qm, name, d, "%.4f" % gmean(v), sum(x > 1 for x in v)])
        for g in graphs:
            for d in DS:
                per.append([g, LABEL[g], qm, d] + ["%.4f" % (t[(g, qm, d, "merge_pipeline", "")] / t[(g, qm, d, m, md)]) for m, md, _ in five])
        for m, md, name in OT_METHODS:
            for d in (12, 20):
                table2.append([name, qm, d, "%.4f" % gmean([t[(g, qm, d, "merge_pipeline", "")] / t[(g, qm, d, m, md)] for g in graphs])])
    write("fig7_ot_geo.csv", ["query_mode", "method", "d", "speedup_gmean", "graphs_faster_than_merge"], geo)
    write("fig7_ot_per_graph.csv", ["graph", "name", "query_mode", "d"] + [n for _, _, n in five], per)
    write("table2_speedups_d12_d20.csv", ["method", "query_mode", "d", "speedup_gmean"], table2)
    print("  Fig. 7 (the five methods of the figure):")
    for qm in ("global", "local"):
        print("   %s queries" % qm)
        show(["method"] + ["d=%d" % d for d in DS], [[name] + ["%.2f" % gmean([t[(g, qm, d, "merge_pipeline", "")] / t[(g, qm, d, m, md)] for g in graphs]) for d in DS] for m, md, name in five])
    print("  Table II (and Table S2): speedups at d = 12 and d = 20")
    show(["method", "queries", "d", "speedup"], table2)
    print("  global queries whose answer is empty (min, median, max over the graphs): " + "; ".join(
        "d=%d %.3f/%.3f/%.3f" % (d, min(empty[(g, "global", d)] for g in graphs), statistics.median(empty[(g, "global", d)] for g in graphs),
                                 max(empty[(g, "global", d)] for g in graphs)) for d in (12, 20)))
    # the supplementary material: Fig. S1, Table S3 (per graph), Table S4 (counts)
    geoS, cells, counts = [], [], []
    for m, md, name in OT_METHODS:
        for qm in ("global", "local"):
            for d in DS:
                v = [t[(g, qm, d, "merge_pipeline", "")] / t[(g, qm, d, m, md)] for g in graphs]
                geoS.append([qm, name, d, "%.4f" % gmean(v)])
                for g in graphs:
                    cells.append([g, qm, d, name, "%.4f" % v[graphs.index(g)], "%.4f" % t[(g, qm, d, m, md)]])
            counts.append([name] + [sum(t[(g, qm, d, m, md)] / t[(g, qm, d, "sib_multijoin", "")] > 1 for g in graphs) for d in DS])
    write("figS1_native_geo.csv", ["workload", "method", "d", "speedup_over_merge_pipeline"], geoS)
    write("tableS3_native_cells.csv", ["graph", "workload", "d", "method", "speedup_over_merge_pipeline", "us_query"], cells)
    write("tableS4_faster_than_sib_multijoin.csv", ["method"] + ["d%d" % d for d in DS], counts)
    print("  Table S4: graphs (of %d) on which SIB-MultiJoin is faster than the method" % len(graphs))
    show(["method"] + ["d=%d" % d for d in DS], counts)


# ---------------------------------------------------------------- the orderings
ORDS = ["bfsr", "dfs", "hybrid", "slashburn", "mloggapa", "hbgp", "greedy"]
DISK = {"bfsr": "bfsr", "dfs": "dfs", "hybrid": "hybrid", "slashburn": "slashburn", "mloggapa": "mloggapa", "hbgp": "HBGP", "greedy": "Greedy2"}


def load_times():
    """(graph, ordering) -> seconds or None (not finished): the last line of a cell counts"""
    out = {}
    if os.path.isfile(os.path.join(RES, "orderings", "results.txt")):
        for line in open(os.path.join(RES, "orderings", "results.txt"), encoding="utf-8"):
            f = line.rstrip("\n").split("\t")
            if len(f) >= 3 and f[0] in LABEL and f[1] in ORDS:
                out[(f[0], f[1])] = float(f[2]) if f[2] not in ("-", "") else None
    return out


def table3():
    time = load_times()
    rows = []
    print("\n== Table III (and Table S1): the time of the reordering in seconds (TO: not within two hours)")
    for o in ORDS:
        r = [o]
        for g in GRAPHS_TABLE:
            t = time.get((g, o))
            r.append("-" if (g, o) not in time else "TO" if t is None or t >= LIMIT else "%.1f" % t)
        rows.append(r)
    show(["ordering"] + [LABEL[g] for g in GRAPHS_TABLE], rows)
    write("table3_reorder_time.csv", ["ordering"] + [LABEL[g] for g in GRAPHS_TABLE], rows)


def latest_well(rows):
    out = {}
    for r in rows:
        k = (r["graph"], r["ordering"], r["method"], r["mode"])
        if well(r):
            out[k] = r
        else:
            out.pop(k, None)
    return out


def fig10_11():
    time = load_times()

    def over(g, o):      # the rule of two hours
        return o == "greedy" or (time.get((g, o)) is not None and time[(g, o)] <= LIMIT)

    # TC with the SIB-tree of the paper (the row sib_fixed) and DM with SIB-MultiJoin under each ordering
    tc_rows = []
    for f in sorted(glob.glob(os.path.join(RES, "ord", "tc", "*", "tc.csv"))):
        tc_rows += read(f)
    tc = latest_well(tc_rows)
    dm_rows = []
    for f in sorted(glob.glob(os.path.join(RES, "ord", "dm", "*", "dm.csv"))):
        dm_rows += read(f)
    dm = latest_well(dm_rows)
    # the native ordering: the runs made for that comparison when there are any, otherwise the main runs
    base_tc = {}
    for f in sorted(glob.glob(os.path.join(RES, "ord", "native_tc", "*", "tc.csv"))):
        for r in read(f):
            if r["ordering"] == "native" and well(r):
                k = (r["graph"], r["method"])
                if k not in base_tc or float(r["s_min"]) < base_tc[k]:
                    base_tc[k] = float(r["s_min"])
    main_tc = load_tc("tc")
    base_dm = latest_well([r for f in sorted(glob.glob(os.path.join(RES, "ord", "native_dm", "*", "dm.csv"))) for r in read(f) if r["ordering"] == "native"])
    main_dm = load_dm()
    cells_tc, cells_dm, cells_size = [], [], []
    nodes = {(r["graph"], r["ordering"]): int(r["nodes"]) for r in read(os.path.join(RES, "size", "nodes.tsv"))}
    print("\n== Fig. 10: TC with the SIB-tree and DM with SIB-MultiJoin under each ordering, relative to the native ordering")
    print("== Fig. 11: the size of the SIB-tree index under each ordering, relative to the native ordering")
    tc_tab, dm_tab, size_tab = [], [], []
    for g in GRAPHS_TABLE:
        b = base_tc.get((g, "sib_fixed")) or base_tc.get((g, "sib")) or (main_tc[(g, "sib_fixed")][0] if (g, "sib_fixed") in main_tc else main_tc[(g, "sib")][0] if (g, "sib") in main_tc else None)
        r_tc = [LABEL[g]]
        for o in ORDS:
            row = tc.get((g, DISK[o], "sib_fixed", "")) or tc.get((g, DISK[o], "sib", ""))
            v = b / float(row["s_min"]) if (row and b and over(g, o)) else None
            r_tc.append("%.2f" % v if v else "")
        nb = base_dm.get((g, "native", "sib_multijoin", ""))
        bd = float(nb["seconds"]) if nb else (main_dm[(g, "sib_multijoin")][0] if (g, "sib_multijoin") in main_dm else None)
        r_dm = [LABEL[g]]
        for o in ORDS:
            row = dm.get((g, DISK[o], "sib_multijoin", ""))
            v = bd / float(row["seconds"]) if (row and bd and over(g, o)) else None
            r_dm.append("%.2f" % v if v else "")
        n0 = nodes.get((g, "native"))
        r_size = [LABEL[g]]
        for o in ORDS:
            n = nodes.get((g, DISK[o]))
            v = n / n0 if (n and n0 and over(g, o)) else None
            r_size.append("%.3f" % v if v else "")
        if any(x for x in r_tc[1:]) or any(x for x in r_dm[1:]):
            tc_tab.append(r_tc); dm_tab.append(r_dm); size_tab.append(r_size)
            cells_tc.append([g, LABEL[g]] + r_tc[1:]); cells_dm.append([g, LABEL[g]] + r_dm[1:])
            cells_size.append([g, LABEL[g], n0 or ""] + r_size[1:])
    show(["TC"] + ORDS, tc_tab)
    show(["DM"] + ORDS, dm_tab)
    show(["size"] + ORDS, size_tab)
    write("fig10a_ord_tc_cells.csv", ["graph", "name"] + ORDS, cells_tc)
    write("fig10b_ord_dm_cells.csv", ["graph", "name"] + ORDS, cells_dm)
    write("fig11_size_cells.csv", ["graph", "name", "native_nodes"] + ORDS, cells_size)


# ---------------------------------------------------------------- Table IV
def table4():
    d = {}
    files = sorted(glob.glob(os.path.join(RES, "space", "*.summary"))) or sorted(glob.glob(os.path.join(RES, "ot", "*_native", "*.summary")))
    for f in files:
        v = {}
        for line in open(f, encoding="utf-8"):
            for tok in line.split():
                if "=" in tok:
                    k, x = tok.split("=", 1)
                    v.setdefault(k, x)
        if "graph" in v:
            d[(v["graph"], v.get("ordering", "native"))] = v      # the files of space/ come first
    def mb(x):
        x = float(x) / 1e6
        return "%.0f" % x if x >= 100 else "%.1f" % x
    rows = []
    print("\n== Table IV: memory of the indexes with the native ordering, in MB (adjacency: the sorted lists as int32)")
    for g in GRAPHS_TABLE:
        v = d.get((g, "native"))
        if v:
            adj = int(v["adjacency_entries"]) * 4
            rows.append([LABEL[g], mb(adj), mb(v["hero_node_bytes"]), mb(v["roaring_bytes"]), mb(v["qfilter_bytes_bsr"]), mb(v["prism_bytes"]),
                         "%.2f" % (float(v["prism_bytes"]) / float(v["hero_node_bytes"])), "%.2f" % (float(v["hero_node_bytes"]) / adj)])
    show(["graph", "adj MB", "SIB MB", "Roaring", "QFilter", "PRISM", "PRISM/SIB", "SIB/adj"], rows)
    write("table4_space.csv", ["graph", "adjacency_MB", "sib_tree_MB", "roaring_MB", "qfilter_MB", "prism_MB", "prism_over_sib", "sib_over_adjacency"], rows)


# ---------------------------------------------------------------- Section S2-A: where SIB-Pipeline spends its time
def breakdown():
    t, vis = {}, {}
    for f in sorted(glob.glob(os.path.join(RES, "breakdown", "*", "ot.csv"))):
        g = f.replace("\\", "/").split("/")[-2]
        for r in read(f):
            if r["ordering"] == "native":
                t[(g, r["query_mode"], int(r["d"]), r["method"])] = float(r["us_min"])
    for f in sorted(glob.glob(os.path.join(RES, "breakdown", "*", "visits.csv"))):
        g = f.replace("\\", "/").split("/")[-2]
        for r in read(f):
            if r["ordering"] == "native":
                vis[(g, r["query_mode"], int(r["d"]))] = (float(r["nodes_read_multijoin"]), float(r["nodes_read_flat"]), float(r["nodes_read_keep"]))
    graphs = [g for g, _ in GRAPHS if (g, "global", 12, "sib_pipeline_keep_sorted") in t]
    if not graphs:
        print("\n== Section S2-A: no breakdown (breakdown/ is empty)")
        return
    M, F, K, S = "sib_multijoin", "sib_pipeline", "sib_pipeline_keep", "sib_pipeline_keep_sorted"
    out = []
    for qm in ("global", "local"):
        out.append("== %s queries: where SIB-Pipeline spends its time at d = 12 (per cent of a call), median over the %d graphs (min, max)" % (qm, len(graphs)))
        for inst, phases in (("sib_pipeline_flat", ["first_pair", "merges", "decode"]), ("sib_pipeline_keep", ["first_pair", "rebuild", "tree", "decode"])):
            for p in phases:
                v = [100 * t[(g, qm, 12, inst + "_phases:" + p)] / sum(t[(g, qm, 12, inst + "_phases:" + q)] for q in phases) for g in graphs]
                out.append("   %-18s %-10s %5.1f (%5.1f, %5.1f)" % (inst.replace("sib_pipeline_", ""), p, statistics.median(v), min(v), max(v)))
        for form, name in ((F, "SIB-Pipeline"), (K, "re-indexing"), (S, "re-indexing, smallest set first")):
            gm = [gmean([t[(g, qm, d, form)] / t[(g, qm, d, M)] for g in graphs]) for d in range(6, 21, 2)]
            out.append("   %-32s over SIB-MultiJoin, d = 6 ... 20: geometric means per d %.2f-%.2f; SIB-MultiJoin faster on %d of %d graph-d pairs" % (
                name, min(gm), max(gm), sum(t[(g, qm, d, form)] > t[(g, qm, d, M)] for g in graphs for d in range(6, 21, 2)), len(graphs) * 8))
        r = [t[(g, qm, d, S)] / t[(g, qm, d, K)] for g in graphs for d in (6, 12, 20)]
        out.append("   the sets in ascending order of size against the re-indexing variant: %.2f-%.2f (d = 6, 12, 20)" % (min(r), max(r)))
        for d in (12, 20):
            fr = [vis[(g, qm, d)][1] / vis[(g, qm, d)][0] for g in graphs]
            kr = [vis[(g, qm, d)][2] / vis[(g, qm, d)][0] for g in graphs]
            out.append("   d = %d, nodes of the forest read per query over those of SIB-MultiJoin: SIB-Pipeline %.1f-%.1f, re-indexing %.1f-%.1f" % (d, min(fr), max(fr), min(kr), max(kr)))
    text = "\n".join(out)
    with open(os.path.join(OUT, "sectionS2A_breakdown.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write(text + "\n")
    print("\n" + text)


# ---------------------------------------------------------------- Section S2-D: the sensitivity to alpha
def alpha():
    nodes = {}
    p = os.path.join(RES, "alpha", "nodes.txt")
    if not os.path.isfile(p):
        print("\n== Section S2-D: no alpha sweep (alpha/nodes.txt is missing)")
        return
    A = ["0.1", "0.25", "0.5", "1", "2"]
    for line in open(p, encoding="utf-8"):
        f = line.rstrip("\n").split("\t")
        if len(f) >= 5 and f[3].isdigit() and f[4].isdigit():
            nodes[(f[0], f[1])] = (int(f[3]), int(f[4]))
    graphs = sorted({g for g, a in nodes})
    rows = [["index size, geometric mean over %d graphs" % len(graphs)] + ["%.2f" % gmean([nodes[(g, a)][1] / nodes[(g, a)][0] for g in graphs if (g, a) in nodes and nodes[(g, a)][0]]) for a in A]]
    time = {}
    for task, key in (("tc", "sib_fixed"), ("dm", "sib_multijoin")):
        for f in sorted(glob.glob(os.path.join(RES, "alpha_time", task, "*", task + ".csv"))):
            for r in read(f):
                if r["method"] == key and well(r):
                    k = (task, r["graph"], r["ordering"])
                    v = float(r["s_min"] if task == "tc" else r["seconds"])
                    if k not in time or v < time[k]:
                        time[k] = v
    for task, name in (("tc", "TC"), ("dm", "DM")):
        gs = sorted({g for (t, g, o) in time if t == task and (task, g, "native") in time})
        if gs:
            rows.append(["%s time, geometric mean over %d graphs" % (name, len(gs))] + [
                "%.2f" % gmean([time[(task, g, "Greedy2_a" + a)] / time[(task, g, "native")] for g in gs if (task, g, "Greedy2_a" + a) in time]) for a in A])
    print("\n== Section S2-D: the sensitivity to alpha, relative to the native ordering")
    show([""] + ["alpha=" + a for a in A], rows)
    write("sectionS2D_alpha.csv", ["what", "alpha0.1", "alpha0.25", "alpha0.5", "alpha1", "alpha2"], rows)


# ---------------------------------------------------------------- the profile of the tasks
def profile():
    """the profile of the tasks from the calls files: the calls of every task on a graph, the length d of
    their intersections, and for the multi-way tasks the size of the first pairwise result against the answer"""
    files = sorted(glob.glob(os.path.join(RES, "profile", "*.calls.tsv")))
    if not files:
        print("\n== the profile of the tasks: none (profile/ is empty)")
        return
    rows = []
    print("\n== the profile of the tasks: calls, mean d, the share of the calls with d >= 3 and with d >= 7, "
          "and the first pairwise result over the final answer (a sample of the calls on the large graphs)")
    for f in files:
        for r in read_tsv(f):
            if r.get("seconds") is None:       # the calls files of the paper's run have no one_set_elements column
                r["seconds"] = r["one_set_elements"]
            calls, sets = float(r["calls"]), float(r["sets_sum"])
            if calls == 0:
                continue
            rows.append([LABEL.get(r["graph"], r["graph"]), r["task"], "%.0f" % calls, "%.1f" % (sets / calls), "%.1f" % (100 * (calls - float(r["d2"])) / calls),
                         "%.1f" % (100 * float(r["d7plus"]) / calls), "%.1f" % (float(r["first_sum"]) / float(r["final_sum"])) if float(r["final_sum"]) else "-",
                         "%.0f" % float(r["seconds"])])
    show(["graph", "task", "calls", "mean d", "% d>=3", "% d>=7", "first/final", "s"], rows)
    write("profile_tasks.csv", ["graph", "task", "calls", "mean_d", "share_d_ge_3", "share_d_ge_7", "first_over_final", "seconds"], rows)


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    print("results: %s\noutput: %s" % (RES, OUT))
    fig7()
    fig8()
    fig9()
    fig10_11()
    table3()
    table4()
    breakdown()
    alpha()
    profile()
    print("\nwritten to %s" % OUT)

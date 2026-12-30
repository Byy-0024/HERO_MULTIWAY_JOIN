#!/usr/bin/env python3
"""plot_figures.py - drafts of the figures of the paper from the tables that paper_numbers.py writes:
PNG files, one per (sub)figure, in the style of the figures of the paper (grouped bars on a logarithmic
axis; the operator benchmark as lines over the query length). The figures of the paper itself were
drawn by the authors from the same cells.

  python3 analysis/plot_figures.py [output directory of paper_numbers.py] [directory of the PNG files]
"""
import csv
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "out")
FIG = sys.argv[2] if len(sys.argv) > 2 else os.path.join(OUT, "figures")
os.makedirs(FIG, exist_ok=True)
plt.rcParams.update({"font.size": 13, "axes.unicode_minus": False})
ORDER = ["AS", "LJ", "CY", "GP", "TW", "ST", "SP", "WB", "WG", "DS", "DM", "DL", "GS", "GM", "GL"]


def table(name):
    """the header and the rows of a table of paper_numbers.py"""
    with open(os.path.join(OUT, name), newline="", encoding="utf-8") as f:
        rows = list(csv.reader(f))
    return rows[0], rows[1:]


def bars(name, cols, labels, colors, hatches, ylabel, title, order=ORDER, log=True, width=0.8, figsize=(12, 4.2)):
    """grouped bars: one group per graph, one bar per column; an empty cell leaves the place empty"""
    head, rows = table(name)
    rows = [r for r in rows if r[head.index("name")] in order]
    rows.sort(key=lambda r: order.index(r[head.index("name")]))
    x = np.arange(len(rows))
    w = width / len(cols)
    fig, ax = plt.subplots(figsize=figsize)
    for i, (c, lab, col, h) in enumerate(zip(cols, labels, colors, hatches)):
        v = [float(r[head.index(c)]) if r[head.index(c)] != "" else np.nan for r in rows]
        ax.bar(x + (i - (len(cols) - 1) / 2) * w, v, w, label=lab, color=col, hatch=h, edgecolor="black", linewidth=0.5)
    ax.set_xticks(x + 0.0)
    ax.set_xticklabels([r[head.index("name")] for r in rows])
    ax.set_ylabel(ylabel)
    ax.set_title(title)
    if log:
        ax.set_yscale("log")
    ax.axhline(1.0, color="black", linewidth=0.8)
    ax.grid(axis="y", alpha=0.3)
    ax.legend(ncol=len(cols), fontsize=10, loc="upper center", bbox_to_anchor=(0.5, -0.12), frameon=False)
    fig.tight_layout()
    p = os.path.join(FIG, name.replace("_cells.csv", "").replace(".csv", "") + ".png")
    fig.savefig(p, dpi=200, bbox_inches="tight")
    plt.close(fig)
    print("wrote", p)


def lines(name, methods, title, ylabel, fname):
    """speedup over the query length, one line per method; the rows: query_mode, method, d, speedup_gmean"""
    head, rows = table(name)
    ci = (head.index("workload" if "workload" in head else "query_mode"), head.index("method"), head.index("d"), len(head) - 1)
    fig, axes = plt.subplots(1, 2, figsize=(12, 4.2))
    for ax, qm in zip(axes, ("global", "local")):
        for m, style in zip(methods, ["o-", "s--", "^:", "v-.", "d-", "*-", "+-", "x--", "<:", ">-."]):
            pts = sorted((int(r[ci[2]]), float(r[ci[3]])) for r in rows if r[ci[0]] == qm and r[ci[1]] == m)
            if pts:
                ax.plot([p[0] for p in pts], [p[1] for p in pts], style, label=m, markersize=5)
        ax.set_yscale("log")
        ax.set_xticks(range(2, 21, 2))
        ax.set_xlabel("query length d")
        ax.set_ylabel(ylabel)
        ax.set_title("%s queries" % qm)
        ax.axhline(1.0, color="black", linewidth=0.8)
        ax.grid(alpha=0.3)
    axes[0].legend(fontsize=10, ncol=2)
    fig.suptitle(title)
    fig.tight_layout()
    p = os.path.join(FIG, fname)
    fig.savefig(p, dpi=200, bbox_inches="tight")
    plt.close(fig)
    print("wrote", p)


C4 = ["#50A1EC", "#F79B55", "#7D50AF", "#FD63AB", "#6FEB63", "#C9C9C9", "#8B4513"]
H4 = ["--", "xx", "+", "\\\\", "//", "..", "o"]
FIVE = ["SIB-MultiJoin", "SIB-Pipeline", "QFilter-Pipeline", "Roaring-Pipeline", "PRISM"]

lines("fig7_ot_geo.csv", FIVE, "Speedups over Merge-Pipeline (operator benchmark, native ordering)", "Speedup", "fig7_operator_benchmark.png")
bars("fig8a_tc_cells.csv", ["sib_s", "qfilter_s", "roaring_s", "prism_s"], ["SIB-tree", "QFilter", "Roaring", "PRISM"], C4[:4], H4[:4],
     "Speedup over Merge-Pipeline", "Triangle counting")
bars("fig8b_mc_cells.csv", ["sib_s", "qfilter_s", "roaring_s", "prism_s"], ["SIB-tree", "QFilter", "Roaring", "PRISM"], C4[:4], H4[:4],
     "Speedup over Merge-Pipeline", "Maximal clique enumeration (pivot rule 2)")
bars("fig9a_dm_cells.csv", ["roaring", "qfilter", "prism", "sibp", "sibm"], ["Roaring-Pipeline", "QFilter-Pipeline", "PRISM", "SIB-Pipeline", "SIB-MultiJoin"],
     [C4[0], C4[1], C4[2], C4[3], C4[4]], [H4[0], H4[1], H4[3], H4[4], H4[2]], "Speedup over Merge-Pipeline", "Dominance graph")
bars("fig9b_sm_cells.csv", ["roaring", "qfilter", "prism", "sibp", "sibm"], ["Roaring-Pipeline", "QFilter-Pipeline", "PRISM", "SIB-Pipeline", "SIB-MultiJoin"],
     [C4[0], C4[1], C4[2], C4[3], C4[4]], [H4[0], H4[1], H4[3], H4[4], H4[2]], "Speedup over Merge-Pipeline", "Subgraph matching")
ORDS = ["bfsr", "dfs", "hybrid", "slashburn", "mloggapa", "hbgp", "greedy"]
ORDL = ["BFSR", "DFS", "Hybrid", "SlashBurn", "MLOGGAPA", "HBGP", "Greedy"]
bars("fig10a_ord_tc_cells.csv", ORDS, ORDL, C4, H4, "Speedup over the native ordering", "Triangle counting under the orderings", figsize=(13, 4.5))
bars("fig10b_ord_dm_cells.csv", ORDS, ORDL, C4, H4, "Speedup over the native ordering", "Dominance graph under the orderings", figsize=(13, 4.5))
bars("fig11_size_cells.csv", ORDS, ORDL, C4, H4, "Index size relative to the native ordering", "Size of the SIB-tree index", figsize=(13, 4.5), log=False)
NATIVE = ["SIB-MultiJoin", "SIB-Pipeline", "PRISM", "Leapfrog Triejoin", "Probing", "SIMD pipeline (AVX2)", "SIMD pipeline (AVX-512)",
          "SIMD pipeline (scalar)", "Reduction tree (1 thread)", "Reduction tree (16 threads)"]
lines("figS1_native_geo.csv", NATIVE, "Speedups over Merge-Pipeline (native ordering): SIB-MultiJoin against the native multi-way methods", "Speedup",
      "figS1_native_methods.png")

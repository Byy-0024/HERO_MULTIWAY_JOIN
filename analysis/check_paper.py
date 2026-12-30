#!/usr/bin/env python3
"""check_paper.py - the numbers that paper_numbers.py computes from results/ against the cells that the
figures and tables of the paper were drawn from (results/paper/cells, results/paper/tables): the
repository then carries both the raw rows and the numbers of the paper, and this shows that the one
give the other. A cell has to be the same once rounded to the decimals of the paper.

  python3 analysis/check_paper.py [results directory] [output directory of paper_numbers.py]
"""
import csv
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
RES = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "results")
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "out")
CELLS = os.path.join(RES, "paper", "cells")


def read(path, delim=","):
    if not os.path.isfile(path):
        return None
    with open(path, newline="", encoding="utf-8") as f:
        rows = list(csv.reader(f, delimiter=delim))
    return rows


def compare(label, mine, paper, dec, key=(0,)):
    """two tables with a header: the cells of the columns of the paper's table, keyed by the key columns"""
    if mine is None or paper is None:
        print("   %-44s %s" % (label, "missing" if mine is None else "no table of the paper"))
        return 0, 0
    head_p, head_m = paper[0], mine[0]
    ki = [head_p.index(k) for k in key]
    idx_m = {tuple(r[j] for j in ki): r for r in mine[1:]}
    same, diff = 0, 0
    for r in paper[1:]:
        m = idx_m.get(tuple(r[j] for j in ki))
        for c in head_p:
            if c in ("graph", "name", "native_nodes", "workload", "query_mode", "method", "d"):
                continue
            if c not in head_m:
                continue
            a, b = m[head_m.index(c)] if m else "", r[head_p.index(c)]
            if a == "" or b == "":
                ok = a == ""
            else:
                ok = round(float(a), dec) == round(float(b), dec)
            same += ok
            diff += not ok
            if not ok and diff <= 5:
                print("      differs: %s %s: computed %s, paper %s" % ("/".join(r[j] for j in ki), c, a, b))
    print("   %-44s %4d cells the same%s" % (label, same, "" if not diff else ", %d DIFFER" % diff))
    return same, diff


def main():
    print("computed: %s\npaper:    %s" % (OUT, CELLS))
    total = diff = 0
    # the cells of the figure-cell CSVs of the paper against the tables of paper_numbers.py
    pairs = [
        ("tc_strict_cells.csv", "fig8a_tc_cells.csv", 4, ("graph",)),
        ("mc_strict_final_cells.csv", "fig8b_mc_cells.csv", 4, ("graph",)),
        ("dm_cells.csv", "fig9a_dm_cells.csv", 2, ("graph",)),
        ("sm_cells.csv", "fig9b_sm_cells.csv", 2, ("graph",)),
        ("ord_tc_cells_2h.csv", "fig10a_ord_tc_cells.csv", 2, ("graph",)),
        ("ord_dm_cells_2h.csv", "fig10b_ord_dm_cells.csv", 2, ("graph",)),
        ("ord_size_cells_full_2h.csv", "fig11_size_cells.csv", 3, ("graph",)),
    ]
    for paper, mine, dec, key in pairs:
        s, d = compare(paper, read(os.path.join(OUT, mine)), read(os.path.join(CELLS, paper)), dec, key)
        total += s + d
        diff += d
    # the native multi-way methods of the supplementary material: Fig. S1 and Table S3
    geo = read(os.path.join(OUT, "figS1_native_geo.csv"))
    pgeo = read(os.path.join(CELLS, "native_geo.csv"), "\t")
    if geo and pgeo:
        idx = {(r[0], r[1], r[2]): r[3] for r in geo[1:]}
        s = d = 0
        for r in pgeo[1:]:
            a, b = idx.get((r[0], r[1], r[2])), r[3]
            ok = a is not None and round(float(a), 4) == round(float(b), 4)
            s += ok
            d += not ok
        print("   %-44s %4d cells the same%s" % ("native_geo.csv / figS1_native_geo.csv", s, "" if not d else ", %d DIFFER" % d))
        total += s + d
        diff += d
    cells = read(os.path.join(OUT, "tableS3_native_cells.csv"))
    pcells = read(os.path.join(CELLS, "native_cells.csv"), "\t")
    if cells and pcells:
        idx = {(r[0], r[1], r[2], r[3]): r[4] for r in cells[1:]}
        s = d = 0
        for r in pcells[1:]:
            a, b = idx.get((r[0], r[1], r[2], r[3])), r[4]
            ok = a is not None and round(float(a), 4) == round(float(b), 4)
            s += ok
            d += not ok
        print("   %-44s %4d cells the same%s" % ("native_cells.csv / tableS3", s, "" if not d else ", %d DIFFER" % d))
        total += s + d
        diff += d
    # Table III: the reordering times; the cells hold the time in seconds, TO where there is none
    t = read(os.path.join(OUT, "table3_reorder_time.csv"))
    pt = read(os.path.join(CELLS, "ord_time_cells.csv"))
    if t and pt:
        idx = {tuple(r): None for r in []}
        rows = {r[0]: r[1:] for r in t[1:]}
        names = t[0][1:]
        s = d = 0
        for r in pt[1:]:
            gname = r[1]
            for c, v in zip(pt[0][2:], r[2:]):
                a = rows.get(c, [None] * len(names))[names.index(gname)]
                # the table shows one decimal, the cells four significant digits (3995 or 1.19e+04): the two have to agree
                # within the rounding of both
                def close(x, y):
                    return abs(x - y) <= 0.05 + 0.5 * 10 ** (math.floor(math.log10(y)) - 3) + 1e-9
                ok = (a == "TO" and (v == "" or float(v) > 7200)) or (a not in ("TO", "-", None) and v != "" and close(float(a), float(v)))
                s += ok
                d += not ok
                if not ok and d <= 5:
                    print("      differs: %s %s: computed %s, paper %s" % (gname, c, a, v))
        print("   %-44s %4d cells the same%s" % ("ord_time_cells.csv / table3", s, "" if not d else ", %d DIFFER" % d))
        total += s + d
        diff += d
    print("\n%d cells compared, %d differ" % (total, diff))
    return 1 if diff else 0


if __name__ == "__main__":
    sys.exit(main())

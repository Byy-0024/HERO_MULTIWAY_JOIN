#!/usr/bin/env bash
# experiments/run_ot.sh <HERO|ldbc> <graph> [ordering]
# The operator benchmark: Fig. 7 and Table II of the paper, and Fig. S1 with Tables S2-S4 of the
# supplementary material. Multi-way set intersection queries of every even length from 2 to 20 (the
# ten lengths of the paper), 10,000 queries per length and query mode (global: sets drawn from the
# whole graph; local: sets that share a vertex), every method timed five times on the CPUs of
# HERO_OT_CPUS; the analysis takes the best pass (us_min). The numbers of the paper are those of
# the native ordering (Fig. 7, Table II, and the supplementary material); Greedy2 was measured as
# well, so run both. The result is ot.csv in $HERO_OUT/ot/<graph>_<ordering>/ with
# one row per query mode, length and method. Rows are appended: remove the directory to run again.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# -ge 2 ] || { echo "usage: bash experiments/run_ot.sh <HERO|ldbc> <graph> [ordering=native]" >&2; exit 2; }
class="$1" graph="$2" ordering="${3:-native}"
need_program compare_ot
[ "$ordering" = native ] || need_ordering "$class" "$graph" "$ordering"
dir="$(graph_dir "$class" "$graph")"
out="$HERO_OUT/ot/${graph}_${ordering}"
mkdir -p "$out"
run "$out/run.log" compare_ot "$dir" "$ordering" "$out" --graph "$graph" --num 10000 --seed 0 \
    --dmin 2 --dmax 20 --dstep 2 --query global,local --reps 5 --modes C,S --lists --bitmaps \
    --threads 16 --cores "$HERO_OT_CPUS"
echo "rows: $(( $(wc -l < "$out/ot.csv") - 1 )) in $out/ot.csv"

#!/usr/bin/env bash
# experiments/run_dm.sh <HERO|ldbc> <graph> [methods]
# The dominance graph (Fig. 9 (a) of the paper): every vertex with its dominated neighbours, a
# multi-way intersection per vertex, under the native ordering, in the single-threaded mode S with
# two repetitions (one for the methods that take long). The bars of the figure are the rows
# sib_multijoin (SIB-MultiJoin), sib_pipeline (SIB-Pipeline), merge (Merge-Pipeline, the method the
# speedups are over), roaring_pipeline, qfilter_pipeline and prism_kway64_idx (PRISM, its lists read
# through its iterator). Every method is checked against the edges and the non-empty vertices that
# merge produces (status ok in dm.csv). The limit of a pass per graph is that of the paper. The
# result is dm.csv in $HERO_OUT/dm/<graph>/; rows are appended.
# Memory: the classes of QFilter hold the edge list twice, and graph500-25 needs about 400 GB.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# -ge 2 ] || { echo "usage: bash experiments/run_dm.sh <HERO|ldbc> <graph> [methods]" >&2; exit 2; }
class="$1" graph="$2"
methods="${3:-sib_multijoin,sib_pipeline,merge,prism_kway64_idx,roaring_pipeline,qfilter_pipeline}"
case "$graph" in
    graph500-25) timeout=21600 ;;
    datagen-8_0-fb|datagen-8_5-fb|graph500-22|graph500-23) timeout=10800 ;;
    *) timeout=1800 ;;
esac
need_program compare_dm
dir="$(graph_dir "$class" "$graph")"
out="$HERO_OUT/dm/$graph"
mkdir -p "$out"
run "$out/run.log" compare_dm "$dir" native "$out" --graph "$graph" --methods "$methods" \
    --reps 2 --reps-slow 1 --timeout "$timeout" --modes S
tail -n +2 "$out/dm.csv" | cut -d, -f3,6,7,13 | sed 's/^/   /'

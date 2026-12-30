#!/usr/bin/env bash
# experiments/run_sm.sh <HERO|ldbc> <graph> [queries]
# Subgraph matching (Fig. 9 (b) of the paper) under the native ordering: the query graphs q3 to q6
# (the files of data/sg_queries, as the paper used them), every method on every
# query twice, in the single-threaded mode S, with the limit of the paper of 10,000,000 matches per
# query and method. The bars of the figure are, per graph, the geometric mean over the four queries
# of the speedups of sib_multijoin (SIB-MultiJoin), sib_pipeline (SIB-Pipeline), merge
# (Merge-Pipeline), roaring_pipeline, qfilter_pipeline and prism_kway (PRISM) over merge. The
# matches of every method are compared with those of the first method on every query with fewer
# matches than the limit (bad = 0 in sm.csv). The query graphs are looked for in
# $HERO_DATA/sg_queries. The result is sm.csv in $HERO_OUT/sm/<graph>/; rows are appended.
# HERO_SM_METHODS replaces the list of methods (a build without PRISM cannot run prism_kway).
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# -ge 2 ] || { echo "usage: bash experiments/run_sm.sh <HERO|ldbc> <graph> [queries=3,4,5,6]" >&2; exit 2; }
class="$1" graph="$2" queries="${3:-3,4,5,6}"
methods="${HERO_SM_METHODS:-sib_multijoin,merge,sib_pipeline,roaring_pipeline,qfilter_pipeline,roaring_pipeline_scratch,qfilter_pipeline_scratch,prism_kway}"
need_program compare_sm
dir="$(graph_dir "$class" "$graph")"
queries_dir="$HERO_DATA/sg_queries"
[ -s "$queries_dir/q3_csr_vlist.bin" ] || { echo "no query graphs in $queries_dir: cp data/sg_queries/*.bin $queries_dir" >&2; exit 1; }
out="$HERO_OUT/sm/$graph"
mkdir -p "$out"
run "$out/run.log" compare_sm "$dir" native "$queries_dir" "$out" --graph "$graph" --queries "$queries" \
    --reps 2 --timeout 3600 --methods "$methods" --modes S
echo "rows: $(( $(wc -l < "$out/sm.csv") - 1 )); not ok: $(tail -n +2 "$out/sm.csv" | awk -F, '$11 != "ok"' | wc -l)"

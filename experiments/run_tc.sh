#!/usr/bin/env bash
# experiments/run_tc.sh <HERO|ldbc> <graph> [method]
# Triangle counting with one method (Fig. 8 (a) of the paper): merge (Merge-Pipeline), sib (the
# SIB-tree as the code of the conference version has it), sib_fixed (the SIB-tree of the paper: the
# loop of sib with the empty first node of every list left out), qfilter, roaring and prism (the
# single-threaded mode, S, is the one of the figure). One process per method, on the CPUs of
# HERO_CPUS, as in the paper: the count of every method is compared with the count of merge in
# analysis/. The passes and the limit of a pass per graph are those of the paper (reps_of and
# timeout_of in env.sh). Without a method, the methods of the figure run one after another;
# sib_fixed, the check of sib, runs on the graphs where it ran in the paper. The result is tc.csv in
# $HERO_OUT/tc/<graph>/<method>/.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# -ge 2 ] || { echo "usage: bash experiments/run_tc.sh <HERO|ldbc> <graph> [method]" >&2; exit 2; }
class="$1" graph="$2"
need_program compare_tc
dir="$(graph_dir "$class" "$graph")"
case "$graph" in
    datagen-8_0-fb|datagen-8_5-fb|graph500-22|graph500-23) methods="merge sib qfilter roaring prism" ;;
    graph500-25) methods="merge sib_fixed qfilter roaring prism" ;;
    *) methods="merge sib sib_fixed qfilter roaring prism" ;;
esac
[ $# -ge 3 ] && methods="${3//,/ }"
for m in $methods; do
    out="$HERO_OUT/tc/$graph/$m"
    mkdir -p "$out"
    run "$out/run.log" compare_tc "$dir" native "$out" --graph "$graph" --modes C,S \
        --reps "$(reps_of "$graph")" --cores "$HERO_CPUS" --timeout "$(timeout_of "$graph")" --only "$m"
    tail -n +2 "$out/tc.csv" | cut -d, -f3,5,6,8,11,12,13 | sed 's/^/   /'
done

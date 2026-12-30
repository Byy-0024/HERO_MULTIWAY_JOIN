#!/usr/bin/env bash
# experiments/run_ord.sh <HERO|ldbc> <graph> [ordering] [task]
# The downstream tasks under a graph ordering (Fig. 10 of the paper): triangle counting with the
# SIB-tree of the paper (tc: the row sib_fixed of compare_tc) and the dominance graph with
# SIB-MultiJoin (dm: the row sib_multijoin of compare_dm), relative to the native ordering, which
# run_tc.sh and run_dm.sh have measured. The orderings of the paper are Greedy2 (greedy), HBGP and
# bfsr dfs hybrid slashburn mloggapa, made by experiments/run_orderings.sh; those that take more
# than two hours have no file and no bar. Without an ordering, all of them run; without a task,
# both. Passes per graph as in the paper (three where a pass is short, one where it is long).
# The results are $HERO_OUT/ord/tc/<ordering>/tc.csv and $HERO_OUT/ord/dm/<ordering>/dm.csv.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# -ge 2 ] || { echo "usage: bash experiments/run_ord.sh <HERO|ldbc> <graph> [ordering] [tc|dm]" >&2; exit 2; }
class="$1" graph="$2"
orderings="${3:-Greedy2 HBGP bfsr dfs hybrid slashburn mloggapa}"
tasks="${4:-tc dm}"
dir="$(graph_dir "$class" "$graph")"
case "$graph" in
    datagen-8_0-fb|datagen-8_5-fb|graph500-22|graph500-23|graph500-25) tc_reps=1 dm_reps=1; tc_timeout=14400; dm_timeout=3600 ;;
    *) tc_reps=3 dm_reps=2; tc_timeout=7200; dm_timeout=1800 ;;
esac
for o in $orderings; do
    [ -s "$dir/$o/origin2new.txt" ] || { echo "   $graph $o: no ordering file, left out"; continue; }
    for t in $tasks; do
        out="$HERO_OUT/ord/$t/$graph/$o"
        mkdir -p "$out"
        case "$t" in
            tc) need_program compare_tc
                run "$out/run.log" compare_tc "$dir" "$o" "$out" --graph "$graph" --modes C,S \
                    --reps "$tc_reps" --cores "$HERO_CPUS" --timeout "$tc_timeout" --only sib_fixed ;;
            dm) need_program compare_dm
                run "$out/run.log" compare_dm "$dir" "$o" "$out" --graph "$graph" --methods sib_multijoin \
                    --reps "$dm_reps" --reps-slow 1 --timeout "$dm_timeout" --modes S ;;
        esac
    done
done

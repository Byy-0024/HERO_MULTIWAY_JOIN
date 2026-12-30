#!/usr/bin/env bash
# experiments/run_breakdown.sh <HERO|ldbc> <graph>
# Where SIB-Pipeline spends its time (Section S2-A of the supplementary material): the operator
# benchmark under the native ordering with --breakdown, which adds SIB-Pipeline as the code of the
# conference version has it (flat), as the paper describes it (the intermediate result indexed
# again before every further step: keep) and without its allocations (scratch), with every step of
# a query timed and the SIB-tree nodes counted that the steps read. The breakdown of the paper is
# over the global queries; local queries are measured as well. The result is ot.csv, with the
# rows of the breakdown methods, and visits.csv, with the nodes the steps read, in
# $HERO_OUT/breakdown/<graph>/.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# -ge 2 ] || { echo "usage: bash experiments/run_breakdown.sh <HERO|ldbc> <graph>" >&2; exit 2; }
class="$1" graph="$2"
need_program compare_ot
dir="$(graph_dir "$class" "$graph")"
out="$HERO_OUT/breakdown/$graph"
mkdir -p "$out"
run "$out/run.log" compare_ot "$dir" native "$out" --graph "$graph" --num 10000 --seed 0 \
    --dmin 2 --dmax 20 --dstep 2 --query global,local --reps 5 --modes S --breakdown \
    --threads "$HERO_OT_CPUS"
echo "rows: $(( $(wc -l < "$out/ot.csv") - 1 )) in $out/ot.csv"

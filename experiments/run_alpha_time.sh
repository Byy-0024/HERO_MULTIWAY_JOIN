#!/usr/bin/env bash
# experiments/run_alpha_time.sh <HERO|ldbc> <graph> [alpha values]
# The sensitivity to alpha (Section S2-D of the supplementary material), second part: triangle
# counting with the SIB-tree of the paper (the row sib_fixed of compare_tc, three passes) and the
# dominance graph with SIB-MultiJoin (the row sib_multijoin of compare_dm, two passes) under the
# native ordering and under the Greedy ordering for each value of alpha, on the four graphs of the
# paper (sc-TSOPF, ego-gplus, web-Google, as-skitter), after run_alpha.sh has made the orderings.
# The results are $HERO_OUT/alpha_time/tc/<graph>_<ordering>/tc.csv and .../dm/<graph>_<ordering>/dm.csv.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# -ge 2 ] || { echo "usage: bash experiments/run_alpha_time.sh <HERO|ldbc> <graph> [alpha values]" >&2; exit 2; }
class="$1" graph="$2"
alphas="${3:-0.1 0.25 0.5 1 2}"
need_program compare_tc
need_program compare_dm
dir="$(graph_dir "$class" "$graph")"
for o in native $(for a in $alphas; do echo "Greedy2_a$a"; done); do
    [ "$o" = native ] || need_ordering "$class" "$graph" "$o"
    out="$HERO_OUT/alpha_time/tc/${graph}_${o}"; mkdir -p "$out"
    run "$out/run.log" compare_tc "$dir" "$o" "$out" --graph "$graph" --modes S --reps 3 \
        --cores "$HERO_CPUS" --timeout 1200 --only sib_fixed
    out="$HERO_OUT/alpha_time/dm/${graph}_${o}"; mkdir -p "$out"
    run "$out/run.log" compare_dm "$dir" "$o" "$out" --graph "$graph" --methods sib_multijoin \
        --reps 2 --reps-slow 1 --timeout 1800 --modes S
done

#!/usr/bin/env bash
# experiments/run_alpha.sh <HERO|ldbc> <graph> [alpha values]
# The sensitivity to alpha (Section S2-D of the supplementary material), first part: the Greedy
# ordering with alpha in {0.1, 0.25, 0.5, 1, 2} and the size of the SIB-tree index under it. Each
# ordering is written to <graph directory>/Greedy2_a<alpha>/origin2new.txt by reorder of src/, whose
# log holds the number of nodes before and after the reordering. The result is a line per graph and
# value in $HERO_OUT/alpha/nodes.txt: graph, alpha, seconds of the reordering, nodes under the
# native ordering, nodes under the ordering. The second part, the running time of TC and DM under
# these orderings on four graphs, is run_alpha_time.sh.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# -ge 2 ] || { echo "usage: bash experiments/run_alpha.sh <HERO|ldbc> <graph> [alpha values]" >&2; exit 2; }
class="$1" graph="$2"
alphas="${3:-0.1 0.25 0.5 1 2}"
need_program reorder
dir="$(graph_dir "$class" "$graph")"
out="$HERO_OUT/alpha"
mkdir -p "$out/logs"
res="$out/nodes.txt"
[ -s "$res" ] || printf "graph\talpha\tseconds\tnodes_native\tnodes_alpha\n" > "$res"
for a in $alphas; do
    name="Greedy2_a$a"
    if awk -F'\t' -v g="$graph" -v a="$a" '$1 == g && $2 == a {f = 1} END {exit !f}' "$res"; then
        echo "   $graph alpha=$a: has a result"; continue
    fi
    mkdir -p "$dir/$name"
    log="$out/logs/${graph}_a$a.log"
    echo "$(date '+%F %T') greedy with alpha=$a on $graph"
    "$HERO_BIN/reorder" "$dir" "$dir/$name/origin2new.txt" "$a" > "$log" 2>&1 || { tail -n 3 "$log"; exit 1; }
    read -r n0 n1 <<< "$(grep -oE 'node num: [0-9]+' "$log" | awk '{print $3}' | tr '\n' ' ')"
    ms=$(grep -oE 'Greedy Reordering: [0-9.]+' "$log" | grep -oE '[0-9.]+$')
    printf "%s\t%s\t%s\t%s\t%s\n" "$graph" "$a" "$(awk -v m="$ms" 'BEGIN {printf "%.3f", m / 1000}')" "$n0" "$n1" >> "$res"
    echo "   $graph alpha=$a: nodes $n0 -> $n1"
done
echo "results in $res"

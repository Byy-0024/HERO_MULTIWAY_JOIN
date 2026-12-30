#!/usr/bin/env bash
# experiments/run_size.sh <HERO|ldbc> <graph> [orderings]
# The size of the SIB-tree index under the graph orderings (Fig. 11 of the paper): the number of
# nodes of the forest on the graph in each ordering, by index_size of ordering/, relative to the
# native ordering. An ordering whose file is missing (a reordering that did not finish) is left
# out. The result is a line per graph and ordering in $HERO_OUT/size/nodes.tsv: graph, ordering,
# nodes. Without orderings, the native ordering and the seven of the paper are taken.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# -ge 2 ] || { echo "usage: bash experiments/run_size.sh <HERO|ldbc> <graph> [orderings]" >&2; exit 2; }
class="$1" graph="$2"
orderings="${3:-native greedy hbgp bfsr dfs hybrid slashburn mloggapa}"
need_program index_size
dir="$(graph_dir "$class" "$graph")"
out="$HERO_OUT/size"
mkdir -p "$out/logs"
res="$out/nodes.tsv"
[ -s "$res" ] || printf "graph\tordering\tnodes\n" > "$res"
for o in $orderings; do
    name="$o"; [ "$o" = greedy ] && name=Greedy2; [ "$o" = hbgp ] && name=HBGP
    if awk -F'\t' -v g="$graph" -v o="$o" '$1 == g && $2 == o {f = 1} END {exit !f}' "$res"; then
        echo "   $graph $o: has a result"; continue
    fi
    [ "$o" = native ] || [ -s "$dir/$name/origin2new.txt" ] || { echo "   $graph $o: no ordering file, left out"; continue; }
    echo "$(date '+%F %T') index size of $graph under $o"
    pinned index_size "$dir" "$name" > "$out/logs/${graph}_${o}.log" 2>&1 || { tail -n 3 "$out/logs/${graph}_${o}.log"; exit 1; }
    nodes=$(grep -oE 'SIB-Tree node num: [0-9]+' "$out/logs/${graph}_${o}.log" | tail -n 1 | awk '{print $4}')
    [ -n "$nodes" ] || { echo "no node count in $out/logs/${graph}_${o}.log"; exit 1; }
    printf "%s\t%s\t%s\n" "$graph" "$o" "$nodes" >> "$res"
    echo "   $graph $o: $nodes nodes"
done
echo "results in $res"

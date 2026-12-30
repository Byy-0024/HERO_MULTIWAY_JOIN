#!/usr/bin/env bash
# experiments/prepare.sh <HERO|ldbc> <graph> [edge list file]
# A graph as the experiments need it: the adjacency files (origin/), made by preprocess of src/ from
# the edge list of its source with the ids of the file (the native ordering), and the Greedy ordering
# of the paper (Greedy2/, alpha = 0.5), made by reorder of src/. The edge list is looked for in the
# directory of the graph under the name that data/README.md gives unless it is given here.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# -ge 2 ] || { echo "usage: bash experiments/prepare.sh <HERO|ldbc> <graph> [edge list file]" >&2; exit 2; }
class="$1" graph="$2"
need_program preprocess
need_program reorder
dir="$HERO_DATA/$class/$graph"
[ -d "$dir" ] || { echo "no directory $dir: see data/README.md" >&2; exit 1; }
if [ ! -s "$dir/origin/csr_elist.bin" ]; then
    edges="${3:-$dir/$(raw_of "$graph")}"
    [ -f "$edges" ] && [ -s "$edges" ] || { echo "no edge list at $edges: give it as the third argument" >&2; exit 1; }
    bash "$HERE/../scripts/preprocess.sh" "$dir" "$edges" 0
    [ -s "$dir/origin/csr_elist.bin" ] || { echo "preprocess wrote an empty graph: is $edges the edge list?" >&2; exit 1; }
fi
if [ ! -s "$dir/Greedy2/origin2new.txt" ]; then
    bash "$HERE/../scripts/reorder.sh" "$class" "$graph"
    [ -s "$dir/Greedy2/origin2new.txt" ] || { echo "reorder wrote no ordering for $graph" >&2; exit 1; }
fi
echo "$graph is ready in $dir (origin/, Greedy2/)"

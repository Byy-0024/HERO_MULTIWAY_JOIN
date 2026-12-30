#!/usr/bin/env bash
# scripts/reorder.sh <HERO|ldbc> <graph> [name of the ordering: Greedy2] [alpha: 0.5]
# The Greedy ordering of the paper, written to <graph directory>/<name>/origin2new.txt, which the
# programs read when <name> is given as the ordering. The log holds the number of SIB-tree nodes
# before and after the reordering, which is the size of the index under the two orderings.
# alpha is the weight of the second term of the score (Section VI-D); the orderings of the paper
# were made with the default, 0.5.
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# = 2 ] || [ $# = 3 ] || [ $# = 4 ] || { echo "usage: reorder.sh <HERO|ldbc> <graph> [ordering name] [alpha]" >&2; exit 2; }
CLASS=$1; GRAPH=$2; NAME=${3:-Greedy2}; ALPHA=${4:-0.5}
DIR="$(graph_dir "$CLASS" "$GRAPH")"
need_program reorder
mkdir -p "$HERO_OUT/reorder/$CLASS/$NAME" "$DIR/$NAME"
"$HERO_BIN/reorder" "$DIR" "$DIR/$NAME/origin2new.txt" "$ALPHA" > "$HERO_OUT/reorder/$CLASS/$NAME/$GRAPH.log"
grep -E "node num|Reordering" "$HERO_OUT/reorder/$CLASS/$NAME/$GRAPH.log"

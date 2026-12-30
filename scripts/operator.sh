#!/usr/bin/env bash
# scripts/operator.sh <HERO|ldbc> <graph> [ordering: native] [query lengths: "2 4 6 ... 20"] [number of queries: 10000]
# The operator test with Merge-Pipeline, SIB-Pipeline and SIB-MultiJoin (main ot): for every query
# length d, 10000 queries of d vertices sampled from the whole graph with probability proportional
# to the degree, seed 0.
# The logs go to $HERO_OUT/ot/<class>/<graph>/<d>.log.
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# = 1 ] && { echo "usage: operator.sh <HERO|ldbc> <graph> [ordering] [\"query lengths\"] [number of queries]" >&2; exit 2; }
CLASS=$1; GRAPH=$2; ORDERING=${3:-native}; QUERY_LENS=${4:-"2 4 6 8 10 12 14 16 18 20"}; QUERY_NUM=${5:-10000}
RANDOM_SEED=0
DIR="$(graph_dir "$CLASS" "$GRAPH")"
need_program main
mkdir -p "$HERO_OUT/ot/$CLASS/$ORDERING/$GRAPH"
for L in $QUERY_LENS; do
    "$HERO_BIN/main" ot "$DIR" "$ORDERING" "$L" "$QUERY_NUM" "$RANDOM_SEED" > "$HERO_OUT/ot/$CLASS/$ORDERING/$GRAPH/$L.log"
done

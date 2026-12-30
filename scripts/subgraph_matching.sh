#!/usr/bin/env bash
# scripts/subgraph_matching.sh <HERO|ldbc> <graph> <query id: 3..6> <ordering>
# Subgraph matching with Merge-Pipeline, SIB-Pipeline and SIB-MultiJoin (main sm), with the query
# graph q<id> of $HERO_DATA/sg_queries (data/sg_queries holds the files of the paper;
# scripts/make_sm_queries.py writes those of src/preprocess.cpp). The matches are counted up to
# SM_RES_SIZE of src/graph.hpp, 1e7.
# The log goes to $HERO_OUT/sm/<class>/<ordering>/<graph>_<id>.log.
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# = 4 ] || { echo "usage: subgraph_matching.sh <HERO|ldbc> <graph> <query id> <ordering>" >&2; exit 2; }
DIR="$(graph_dir "$1" "$2")"
[ -f "$HERO_DATA/sg_queries/q$3_csr_vlist.bin" ] || { echo "no query graph q$3 in $HERO_DATA/sg_queries: cp data/sg_queries/*.bin there" >&2; exit 1; }
need_program main
mkdir -p "$HERO_OUT/sm/$1/$4"
"$HERO_BIN/main" sm "$DIR" "$4" "$HERO_DATA/sg_queries/q$3_" > "$HERO_OUT/sm/$1/$4/$2_$3.log"

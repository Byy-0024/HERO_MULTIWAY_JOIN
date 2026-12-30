#!/usr/bin/env bash
# scripts/dominance.sh <HERO|ldbc> <graph> <ordering>
# The dominance graph construction with Merge-Pipeline, SIB-Pipeline and SIB-MultiJoin (main
# dominance). The log goes to $HERO_OUT/dominance/<class>/<ordering>/<graph>.log.
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# = 3 ] || { echo "usage: dominance.sh <HERO|ldbc> <graph> <ordering>" >&2; exit 2; }
DIR="$(graph_dir "$1" "$2")"
need_program main
mkdir -p "$HERO_OUT/dominance/$1/$3"
"$HERO_BIN/main" dominance "$DIR" "$3" > "$HERO_OUT/dominance/$1/$3/$2.log"

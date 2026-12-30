#!/usr/bin/env bash
# scripts/mc.sh <HERO|ldbc> <graph> <ordering>
# Maximal clique enumeration with Merge-Pipeline, SIB-Pipeline and SIB-MultiJoin (main mc).
# The log goes to $HERO_OUT/mc/<class>/<ordering>/<graph>.log.
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# = 3 ] || { echo "usage: mc.sh <HERO|ldbc> <graph> <ordering>" >&2; exit 2; }
DIR="$(graph_dir "$1" "$2")"
need_program main
mkdir -p "$HERO_OUT/mc/$1/$3"
"$HERO_BIN/main" mc "$DIR" "$3" > "$HERO_OUT/mc/$1/$3/$2.log"

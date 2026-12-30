#!/usr/bin/env bash
# scripts/tc.sh <HERO|ldbc> <graph> <ordering>
# Triangle counting with Merge-Pipeline, SIB-Pipeline and SIB-MultiJoin, the three in one process
# (main tc). The ordering is native or the name of a directory that holds origin2new.txt.
# The log goes to $HERO_OUT/tc/<class>/<ordering>/<graph>.log.
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# = 3 ] || { echo "usage: tc.sh <HERO|ldbc> <graph> <ordering>" >&2; exit 2; }
DIR="$(graph_dir "$1" "$2")"
need_program main
mkdir -p "$HERO_OUT/tc/$1/$3"
"$HERO_BIN/main" tc "$DIR" "$3" > "$HERO_OUT/tc/$1/$3/$2.log"

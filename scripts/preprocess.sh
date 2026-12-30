#!/usr/bin/env bash
# scripts/preprocess.sh <graph directory> <edge list file> <vertex_rehash 0|1>
# An edge list becomes the CSR files that all programs read: <graph directory>/origin/csr_vlist.bin
# and csr_elist.bin. Lines that start with # or % are skipped; a line is "u v", separated by a blank
# or a tab (a third column, a weight, is ignored). Self-loops are dropped, every edge becomes
# undirected, duplicates are removed, and the neighbours of a vertex are sorted.
#   vertex_rehash 0   the ids of the file are kept (0-based ids; ids from 1 on are shifted by one
#                     unless a 0 appears), so isolated vertices and gaps count: this is how the
#                     graphs of the paper were converted
#   vertex_rehash 1   the vertices are numbered 0, 1, 2, ... in the order in which they appear
# The files of the paper's graphs are listed in data/README.md.
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# = 3 ] || { echo "usage: preprocess.sh <graph directory> <edge list file> <vertex_rehash 0|1>" >&2; exit 2; }
GRAPHDIR="$(cd "$1" && pwd)"; GRAPHFILE="$(readlink -f "$2")"; REHASH="$3"
[ -f "$GRAPHFILE" ] && [ -s "$GRAPHFILE" ] || { echo "no edge list at $2" >&2; exit 1; }
need_program preprocess
mkdir -p "$GRAPHDIR/origin"
# The program opens graphdir + graphfile as one string, so the edge list is given relative to the graph directory.
"$HERO_BIN/preprocess" "$GRAPHDIR/" "$(realpath --relative-to="$GRAPHDIR" "$GRAPHFILE")" "$REHASH"
ls -la "$GRAPHDIR/origin"

#!/usr/bin/env bash
# Builds test/dm_sequence.cpp against build/libhero.a (so build.sh has to have run)
# and runs it on one graph.
#   bash test/build_dm_sequence.sh <graphdir> <ordering> [rounds]
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
"${CXX:-g++}" -std=c++23 -O3 -march=native \
    -I "$HERE/src" -I "$HERE/../src" \
    "$HERE/test/dm_sequence.cpp" "$HERE/src/hero_iface.cpp" -o "$HERE/../build/dm_sequence" \
    "$HERE/../build/libhero.a" -lpthread
"$HERE/../build/dm_sequence" "$@"

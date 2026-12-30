#!/usr/bin/env bash
# Builds test/count_alloc.cpp against build/libhero.a (so build.sh has to have run)
# and runs it on one graph.
#   bash test/build_count_alloc.sh <graphdir> <ordering>
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
"${CXX:-g++}" -std=c++23 -O3 -march=native \
    -I "$HERE/src" -I "$HERE/../src" \
    "$HERE/test/count_alloc.cpp" "$HERE/src/hero_iface.cpp" -o "$HERE/../build/count_alloc" \
    "$HERE/../build/libhero.a" -lpthread
"$HERE/../build/count_alloc" "$@"

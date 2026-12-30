#!/usr/bin/env bash
# Builds test/large_d.cpp against build/libhero.a (so build.sh has to have run)
# and runs it on one graph.
#   bash test/build_large_d.sh <graphdir> <ordering> [how many vertices]
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
"${CXX:-g++}" -std=c++23 -O3 -march=native \
    -I "$HERE/src" -I "$HERE/../src" \
    "$HERE/test/large_d.cpp" "$HERE/src/hero_iface.cpp" -o "$HERE/../build/large_d" \
    "$HERE/../build/libhero.a" -lpthread
"$HERE/../build/large_d" "$@"

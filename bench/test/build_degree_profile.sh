#!/usr/bin/env bash
# Builds test/degree_profile.cpp against build/libhero.a (so build.sh has to have
# run) and runs it on the graphs given.
#   bash test/build_degree_profile.sh <graphdir> [<graphdir> ...]
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
"${CXX:-g++}" -std=c++23 -O3 -march=native \
    -I "$HERE/src" -I "$HERE/../src" \
    "$HERE/test/degree_profile.cpp" "$HERE/src/hero_iface.cpp" -o "$HERE/../build/degree_profile" \
    "$HERE/../build/libhero.a" -lpthread
"$HERE/../build/degree_profile" "$@"

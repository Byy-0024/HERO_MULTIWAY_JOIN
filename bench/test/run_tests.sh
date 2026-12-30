#!/usr/bin/env bash
# Builds and runs the tests of bench/ that need neither PRISM nor a graph of the paper:
#   test/build_stub.sh      compare_ot end to end against stand-ins for the interfaces of HERO and PRISM
#   test/build_sm_stub.sh   compare_sm end to end the same way, on a small graph
#   test/list_baselines_test.cpp   the intersections over sorted arrays against std::set_intersection
#   test/sm_engine_test.cpp        the search of subgraph matching against brute force
#   bash test/run_tests.sh [--asan] [--avx512]
# --avx512 adds the AVX-512 kernels on a machine that has AVX-512 (they are left out otherwise).
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${OUT:-$HERE/../build/tests}"
mkdir -p "$OUT"
CXX="${CXX:-g++}"
AVX512=0
for a in "$@"; do [ "$a" = "--avx512" ] && AVX512=1; done
if [ "$AVX512" = 0 ] && grep -q -w avx512f /proc/cpuinfo 2>/dev/null; then AVX512=1; fi

echo "== compare_ot against the stand-ins"
if [ "$AVX512" = 1 ]; then bash "$HERE/test/build_stub.sh" --avx512 "$@"; else bash "$HERE/test/build_stub.sh" "$@"; fi

echo "== compare_sm against the stand-ins"
bash "$HERE/test/build_sm_stub.sh" "$@"

echo "== the intersections over sorted arrays"
SAN=""
for a in "$@"; do [ "$a" = "--asan" ] && SAN="-fsanitize=address,undefined"; done
VARIANT=(-DNO_AVX512)
[ "$AVX512" = 1 ] && VARIANT=(src/smis_avx512.cpp)
"$CXX" -std=c++17 -O2 -march=native -fopenmp $SAN -I "$HERE/../third_party" -I "$HERE/../third_party/smis" -I "$HERE/src" \
    "$HERE/test/list_baselines_test.cpp" "$HERE/src/list_baselines.cpp" "$HERE/src/smis_iface.cpp" \
    "$HERE/src/smis_avx2.cpp" "$HERE/src/smis_scalar.cpp" "${VARIANT[@]}" -o "$OUT/lb_test" || { echo "build failed"; exit 1; }
if [ "$AVX512" = 1 ]; then "$OUT/lb_test" avx512; else "$OUT/lb_test"; fi
echo "rc=$?"

echo "== the search of subgraph matching against brute force"
"$CXX" -std=c++17 -O2 $SAN -Wall -Wextra -I "$HERE/src" "$HERE/test/sm_engine_test.cpp" "$HERE/src/sm_engine.cpp" -o "$OUT/sm_engine_test" || { echo "build failed"; exit 1; }
"$OUT/sm_engine_test"
echo "rc=$?"

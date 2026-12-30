#!/usr/bin/env bash
# Builds and runs compare_ot on a machine that has neither HERO nor PRISM, with
# stand-ins for both (test/compare_ot_stubs.cpp). Every method must then agree with the
# merge pipeline on every query, which is what this checks. The Roaring and QFilter baselines
# are real here: src/bitmap_iface.cpp and, from ../third_party, CRoaring and the kernels of
# QFilter. AVX-512 kernels are left out unless the machine has AVX-512, see `--avx512`.
#   bash test/build_stub.sh [--avx512] [--asan]
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${OUT:-$HOME/.cache/hero_multiway_join}"
mkdir -p "$OUT"
VARIANT=()
if [ "${1:-}" = "--avx512" ]; then
  VARIANT=(src/smis_avx512.cpp)
else
  VARIANT=(-DNO_AVX512)
fi
SAN=""
if [ "${2:-}" = "--asan" ] || [ "${1:-}" = "--asan" ]; then
  SAN="-fsanitize=address,undefined"
fi

GSI="$HERE/../third_party/GraphSetIntersection/src"
g++ -std=c++23 -O2 -g -march=native -fopenmp $SAN -Wall -Wextra -Wno-unused-result -Wno-narrowing \
    -I "$HERE/../third_party" -I "$HERE/../third_party/smis" -I "$HERE/src" -isystem "$GSI" \
    "$HERE/src/compare_ot.cpp" "$HERE/src/list_baselines.cpp" "$HERE/src/smis_iface.cpp" \
    "$HERE/src/smis_avx2.cpp" "$HERE/src/smis_scalar.cpp" "${VARIANT[@]}" \
    "$HERE/src/bitmap_iface.cpp" \
    -x c++ "$GSI/roaring/roaring.c" -x c++ "$GSI/intersection_algos.cpp" "$GSI/set_operation.cpp" "$GSI/util.cpp" \
    "$HERE/test/compare_ot_stubs.cpp" -o "$OUT/compare_ot_stub" 2>&1 \
  | grep -v -E "third_party/smis|^\s*\||^\s*[0-9]+ \||In file included|from .*third_party|In member function|In function|instantiated from" \
  || true
[ -x "$OUT/compare_ot_stub" ] || { echo "build failed"; exit 1; }

RUN="$OUT/run"
rm -rf "$RUN" && mkdir -p "$RUN"
"$OUT/compare_ot_stub" stub-3000-8 native "$RUN" --graph stub --num 3000 --reps 3 --ds 2,3,8,20 \
    --query global,local --modes S --lists --bitmaps --breakdown --threads 4 --cores 0-3 > "$RUN/log.txt" 2>&1
rc=$?
echo "run rc=$rc"
grep -E "MISMATCH|ERROR|runtime error" "$RUN/log.txt" | head -8
echo "rows with a mismatch: $(awk -F, 'NR > 1 && ($15 != 0) {c++} END {print c + 0}' "$RUN/ot.csv") of $(( $(wc -l < "$RUN/ot.csv") - 1 ))"
echo "methods: $(awk -F, 'NR > 1 {print $6}' "$RUN/ot.csv" | sort -u | tr '\n' ' ')"
echo "step rows: $(awk -F, 'NR > 1 && $6 ~ /_phases:/' "$RUN/ot.csv" | wc -l), visits rows: $(( $(wc -l < "$RUN/visits.csv") - 1 ))"
grep -E "^steps|^nodes" "$RUN/log.txt" | head -n 2 | cut -c1-300
grep -E "^stub (global|local) d= 8 " "$RUN/log.txt" | cut -c1-600

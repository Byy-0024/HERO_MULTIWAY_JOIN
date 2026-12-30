#!/usr/bin/env bash
# Builds and runs compare_sm on a machine that has neither HERO nor PRISM, with
# stand-ins for both (test/compare_sm_stubs.cpp), on a small graph and on query graphs
# that this script writes. The stand-ins keep sorted lists, so every method has to agree
# with the others and with the stand-ins for HERO's own functions. Two queries are
# there for the paths around that: q7 ends in a vertex with one neighbour, where the
# HERO functions read past the end of their join sequences, so the check has to
# report a disagreement; q8 is not connected and has to be skipped.
#   bash test/build_sm_stub.sh [--asan]
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${OUT:-$HOME/.cache/hero_multiway_join}"
mkdir -p "$OUT"
SAN=""
[ "${1:-}" = "--asan" ] && SAN="-fsanitize=address,undefined"

# The bitmap baselines are linked for real: src/bitmap_iface.cpp, src/gsi_sm.cpp and, from
# ../third_party, CRoaring, the kernels of QFilter and its two subgraph matching classes.
GSI="$HERE/../third_party/GraphSetIntersection/src"
g++ -std=c++23 -O2 -g -march=native $SAN -Wall -Wextra -Wno-unused-result -Wno-narrowing -I "$HERE/src" -isystem "$GSI" \
    "$HERE/src/compare_sm.cpp" "$HERE/src/sm_engine.cpp" "$HERE/src/bitmap_iface.cpp" "$HERE/src/gsi_sm.cpp" \
    "$GSI/org_subgraph_match.cpp" "$GSI/bitpack_subgraph_match.cpp" "$GSI/roaring_subgraph_match.cpp" \
    -x c++ "$GSI/roaring/roaring.c" -x c++ "$GSI/intersection_algos.cpp" "$GSI/set_operation.cpp" "$GSI/util.cpp" \
    "$HERE/test/compare_sm_stubs.cpp" -o "$OUT/compare_sm_stub" || { echo "build failed"; exit 1; }

RUN="$OUT/run_sm"
rm -rf "$RUN" && mkdir -p "$RUN/graphs/stub-80-3/origin" "$RUN/queries" "$RUN/out"
touch "$RUN/graphs/stub-80-3/origin/csr_elist.bin"

# write_query <id> <vertices> <edges, as a-b>: the query files as the paper's are, int32 little-endian
write_query() {
    python3 - "$RUN/queries" "$1" "$2" "$3" <<'EOF'
import struct, sys
root, qid, k, edges = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4].split()
adj = [[] for _ in range(k)]
for e in edges:
    a, b = map(int, e.split('-'))
    adj[a].append(b)
    adj[b].append(a)
vlist, elist = [0], []
for lst in adj:
    elist += sorted(lst)
    vlist.append(len(elist))
for name, values in ((f"q{qid}_csr_vlist.bin", vlist), (f"q{qid}_csr_elist.bin", elist)):
    with open(f"{root}/{name}", "wb") as f:
        f.write(struct.pack("<%di" % len(values), *values))
EOF
}
write_query 3 5 "0-1 0-2 1-3 2-3 1-4 3-4"                  # join lengths 1 1 2 2, the shape of the paper's q3
write_query 4 6 "0-1 0-2 1-3 2-3 1-4 3-4 1-5 3-5 4-5"      # join lengths 1 1 2 2 3, the shape of q4
write_query 5 5 "0-1 0-2 0-3 0-4 1-2 1-3 1-4 2-3 2-4 3-4"  # K5
write_query 6 6 "0-1 0-2 0-3 0-4 0-5 1-2 1-3 1-4 1-5 2-3 2-4 2-5 3-4 3-5 4-5"  # K6
write_query 7 5 "0-1 1-2 2-3 3-4"                           # a path: the last vertex has one neighbour
write_query 8 5 "0-1 0-2 1-2 3-4"                            # not connected

for limit in 1000000 3; do
    "$OUT/compare_sm_stub" stub-80-3 native "$RUN/queries" "$RUN/out" --graph stub \
        --queries 3,4,5,6,7,8 --limit "$limit" --reps 2 --timeout 60 --modes S,C \
        --methods sib_multijoin,sib_multijoin_scratch,merge,prism_kway,prism_kway_list,prism_kway_values,prism_cascade,prism_cascade_values \
        > "$RUN/log_$limit.txt" 2>&1
    echo "limit $limit: rc=$?"
    grep -E "runtime error|AddressSanitizer" "$RUN/log_$limit.txt" | head -n 5
    grep -E "check at limit" "$RUN/log_$limit.txt" | cut -c1-400
    grep -E "skipped" "$RUN/log_$limit.txt"
    echo "  rows: $(( $(wc -l < "$RUN/out/sm.csv") - 1 )), not ok: $(awk -F, 'NR > 1 && $11 != "ok"' "$RUN/out/sm.csv" | wc -l), with a differing count: $(awk -F, 'NR > 1 && $10 != 0' "$RUN/out/sm.csv" | wc -l)"
    grep -E " q[0-9] prism_kway" "$RUN/log_$limit.txt" | cut -c1-200
done

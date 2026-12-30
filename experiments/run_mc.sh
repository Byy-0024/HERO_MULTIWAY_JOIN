#!/usr/bin/env bash
# experiments/run_mc.sh <HERO|ldbc> <graph> [job]
# Maximal clique enumeration (Fig. 8 (b) of the paper), every method under the pivot rule 2 of
# QFilter's implementation (the rule that the paper compares under). One process per job, on the
# CPUs of HERO_CPUS, in the single-threaded mode S:
#   1  sib               the SIB-tree with the search of QFilter's code:   --pivot qf2  --only sib:qf2
#   2  merge              Merge-Pipeline on a copy of the adjacency lists: --pivot qf2  --only merge_native_copy:qf2
#   3  qfilter            the class of QFilter:                            --pivot hero --only qfilter_p2
#   4  roaring            the class of QFilter on Roaring bitmaps:         --pivot hero --only roaring_p2
#   5  prism              PRISM:                                          --pivot qf2  --only prism:qf2
# Without a job, the five run one after another. The passes and the limit of a pass per graph are
# those of the paper. The figure has ten graphs (run_all.sh lists them). The count of every method
# is compared in analysis/. The result is mc.csv in $HERO_OUT/mc/<graph>/<name>/.
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# -ge 2 ] || { echo "usage: bash experiments/run_mc.sh <HERO|ldbc> <graph> [job 1-5]" >&2; exit 2; }
class="$1" graph="$2"
need_program compare_mc
dir="$(graph_dir "$class" "$graph")"
job_of() {
    case "$1" in
        1) echo "sib qf2 sib:qf2" ;;
        2) echo "merge qf2 merge_native_copy:qf2" ;;
        3) echo "qfilter hero qfilter_p2" ;;
        4) echo "roaring hero roaring_p2" ;;
        5) echo "prism qf2 prism:qf2" ;;
    esac
}
jobs="1 2 3 4 5"
[ $# -ge 3 ] && jobs="${3//,/ }"
for j in $jobs; do
    read -r name pivot method <<< "$(job_of "$j")"
    out="$HERO_OUT/mc/$graph/$name"
    mkdir -p "$out"
    run "$out/run.log" compare_mc "$dir" native "$out" --graph "$graph" --modes S \
        --reps "$(mc_reps_of "$graph")" --cores "$HERO_CPUS" --timeout "$(timeout_of "$graph")" \
        --only "$method" --pivot "$pivot"
    tail -n +2 "$out/mc.csv" | cut -d, -f3,5,6,8,11,12,13 | sed 's/^/   /'
done

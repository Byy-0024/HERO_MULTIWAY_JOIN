#!/usr/bin/env bash
# experiments/run_orderings.sh <HERO|ldbc> <graph> [ordering]
# The graph orderings of Section VI-D other than the native one, with the time each takes (Table III
# of the paper and Table S1 of the supplementary material):
#   greedy      reorder of src/, the Greedy ordering of the paper (alpha = 0.5), the file Greedy2/
#               that prepare.sh makes; the time is read from the log of whichever script made it
#   hbgp        hbgp_order of ordering/: HBGP, the reordering of the conference version
#   bfsr dfs hybrid slashburn mloggapa
#               ordtime of ordering/, the code of the reordering program of the QFilter repository,
#               which writes the ordering as the programs of bench/ read it
# Every ordering has a limit of two hours (HERO_ORDER_LIMIT, in seconds), after which it is stopped
# and reported as TO, as in the paper. The file of an ordering is <graph directory>/<ordering>/
# origin2new.txt. The logs are in $HERO_OUT/orderings/logs/ and results.txt there has a line per
# graph and ordering: the seconds of the ordering itself, as the program times it (the call, without
# reading the graph and building the indexes), or "-" when it did not finish. Without an ordering,
# the seven run one after another. ordtime is built only where metis.h is (ordering/CMakeLists.txt).
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$HERE/env.sh"
[ $# -ge 2 ] || { echo "usage: bash experiments/run_orderings.sh <HERO|ldbc> <graph> [ordering]" >&2; exit 2; }
class="$1" graph="$2"
limit="${HERO_ORDER_LIMIT:-7200}"
out="$HERO_OUT/orderings"
mkdir -p "$out/logs" "$HERO_OUT/reorder/$class/Greedy2"
dir="$(graph_dir "$class" "$graph")"
res="$out/results.txt"
[ -s "$res" ] || printf "graph\torder\tseconds\tnote\n" > "$res"

# has <order>: whether results.txt has a line for the graph and the ordering
has() { awk -F'\t' -v g="$graph" -v o="$1" '$1 == g && $2 == o && $3 != "-" {f = 1} END {exit !f}' "$res"; }
# put <order> <seconds> <note>
put() { printf "%s\t%s\t%s\t%s\n" "$graph" "$1" "$2" "$3" >> "$res"; echo "   $graph $1: $2 s $3"; }
# number_in <log> <regular expression with one number>: that number, from the first line that matches
number_in() { grep -oE "$2" "$1" | head -n 1 | grep -oE "[0-9.]+" | tail -n 1; }
# nodes_in <log>: the "node num" lines of a log of reorder or hbgp_order, on one line
nodes_in() { echo "node num: $(grep -oE 'node num: [0-9]+' "$1" | awk '{print $3}' | tr '\n' ' ')"; }
# under_limit <log> <program and its arguments ...>: the program under the limit, its output in the log
under_limit() {
    local log="$1"; shift
    timeout --signal=TERM --kill-after=60 "$limit" "$@" > "$log" 2>&1
}
# ended <order> <return code> <log> <file of the ordering> <seconds, or empty>: the line of results.txt
ended() {
    local order="$1" rc="$2" log="$3" file="$4" s="$5"
    if [ "$rc" = 0 ] && [ -n "$s" ] && [ -s "$file" ]; then
        put "$order" "$s" "$(nodes_in "$log")"
    elif [ "$rc" = 124 ] || [ "$rc" = 137 ]; then
        rm -f "$file"; put "$order" - "not finished within $limit s"
    else
        rm -f "$file"
        if [ "$rc" = 0 ]; then put "$order" - "the program ended without printing the time: $(tail -n 1 "$log" | cut -c1-120)"
        else put "$order" - "failed, rc=$rc: $(tail -n 1 "$log" | cut -c1-120)"; fi
        return 1
    fi
}

one() {
    local order="$1" s log rc
    has "$order" && { echo "   $graph $order: has a result"; return 0; }
    case "$order" in
        greedy)
            need_program reorder
            mkdir -p "$dir/Greedy2"
            log="$HERO_OUT/reorder/$class/Greedy2/$graph.log"     # where scripts/reorder.sh keeps it too
            rc=0
            if [ ! -s "$dir/Greedy2/origin2new.txt" ] || [ ! -s "$log" ]; then
                echo "$(date '+%F %T') greedy on $graph"
                under_limit "$log" "$HERO_BIN/reorder" "$dir" "$dir/Greedy2/origin2new.txt" 0.5
                rc=$?
            fi
            s=$(number_in "$log" "Greedy Reordering: [0-9.]+ ms")
            ended greedy "$rc" "$log" "$dir/Greedy2/origin2new.txt" "$( [ -n "$s" ] && awk -v m="$s" 'BEGIN {printf "%.3f", m / 1000}' )" || return $? ;;
        hbgp)
            need_program hbgp_order
            mkdir -p "$dir/HBGP"
            echo "$(date '+%F %T') HBGP on $graph"
            log="$out/logs/${graph}_hbgp.log"
            under_limit "$log" "$HERO_BIN/hbgp_order" "$dir" "$dir/HBGP/origin2new.txt"
            ended hbgp "$?" "$log" "$dir/HBGP/origin2new.txt" "$(number_in "$log" "HBGP Reordering: [0-9.]+ s")" || return $? ;;
        bfsr|dfs|hybrid|slashburn|mloggapa)
            need_program ordtime
            echo "$(date '+%F %T') $order on $graph"
            log="$out/logs/${graph}_${order}.log"
            under_limit "$log" "$HERO_BIN/ordtime" "$dir" "$order" "$dir/$order/origin2new.txt"
            ended "$order" "$?" "$log" "$dir/$order/origin2new.txt" "$(number_in "$log" "order_s=[0-9.]+")" || return $? ;;
        *) echo "unknown ordering $order" >&2; return 2 ;;
    esac
}

orders="${3:-greedy hbgp bfsr dfs hybrid slashburn mloggapa}"
for o in $orders; do one "$o" || exit $?; done
echo "results in $res"
